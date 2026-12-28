extends RefCounted

const Bag = preload('res://bag.gd')
const View = preload('res://field_art.gd')
const Facilities = preload('res://farm_facilities.gd')
const COLS := 6
const ROWS := 5
const BEDS := Rect2(1,-2,COLS,ROWS)
const EXTENSION := Rect2(1,-5,COLS,1)
const SALE := COLS * (ROWS+1)
const STORAGE := SALE+1
const CHESTS := [Vector2(6.5,-2.8),Vector2(4.5,-2.8)]
const HALF_CHEST := Vector2(.46,.33)
const REACH := 2.0
# Keys are persistent item ids, not a seed offset or a display order.
const SPECIES = {
	Bag.RADISH_SEED: {fruit=Bag.RADISH,days=3,seasons='春秋',repeat=0,picks=1,color='fff0c9'},
	Bag.CARROT_SEED: {fruit=Bag.CARROT,days=5,seasons='春夏秋',repeat=0,picks=1,color='f4994c'},
	Bag.POTATO_SEED: {fruit=Bag.POTATO,days=6,seasons='春秋',repeat=0,picks=1,color='d6a469'},
	Bag.CABBAGE_SEED: {fruit=Bag.CABBAGE,days=8,seasons='春秋冬',repeat=0,picks=1,color='9acc72'},
	Bag.STRAWBERRY_SEED: {fruit=Bag.STRAWBERRY,days=8,seasons='春',repeat=3,picks=4,color='f54854'},
	Bag.TOMATO_SEED: {fruit=Bag.TOMATO,days=7,seasons='春夏',repeat=3,picks=4,color='e25340'},
	Bag.CUCUMBER_SEED: {fruit=Bag.CUCUMBER,days=6,seasons='春夏',repeat=2,picks=5,color='6da23c'},
	Bag.PUMPKIN_SEED: {fruit=Bag.PUMPKIN,days=12,seasons='夏秋',repeat=0,picks=1,color='f49b3d'},
}

class Crop:
	var seed: int
	var planted: int
	var progress := 0
	var cycle: int
	var picks: int
	var stress := 0
	var vigor := 0
	var quality := 0
	var neighbor := -1
	var ripe: bool:
		get: return progress >= cycle
	func _init(id: int,day: int):
		seed = id
		planted = day
		cycle = SPECIES[id].days
		picks = SPECIES[id].picks
	func snapshot() -> Dictionary:
		return {seed=seed,planted=planted,progress=progress,cycle=cycle,picks=picks,stress=stress,vigor=vigor,quality=quality,neighbor=neighbor}

class Soil:
	var tilled := false
	var watered := -1
	var fertility := 50
	var fertilized := false
	var idle := 0
	var crop: Crop
	var vine := -1
	func snapshot() -> Dictionary:
		return {tilled=tilled,watered=watered,fertility=fertility,fertilized=fertilized,idle=idle,vine=vine,crop=crop.snapshot() if crop else null}
	func restore(data: Dictionary):
		tilled = data.tilled
		watered = data.watered
		fertility = data.fertility
		fertilized = data.fertilized
		idle = data.idle
		vine = data.vine
		if data.crop:
			var c = data.crop
			crop = Crop.new(c.seed,c.planted)
			crop.progress = c.progress
			crop.cycle = c.cycle
			crop.picks = c.picks
			crop.stress = c.stress
			crop.vigor = c.vigor
			crop.quality = c.quality
			crop.neighbor = c.neighbor

var bag: Bag
var plots: Array[Soil] = []
var day := 0
var season := '春'
var weather := '晴'
var facilities = Facilities.new()
var expanded: bool:
	get: return 'extension' in facilities.built
var _selected := -1
var _target := -1
var _held_job := ''
var _held_item := -1
var _last_work := -1
var _rows := 0
var _structure := true
var _changed := true
var _action := ''
var _level := -1
var _supply := -1
var _choice := -1
var _seed := -1
var _preview := ''
var _status := ''
var _cash := -1
var _seed_count := -1
var _plan_ids := []
var _view = View.new()

func _init(inventory = Bag.new()):
	bag = inventory
	for i in COLS*ROWS:
		var soil = Soil.new()
		plots.append(soil)
		if i%COLS < 2 or i%7 == 0: continue
		soil.tilled = true
		if i%5 == 3: continue
		var seed = Bag.SEEDS[(i+i/COLS)%2]
		var crop = Crop.new(seed,0)
		if i%5 in [0,2]: crop.progress = crop.cycle
		elif i%5 == 1: crop.progress = 1
		crop.planted = -crop.progress
		soil.crop = crop

func snapshot() -> Dictionary:
	var cells = []
	for soil in plots: cells.append(soil.snapshot())
	return {day=day,weather=weather,season=season,cells=cells,facilities=facilities.snapshot()}

func restore(data: Dictionary):
	day = data.day
	weather = data.weather
	season = data.season
	facilities.restore(data.facilities)
	plots.clear()
	for cell in data.cells:
		var soil = Soil.new()
		soil.restore(cell)
		plots.append(soil)
	_selected = -1
	_target = -1
	stop_work()
	structure_changed()

func structure_changed():
	if expanded and plots.size() < SALE:
		for i in COLS: plots.append(Soil.new())
	_structure = true
	_changed = true
	for i in plots.size():
		_mark(i)
		_auto_water(i)

func _mark(i: int):
	_rows |= 1 << (i/COLS)
	_changed = true

func _auto_water(i: int):
	if 'sprinkler' in facilities.built or weather == '雨': plots[i].watered = day

func _suitable(seed: int) -> bool:
	return 'greenhouse' in facilities.built or season in SPECIES[seed].seasons

# A dawn settles yesterday's moisture first. Today's rain is available to
# newly sown beds too; no crop advances twice on one calendar date.
func new_day(next: int,sky: String,time_of_year: String):
	if next < day: return
	while day < next:
		for i in plots.size():
			var soil = plots[i]
			if soil.watered == day: _mark(i)
			if not soil.tilled:
				if soil.fertility < 60: soil.fertility += 1
				continue
			if soil.vine >= 0: continue
			var c = soil.crop
			if not c:
				soil.idle += 1
				if soil.idle >= 7:
					soil.tilled = false
					soil.fertilized = false
					facilities.scraps += 1
					_mark(i)
				continue
			if c.ripe or not _suitable(c.seed): continue
			if soil.watered != day:
				c.stress = mini(3,c.stress+1)
				continue
			c.progress += 1
			if c.ripe:
				var bonus := int('hive' in facilities.built and SPECIES[c.seed].picks > 1)
				var pecked := int('scarecrow' not in facilities.built and (i+day)%7 == 0)
				c.quality = clampi(int(soil.fertility >= 65)+int(soil.fertilized)+c.vigor+bonus-pecked-c.stress/2,0,2)
			_mark(i)
		day += 1
		season = time_of_year
		weather = sky
		facilities.dawn(sky)
		if day < next:
			for i in plots.size(): _auto_water(i)
	weather = sky
	season = time_of_year
	for i in plots.size():
		_auto_water(i)
		if plots[i].watered == day: _mark(i)
	_changed = true

func point(i: int) -> Vector2:
	if i >= SALE: return CHESTS[i-SALE]
	return Vector2(1.5+i%COLS,-4.5 if i >= COLS*ROWS else -1.5+i/COLS)

func _cell(at: Vector2) -> int:
	if BEDS.has_point(at): return floori(at.y+2)*COLS+floori(at.x-1)
	if expanded and EXTENSION.has_point(at): return COLS*ROWS+floori(at.x-1)
	return -1

func has_selection(p: Vector2) -> bool:
	return _selected >= 0 and point(_selected).distance_squared_to(p) <= REACH*REACH

func _nearest(p: Vector2) -> int:
	if has_selection(p): return _selected
	var i := clampi(floori(p.y+2),0,ROWS-1)*COLS+clampi(floori(p.x-1),0,COLS-1)
	var dist := p.distance_squared_to(point(i))
	if expanded:
		var extra := COLS*ROWS+i%COLS
		var d := p.distance_squared_to(point(extra))
		if d < dist:
			i = extra
			dist = d
	var nearest := i if dist <= 1.05*1.05 else -1
	for j in CHESTS.size():
		var d := p.distance_squared_to(CHESTS[j])
		if d <= 1.15*1.15 and d < dist:
			nearest = SALE+j
			dist = d
	return nearest

func select_at(player: Vector2,at: Vector2) -> String:
	var i := _cell(at)
	if i < 0:
		clear_selection()
		return ''
	if point(i).distance_squared_to(player) > REACH*REACH: return '这块地太远了，请再靠近一些'
	_selected = i
	return 'ok'

func select_dir(player: Vector2,direction: Vector2) -> String:
	var i := _nearest(player)
	var at := player if i < 0 or i >= SALE else point(i)
	var target := at+direction.round()
	if _cell(target) < 0:
		if i >= 0 and i < SALE: return '已到田边'
		return ''
	return select_at(player,target)

func clear_selection():
	_selected = -1

func _job(i: int) -> String:
	if i < 0: return ''
	if i >= SALE: return 'chest'
	var soil = plots[i]
	if soil.vine >= 0: return 'inspect'
	if not soil.tilled: return 'hoe'
	if soil.crop and soil.crop.ripe: return 'harvest'
	if bag.selected == Bag.FERTILIZER and not soil.fertilized and bag.items[Bag.FERTILIZER]: return 'fertilize'
	if not soil.crop: return 'sow'
	return 'inspect' if soil.watered == day or not _suitable(soil.crop.seed) else 'water'

func action(p: Vector2) -> String:
	return _job(_nearest(p))

func target_point(p: Vector2) -> Vector2:
	var i := _nearest(p)
	return point(i) if i >= 0 else p

func chest_at(p: Vector2):
	match _nearest(p):
		SALE: return bag.shipping
		STORAGE: return bag.storage
	return null

func blocked(p: Vector2) -> bool:
	for pos in CHESTS:
		var offset = (p-pos).abs()-HALF_CHEST
		if Vector2(maxf(offset.x,0),maxf(offset.y,0)).length_squared() < .19*.19: return true
	return false

func tick(_delta: float,p: Vector2) -> bool:
	var target := _nearest(p)
	var job := _job(target)
	var tool: int = Bag.REQUIRED.get(job,Bag.RADISH_SEED)
	var level: int = bag.tool_level[tool]
	var supply: int = bag.carried.available(bag.seed_choice) if job == 'sow' else bag.items[tool]
	if not _changed and target == _target and job == _action and level == _level and supply == _supply and bag.selected == _choice and bag.seed_choice == _seed: return false
	_action = job
	_target = target
	_level = level
	_supply = supply
	_choice = bag.selected
	_seed = bag.seed_choice
	_plan_ids = _plan(target,job)
	_preview = _describe(target,_plan_ids)
	_status = ''
	_changed = false
	return true

func _partner(i: int,used: Array) -> int:
	for j in [i+1,i-1]:
		if j < 0 or j >= plots.size() or i/COLS != j/COLS or j in used: continue
		var s = plots[j]
		if s.tilled and not s.crop and s.vine < 0: return j
	return -1

func _sow_error(i: int,seed: int) -> String:
	if not _suitable(seed): return '适种%s季，建温室可跨季种植' % SPECIES[seed].seasons
	if seed == Bag.CUCUMBER_SEED and 'trellis' not in facilities.built: return '先在农场设施建黄瓜支架'
	if seed == Bag.PUMPKIN_SEED and _partner(i,[]) < 0: return '南瓜需要左右相邻两格空耕地'
	return ''

# Preview and commit share the same target-first plan. A pumpkin reserves
# its neighbor during planning so a second seed cannot claim that tile.
func _plan(i: int,job: String) -> Array:
	var ids = []
	if job not in Bag.REQUIRED and job != 'sow': return ids
	if bag.selected != Bag.REQUIRED.get(job,bag.seed_choice): return ids
	var tool: int = Bag.REQUIRED.get(job,Bag.RADISH_SEED)
	var level: int = bag.tool_level[tool]
	var budget: int = bag.carried.available(bag.seed_choice) if job == 'sow' else bag.items[tool]
	if budget <= 0 or (job == 'sow' and _sow_error(i,bag.seed_choice)): return ids
	var reserved = []
	for offset in [0,-1,1,-COLS-1,-COLS,-COLS+1,COLS-1,COLS,COLS+1]:
		var j: int = i+offset
		if j < 0 or j >= plots.size() or j in reserved: continue
		if absi(j%COLS-i%COLS) > 1 or (i >= COLS*ROWS) != (j >= COLS*ROWS): continue
		if j != i and (level == 0 or (level == 1 and i/COLS != j/COLS)): continue
		if j != i and _job(j) != job: continue
		if job == 'sow' and bag.seed_choice == Bag.PUMPKIN_SEED:
			var partner := _partner(j,reserved)
			if partner < 0: continue
			reserved.append(j)
			reserved.append(partner)
		ids.append(j)
		if ids.size() >= budget or level == 0: break
	return ids

func overview() -> Dictionary:
	var summary := {ripe=0,dry=0,ready=facilities.ready_count(),processing=0}
	for soil in plots:
		if not soil.crop: continue
		if soil.crop.ripe: summary.ripe += 1
		elif soil.watered != day and _suitable(soil.crop.seed): summary.dry += 1
	for id in facilities.batches:
		if not facilities.batches[id].ready: summary.processing += 1
	return summary

func status() -> String:
	if not _status or _cash != bag.coins or _seed_count != bag.items[bag.seed_choice]:
		_cash = bag.coins
		_seed_count = bag.items[bag.seed_choice]
		_status = '%s ×%d   田地 %d   ¥ %d' % [Bag.NAMES[bag.seed_choice],_seed_count,plots.size(),bag.coins]
	return _status

func preview(p: Vector2) -> String:
	var i := _nearest(p)
	if i == _target and not _changed and bag.selected == _choice: return _preview
	return _describe(i,_plan(i,_job(i)))

func _describe(i: int,plan: Array) -> String:
	if i < 0 or i >= SALE: return ''
	var job := _job(i)
	if job in ['inspect','fertilize']: return _detail(i)
	if plan.is_empty():
		if job == 'sow' and not bag.requirement(job): return _sow_error(i,bag.selected)
		return ''
	if job == 'harvest': return '%d格 · 耐久%d · %s' % [plan.size(),plan.size(),Bag.QUALITY[plots[i].crop.quality]]
	var n := plan.size()
	return '%d格 · %s%d · 肥力%d' % [n,'种子' if job == 'sow' else '耐久',n,plots[i].fertility]

func _detail(i: int) -> String:
	var s = plots[i]
	if s.vine >= 0: return '南瓜蔓 · 请在相邻主株劳作'
	var text := '%s · 肥力%d' % ['湿润' if s.watered == day else '干燥',s.fertility]
	if not s.crop: return text
	var c = s.crop
	var info := '%s %d/%d天' % [Bag.NAMES[SPECIES[c.seed].fruit],c.progress,c.cycle]
	if c.ripe: return info+' · '+Bag.QUALITY[c.quality]+' · 剩余%d收' % c.picks
	if not _suitable(c.seed): return info+' · 休眠，适种'+SPECIES[c.seed].seasons
	return info+' · '+text

func hint(p: Vector2) -> String:
	var i := _nearest(p)
	match _job(i):
		'chest': return '打开卖货箱' if i == SALE else '打开储物箱'
		'hoe': return '翻地'
		'sow': return '播'+Bag.NAMES[SPECIES[bag.selected].fruit] if bag.selected in SPECIES else '播种'
		'water': return '浇水'
		'harvest': return '收'+Bag.NAMES[SPECIES[plots[i].crop.seed].fruit]
		'fertilize': return '施肥'
		'inspect': return '查看瓜蔓' if plots[i].vine >= 0 else '查看长势'
	return ''

func key(code: int,p: Vector2) -> String:
	if code != KEY_F: return ''
	stop_work()
	var i := _nearest(p)
	if i < 0 or i >= SALE: return ''
	var job := _job(i)
	if job == 'fertilize': return fertilize(i)
	if job == 'inspect': return _detail(i)
	var reason := bag.requirement(job)
	if reason: return reason
	if job == 'sow':
		reason = _sow_error(i,bag.selected)
		if reason: return reason
	_held_job = job
	_held_item = bag.selected
	return _work(i,job)

func stop_work():
	_held_job = ''
	_last_work = -1

func next_work(p: Vector2) -> String:
	if not _held_job or _held_item != bag.selected: return ''
	var i := _nearest(p)
	if i == _last_work or _job(i) != _held_job or bag.requirement(_held_job): return ''
	return _held_job

func _work(i: int,job: String) -> String:
	_last_work = i
	var count := 0
	var amount := 0
	var message := ''
	for j in _plan(i,job):
		var s = plots[j]
		match job:
			'hoe':
				s.tilled = true
				s.idle = 0
				message = '土垄已翻好，可以播种'
			'sow':
				var seed := bag.selected
				var quality := bag.take_one(seed)
				if quality < 0: break
				s.crop = Crop.new(seed,day)
				s.crop.vigor = quality
				s.idle = 0
				if seed == Bag.PUMPKIN_SEED:
					var other := _partner(j,[])
					s.crop.neighbor = other
					plots[other].vine = j
					_mark(other)
				message = '已播'+Bag.NAMES[SPECIES[seed].fruit]
			'water':
				s.watered = day
				message = '已浇水 · 次日生长'
			'harvest':
				var c = s.crop
				var fruit: int = SPECIES[c.seed].fruit
				var n := 2 if fruit == Bag.POTATO and (c.planted+j)%3 == 0 else 1
				if not bag.give(fruit,n,c.quality):
					message = '背包空间不足，剩余作物仍在田里'
					break
				amount += n
				message = '收获%s%s ×%d' % [Bag.QUALITY[c.quality],Bag.NAMES[fruit],n]
				s.fertility = maxi(0,s.fertility-12)
				s.fertilized = false
				c.picks -= 1
				if c.picks:
					c.progress = 0
					c.cycle = SPECIES[c.seed].repeat
					c.stress = 0
					c.quality = 0
				else: clear_crop(j)
		if job != 'sow': bag.wear(_held_item)
		_mark(j)
		count += 1
	if job == 'harvest' and count and (count > 1 or message.begins_with('背包')):
		return '已收%d格 · 共%d份' % [count,amount]+(' · 背包已满' if message.begins_with('背包') else '')
	return message+(' · %d格' % count if count > 1 else '')

func clear_crop(i: int):
	var s = plots[i]
	if s.crop.neighbor >= 0:
		var other: int = s.crop.neighbor
		plots[other].vine = -1
		plots[other].idle = 0
		_mark(other)
	s.crop = null
	s.idle = 0
	facilities.scraps += 1
	_mark(i)

func fertilize(i: int) -> String:
	if i < 0 or i >= plots.size() or not plots[i].tilled or plots[i].vine >= 0: return '请选中已翻好的地块'
	var s = plots[i]
	if s.fertilized: return '本轮已经施肥'
	if s.crop and s.crop.ripe: return '请先采收成熟作物'
	if not bag.take(Bag.FERTILIZER,1): return '随身没有可用肥料，去购买或堆肥'
	s.fertilized = true
	s.fertility = mini(100,s.fertility+35)
	s.idle = 0
	_mark(i)
	return '已施肥 · 肥力%d' % s.fertility

func menu(town) -> String:
	facilities.menu(town,_nearest(town.player))
	return ''

func draw(art):
	_structure = true
	_rows = (1 << (plots.size()/COLS))-1
	redraw(art)

func redraw(art):
	_view.update(self,art,_structure,_rows,_target,_plan_ids)
	_structure = false
	_rows = 0
