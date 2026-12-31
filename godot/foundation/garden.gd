extends RefCounted

const Field = preload('res://gameplay/crops/field.gd')
const Schema = preload('res://core/save/schema.gd')
const SOIL = {tilled=TYPE_BOOL,watered=TYPE_INT,fertility=TYPE_INT,fertilized=TYPE_BOOL,idle=TYPE_INT,vine=TYPE_INT}
const CROP = {seed=TYPE_INT,planted=TYPE_INT,progress=TYPE_INT,cycle=TYPE_INT,picks=TYPE_INT,stress=TYPE_INT,vigor=TYPE_INT,quality=TYPE_INT,neighbor=TYPE_INT}
const Catalog = preload('res://data/inventory/index.gd')
const Bag = preload('res://bag.gd')
const COLS = 6
const ROWS = 5
const SEEDS = {'turnip_seed':Bag.RADISH_SEED,'carrot_seed':Bag.CARROT_SEED}
const FRUIT = {Bag.RADISH_SEED:'turnip',Bag.CARROT_SEED:'carrot'}
const BEDS = Rect2(1,-2,COLS,ROWS)
const BASE = COLS*ROWS
const EXTRA = 1 << ROWS
const ALL = EXTRA*2-1
const Mountain = preload('res://foundation/mountain.gd')
var cells: Dictionary[Vector2i,int] = {}
var centers: Array[Vector2] = []
var preview := Vector2.INF
var SPECIES = Catalog.species
var plots: Array[Field.Soil] = []
var view = preload('res://field_art.gd').new()
var day := 1
var raining := false
var marked := -1
var dirty := ALL

var forest := {}
var forest_rng := RandomNumberGenerator.new()

func load_forest(data,house,mask: int) -> bool:
	forest.clear()
	if data == null:
		for i in Mountain.WOODS.size():
			var p: Vector2 = Mountain.WOODS[i]
			if mask & (1 << (Mountain.LOOSE.size()+i)) or not clear_land(p,house,.65): continue
			forest[p] = Mountain.MATURE
		return true
	if not data is Dictionary or data.size() > Mountain.MAX_TREES: return false
	for p in data:
		if not p is Vector2 or not Mountain.BOUNDS.has_point(p): return false
		if not data[p] is int or data[p] < 1 or data[p] > Mountain.MATURE: return false
		forest[p] = data[p]
	return true

func clear_land(p: Vector2,house,margin: float) -> bool:
	if BEDS.grow(.3).has_point(p) or Mountain.ACCESS.grow(.5).has_point(p): return false
	for part in house.parts:
		if not part.level and part.bounds().grow(margin).has_point(p): return false
	for i in range(BASE,plots.size()):
		if plots[i].tilled and Rect2(point(i)-Vector2(.5,.5),Vector2.ONE).grow(.3).has_point(p): return false
	return true

func can_sprout(p: Vector2,house) -> bool:
	if forest.size() >= Mountain.MAX_TREES or not Mountain.BOUNDS.grow(-.5).has_point(p): return false
	if absf(p.x) < 1.3 or (p.x < 0 and absf(p.y-6) < 1): return false
	for tree in forest:
		if p.distance_squared_to(tree) < 6.25: return false
	return clear_land(p,house,1.5)

func grow_forest(house):
	for p in forest: forest[p] = mini(Mountain.MATURE,forest[p]+1)
	if day%2 or forest.size() >= Mountain.MAX_TREES or forest_rng.randf() >= .65: return
	for attempt in 32:
		var p := _random_cell(forest_rng)
		if can_sprout(p,house):
			forest[p] = 1
			return

var piles: Dictionary[Vector2,String] = {}

func _random_cell(random: RandomNumberGenerator) -> Vector2:
	var b := Mountain.BOUNDS
	return b.position+Vector2(random.randi_range(0,int(b.size.x)-1)+.5,random.randi_range(0,int(b.size.y)-1)+.5)

func can_scatter(p: Vector2,house) -> bool:
	if not Mountain.BOUNDS.has_point(p) or p.distance_squared_to(Mountain.ENTRANCE) <= 1.44: return false
	var bed := nearest(p)
	if bed >= 0 and plots[bed].crop and point(bed).floor() == p.floor(): return false
	for part in house.parts:
		if not part.level and part.bounds().grow(.3).has_point(p): return false
	for tree in forest:
		if p.distance_squared_to(tree) < 1: return false
	return true

func _place_pile(id: String,house,random: RandomNumberGenerator) -> bool:
	# Visit each metre cell at most once, even when almost all land is occupied.
	var size := Vector2i(Mountain.BOUNDS.size)
	var count := size.x*size.y
	var start := random.randi_range(0,count-1)
	for offset in count:
		var index := (start+offset)%count
		var p := Mountain.BOUNDS.position+Vector2(index%size.x+.5,index/size.x+.5)
		if piles.has(p) or not can_scatter(p,house): continue
		piles[p] = id
		return true
	return false

func rehome(house) -> bool:
	var blocked: Array[Vector2] = []
	for p in piles:
		if not can_scatter(p,house): blocked.append(p)
	if blocked.is_empty(): return false
	var random := RandomNumberGenerator.new()
	random.seed = day
	for p in blocked:
		var id := piles[p]
		piles.erase(p)
		_place_pile(id,house,random)
	return true

func scatter(house,first := false):
	var random := RandomNumberGenerator.new()
	random.seed = 199604+day
	var twigs := random.randi_range(6,8)
	var stones := random.randi_range(4,6)
	for i in twigs:
		if first: piles[Mountain.LOOSE[i]] = 'twig'
		elif not _place_pile('twig',house,random): return
	for i in stones:
		if not _place_pile('stone',house,random): return

func _init():
	for tree in Mountain.WOODS: forest[tree] = Mountain.MATURE
	for i in COLS*ROWS:
		var soil = Field.Soil.new()
		plots.append(soil)
		if i%COLS < 2 or i%7 == 0: continue
		soil.tilled = true
		if i%5 == 3: continue
		soil.sow([Bag.RADISH_SEED,Bag.CARROT_SEED][(i+i/COLS)%2],0,0)
		if i%5 in [0,2]: soil.crop.progress = soil.crop.cycle
		elif i%5 == 1: soil.crop.progress = 1
		soil.crop.planted = -soil.crop.progress

func point(i: int) -> Vector2:
	if i >= BASE: return centers[i-BASE]
	return Vector2(1.5+i%COLS,-1.5+i/COLS)

func nearest(p: Vector2) -> int:
	var extra: int = cells.get(Vector2i(p.floor()),-1)
	if extra >= BASE and plots[extra].tilled: return extra
	var cell := Vector2i((p-BEDS.position).floor()).clamp(Vector2i.ZERO,Vector2i(COLS-1,ROWS-1))
	var i := cell.x+cell.y*COLS
	return i if point(i).distance_to(p) <= 1.05 else -1

func expandable(p: Vector2,house) -> bool:
	var tile := Rect2(p.floor(),Vector2.ONE)
	if not Mountain.BOUNDS.encloses(tile) or BEDS.intersects(tile) or Mountain.ACCESS.intersects(tile): return false
	for tree in forest:
		if tile.grow(.28).has_point(tree): return false
	for part in house.parts:
		if part.level == 0 and tile.intersects(part.bounds()): return false
	return true

func extend_at(cell: Vector2i) -> int:
	if cells.has(cell): return cells[cell]
	var i := plots.size()
	cells[cell] = i
	centers.append(Vector2(cell)+Vector2(.5,.5))
	plots.append(Field.Soil.new())
	return i

func _dirty(i: int):
	dirty |= EXTRA if i >= BASE else 1 << (i/COLS)

func set_rain(active: bool):
	raining = active
	if not raining: return
	for i in plots.size():
		var soil = plots[i]
		if soil.tilled and soil.watered != day:
			soil.watered = day
			_dirty(i)

func action(i: int,held := '') -> String:
	var soil = plots[i]
	if not soil.tilled: return 'hoe'
	if not soil.crop and held != 'can': return 'sow'
	if soil.crop and soil.crop.ripe: return 'harvest'
	return 'water' if soil.watered != day else 'inspect'

func hint(i: int,pack) -> String:
	var crop = plots[i].crop
	match action(i,pack.held()):
		'hoe': return '开垦  ·  石锄' if pack.held() == 'hoe' else '开垦需要选中石锄'
		'sow':
			var seed = pack.held()
			var wet := plots[i].watered == day
			if not SEEDS.has(seed): return '已浇水  ·  请选择种子' if wet else '请选择种子播种或用洒水壶浇水'
			return '播种%s  ·  剩余 %d  ·  %s' % [pack.NAMES[seed],pack.count(seed),'已浇水' if wet else '浇水 %d 天成熟' % SPECIES[SEEDS[seed]].days]
		'harvest': return '收获'+pack.NAMES[FRUIT[crop.seed]]
	if not crop: return '已浇水  ·  请选择种子' if plots[i].watered == day else '浇水  ·  已开垦的空田'
	var text = '%s  %d/%d 天  ·  ' % [pack.NAMES[FRUIT[crop.seed]],crop.progress,crop.cycle]
	if plots[i].watered == day: return text+'已浇水，休息后生长'
	return text+('浇水' if pack.held() == 'can' else '请选中洒水壶')

func work(i: int,pack) -> String:
	var soil = plots[i]
	match action(i,pack.held()):
		'hoe':
			if pack.held() != 'hoe': return '请在工具栏选中石锄'
			soil.tilled = true
			soil.idle = 0
			if raining: soil.watered = day
		'sow':
			var seed = pack.held()
			if not SEEDS.has(seed): return hint(i,pack)
			var error = pack.exchange({seed:1},{})
			if error: return error
			soil.sow(SEEDS[seed],day,0)
		'water':
			if pack.held() != 'can': return '请在工具栏选中洒水壶'
			soil.watered = day
		'harvest':
			var crop = soil.crop
			var error = pack.exchange({},{FRUIT[crop.seed]:crop.amount(i)})
			if error: return error
			if soil.harvest(): soil.crop = null
		'inspect': return '今天已浇水，手帐中休息可推进一天' if soil.crop else '今天已浇水，可以直接播种'
	_dirty(i)
	return ''

func rest():
	for i in plots.size(): plots[i].settle(i,day,'春',false,false,true)
	day += 1
	if raining: set_rain(true)
	dirty = ALL

func draw(world,target: int,candidate := Vector2.INF):
	if dirty:
		view.draw_rows(self,world,dirty,ROWS)
		if dirty & EXTRA and centers:
			var layer = view._batch(world,'NewBeds')
			for i in range(BASE,plots.size()):
				var soil = plots[i]
				if not soil.tilled: continue
				var p := point(i)
				view._soil(layer,p.x,p.y,soil,soil.watered == day,i)
				if soil.crop: view._plant(layer,p.x,p.y,soil.crop,SPECIES[soil.crop.seed])
			layer.finish()
		dirty = 0
	if marked == target and candidate == preview: return
	marked = target
	preview = candidate
	var overlay = view._batch(world,'Selection')
	if marked >= 0 or preview.is_finite():
		view._marker(overlay,point(marked) if marked >= 0 else preview,.16,.46,.46,'fff2a9')
		overlay.finish()

func snapshot() -> Dictionary:
	var data := []
	for soil in plots: data.append(soil.snapshot())
	return {'day':day,'plots':data,'cells':cells.keys()}

func restore(data: Dictionary) -> bool:
	if not Schema.fields(data,{day=TYPE_INT,plots=TYPE_ARRAY}) or data.day < 1: return false
	var extra = data.get('cells',[])
	if not extra is Array or data.plots.size() != BASE+extra.size(): return false
	cells.clear()
	centers.clear()
	plots.resize(BASE)
	for cell in extra:
		if not cell is Vector2i or cells.has(cell): return false
		if not Mountain.BOUNDS.has_point(Vector2(cell)) or BEDS.has_point(Vector2(cell)): return false
		extend_at(cell)
	day = data.day
	for i in plots.size():
		var entry = data.plots[i]
		if not Schema.fields(entry,SOIL) or not entry.has('crop'): return false
		if entry.crop != null:
			if not Schema.fields(entry.crop,CROP) or not FRUIT.has(entry.crop.seed): return false
			if entry.crop.cycle != SPECIES[entry.crop.seed].days or not entry.tilled: return false
		plots[i].crop = null
		plots[i].restore(entry)
	dirty = ALL
	return true
