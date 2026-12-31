extends 'res://cabin.gd'

# Indexed by the same finish numbers as the plan. Unmatched field objects
# remain directly placeable rather than opening an unrelated drawing tool.
const PARTS = {
	BOARD:['木地板','榻榻米','石地板'], WALL:['木墙','木墙','白灰墙','木墙','石墙'],
	WINDOW:['格子窗','障子窗','格子窗'], DOOR:['木门','拉门','拉门','拉门','拉门'],
	ROOF:['瓦屋顶','瓦屋顶','瓦屋顶'], STAIRS:['室内梯'], FENCE:['木栅栏','朱栏杆','朱柱','注连绳'],
	TABLE:['矮桌'], CHAIR:['木椅'], SCREEN:['屏风'], BENCH:['长椅'], LANTERN:['石灯笼'],
	TV:['显像管电视'], FRIDGE:['双门冰箱'], STOVE:['燃气灶'], CABINET:['箪笥'], BOOKCASE:['书架']}
const RAW = ['木板','石材','玻璃']
const UNITS = Vector3i(4,4,1)

static func part_kind(id: String) -> int:
	for type in PARTS:
		if id in PARTS[type]: return type
	return -1

func select_part(id: String):
	var type = part_kind(id)
	bag.equip(bag.find_slot(Bag.BOARD+type))
	if type in FINISHES: finishes[type] = PARTS[type].find(id)
	sizes[type] = SIZES[type]

func part_id(item: Piece) -> String:
	var ids = PARTS.get(item.kind)
	return ids[item.finish] if ids and item.finish < ids.size() else ''

func part_summary(item: Piece) -> String:
	var id = part_id(item)
	var n = _world.get_ref().count(id)
	return '%s 持有%d · 每件%d   ' % [id,n,units(item)]

func price(item: Piece) -> Vector3i:
	if item.kind == WALL:
		if item.finish == PANEL_START+1: return Vector3i(0,item.rect.get_area(),0)
		if item.finish == PANEL_START: return Vector3i(item.rect.get_area(),0,0)
	return super.price(item)

func panel_price(_item: Piece) -> Vector2i:
	return Vector2i.ZERO

func units(item: Piece) -> int:
	return ceili(float(item.rect.get_area())/SIZES[item.kind].x/SIZES[item.kind].y)

func _hand_recipe() -> Array:
	for r in _world.get_ref().forge.sources[RAW[0]]:
		if not r[3] and not r[4] and r[2].size()==1 and r[2].has('原木'): return r
	return []

func available_stock() -> Vector3i:
	var w = _world.get_ref()
	var stock = bag.available_stock()
	for i in 3: stock[i] += w.count(RAW[i])*UNITS[i]
	var r = _hand_recipe()
	if r: stock.x += (w.count('原木')/r[2]['原木'])*r[1]*UNITS.x
	return stock

# A fitted component has two recoverable portions: whole prefabs and the
# remaining on-site work. Never refund both for the same area.
func _account(change: Change,item: Piece,signum: int,n: int):
	var count = units(item)
	var cost = price(item)
	var panels = panel_price(item)
	if n:
		var id = part_id(item)
		change.materials[id] = change.materials.get(id,0)+signum*n
		cost -= cost*n/count
		panels -= panels*n/count
	change.cost += cost*signum
	change.panels += panels*signum

func quote(change: Change):
	var w = _world.get_ref()
	for item in change.removed: _account(change,item,-1,item.prefabs)
	for i in change.added.size():
		var item = change.added[i]
		var id = part_id(item)
		var n = 0
		if change.equipment == Bag.BASKET and change.removed:
			n = change.removed[i].prefabs
		elif item.kind == WINDOW and item in change.removed:
			n = item.prefabs
		elif id:
			n = mini(units(item),w.count(id)-change.materials.get(id,0))
		if n != item.prefabs: item.prefabs = n
		_account(change,item,1,n)
	_supply(change)

func _supply(change: Change):
	var w = _world.get_ref()
	var stock = bag.available_stock()
	for i in 3:
		var gap = change.cost[i]-stock[i]
		if gap <= 0: continue
		var id = RAW[i]
		var need = ceili(float(gap)/UNITS[i])
		var n = mini(need,w.count(id))
		if n: change.materials[id] = n
		change.cost[i] -= n*UNITS[i]
		if i or n == need: continue
		var r = _hand_recipe()
		if not r: continue
		var batches = mini(ceili(float(need-n)/r[1]),w.count('原木')/r[2]['原木'])
		if not batches: continue
		change.materials['原木'] = batches*r[2]['原木']
		var used = mini(need-n,batches*r[1])
		change.materials[id] = n+used-batches*r[1]
		change.cost.x -= used*UNITS.x
	change.error = material_error(change.cost,change.equipment,change.panels)
	if change.error == '木材不足': change.error = '缺木板或原木'

func _checkpoint(change: Change) -> Dictionary:
	var w = _world.get_ref()
	var saved = {held=w.held,items={}}
	for id in change.materials:
		if not change.materials[id]: continue
		var quality = w.flora.data.get('quality',{}).get(id)
		saved.items[id] = [w.count(id),id in w.known,quality.duplicate() if quality else null]
	return saved

func _settle(change: Change):
	var cost = {}
	var surplus = {}
	for id in change.materials:
		var n = change.materials[id]
		if n > 0: cost[id] = n
		elif n < 0: surplus[id] = -n
	_world.get_ref().exchange(cost,surplus)

func repair_cost() -> String:
	var change = Change.new()
	change.cost = Vector3i(1,1,0)
	change.equipment = -1
	_supply(change)
	if change.error: return change.error
	if not bag.change_stock(-change.cost): return NO_REFUND_SPACE
	_settle(change)
	return ''

func commit(change: Change) -> String:
	if change.error: return change.error
	if not change.materials: return super.commit(change)
	var w = _world.get_ref()
	for id in change.materials:
		if w.count(id) < change.materials[id]: return id+'不足'
	var saved = _checkpoint(change)
	var error = super.commit(change)
	if not error:
		_settle(change)
		change.checkpoint = saved
	return error

var _world: WeakRef
var _side: int
var footprint := {}
var _heights := {}
var _ranges := {}
var _preview_rect := Rect2i()
var _preview_height := 0.0

func _init(w,side: int,data: Dictionary):
	_world = weakref(w)
	_side = side
	bag = w.town.bag
	var bounds = w.town.precinct.bounds()
	configure_lot(bounds.position,Vector2i(bounds.size/CELL))
	renderer.show_boundary = false
	renderer.mountain = weakref(self)
	if data: restore(data)
	else: cursor = cell_at(w.player).clamp(Vector2i.ZERO,lot.size-Vector2i.ONE)

# Metre cells are centred on integer coordinates; floor rectangles are half-open.
func _metres(rect: Rect2i) -> Rect2i:
	var first = Vector2i((lot_origin+Vector2(rect.position)*CELL+Vector2.ONE*.5).floor())
	var end = Vector2i((lot_origin+Vector2(rect.end)*CELL+Vector2.ONE*.5).ceil())
	return Rect2i(first,end-first)

func _range(rect: Rect2i) -> Vector2:
	var w = _world.get_ref()
	var span = Vector2(INF,-INF)
	for z in range(rect.position.y,rect.end.y+1):
		for x in range(rect.position.x,rect.end.x+1):
			var h = w.terrain_height(lot_origin+Vector2(x,z)*CELL,bool(_side))
			span.x = minf(span.x,h)
			span.y = maxf(span.y,h)
	return span

func _adjacent(a: Rect2i,b: Rect2i) -> bool:
	return a.grow_individual(1,0,1,0).intersects(b) or a.grow_individual(0,1,0,1).intersects(b)

func _preview(rect: Rect2i) -> String:
	_preview_rect = rect
	var span = _range(rect)
	_preview_height = span.y+DECK
	for board in index.query(rect.grow(1),0):
		if board in _heights and _adjacent(rect,board.rect):
			_preview_height = maxf(_preview_height,_heights[board])
	if _preview_height-span.x > RISE: return '坡度过大，请先整平地基'
	return ''

func geometry_error(item: Piece,p: Vector2,layout = false) -> String:
	var error = super.geometry_error(item,p,layout)
	if error or item.level or item.kind != BOARD: return error
	var w = _world.get_ref()
	var cells = _metres(item.rect)
	for z in range(cells.position.y,cells.end.y):
		for x in range(cells.position.x,cells.end.x):
			var k = Vector3i(x,_side,z)
			if not w.available(k,true) or w.water.paddy(k) or k in w.mines.data.pits:
				return '请避开参道、地标、设施、田地与草木'
	if not _preview_rect.encloses(item.rect): return _preview(item.rect)
	return ''

func validate(change: Change,p: Vector2,painting = false):
	_preview_rect = Rect2i()
	if not painting:
		for item in change.added:
			if item.kind == BOARD and not item.level:
				_preview_rect = _preview_rect.merge(item.rect) if _preview_rect.has_area() else item.rect
		if _preview_rect.has_area() and lot.encloses(_preview_rect):
			change.error = _preview(_preview_rect)
			if change.error: return
	super.validate(change,p,painting)

func refresh(p: Vector2):
	_preview_rect = Rect2i()
	super.refresh(p)

func surface(cell: Vector2i,layer: int) -> float:
	var board = index.find_kind(cell,0,BOARD)
	if board in _heights: return _heights[board]+layer*RISE
	if _preview_rect.has_point(cell): return _preview_height+layer*RISE
	return _world.get_ref().terrain_height(lot_origin+(Vector2(cell)+Vector2.ONE*.5)*CELL,bool(_side))+DECK+layer*RISE

func foundation(board: Piece) -> float:
	if not board in _ranges: return -.28
	return _ranges[board].x-_heights[board]-.03

func _register(board: Piece,adding: bool,notify: bool):
	var cells = _metres(board.rect)
	var w = _world.get_ref()
	for z in range(cells.position.y,cells.end.y):
		for x in range(cells.position.x,cells.end.x):
			var k = Vector3i(x,_side,z)
			var count = footprint.get(k,0)+(1 if adding else -1)
			if count: footprint[k] = count
			else: footprint.erase(k)
			if notify: w.dirty(k)
	if adding: _ranges[board] = _range(board.rect)
	else:
		_ranges.erase(board)
		_heights.erase(board)

# Relevel only components touching changed boards, including both sides of a split.
func _level_component(first: Piece,seen: Dictionary):
	if first in seen: return
	var queue = [first]
	seen[first] = true
	var high = -INF
	var i = 0
	while i < queue.size():
		var board = queue[i]
		i += 1
		high = maxf(high,_ranges[board].y+DECK)
		for other in index.query(board.rect.grow(1),0):
			if other in seen or other.kind != BOARD or not _adjacent(board.rect,other.rect): continue
			seen[other] = true
			queue.append(other)
	for board in queue:
		if _heights.get(board) == high: continue
		_heights[board] = high
		for layer in LEVELS:
			for item in index.query(board.rect,layer): dirty[chunk(item)] = true

func apply_change(change: Change,reverse=false):
	if change.checkpoint:
		var w = _world.get_ref()
		var saved = change.checkpoint
		change.checkpoint = _checkpoint(change)
		for id in saved.items:
			var entry = saved.items[id]
			if entry[0]: w.items[id] = entry[0]
			else: w.items.erase(id)
			if entry[1]: w.known[id] = true
			else: w.known.erase(id)
			if entry[2]: w.flora.data.quality[id] = entry[2]
			elif w.flora.data.has('quality'): w.flora.data.quality.erase(id)
		w.held = saved.held
		w.inventory_revision += 1
	super.apply_change(change,reverse)
	_preview_rect = Rect2i()
	var seen = {}
	for item in change.removed:
		if not item.level and item.kind == BOARD: _register(item,reverse,true)
	for item in change.added:
		if not item.level and item.kind == BOARD: _register(item,not reverse,true)
	for group in [change.removed,change.added]:
		for item in group:
			if item.level or item.kind != BOARD: continue
			for board in index.query(item.rect.grow(1),0):
				if board.kind == BOARD: _level_component(board,seen)

func restore(data: Dictionary):
	footprint.clear()
	_ranges.clear()
	_heights.clear()
	_preview_rect = Rect2i()
	last_position = data.get('position',Vector2.ZERO)
	super.restore(data)
	for item in parts:
		if not item.level and item.kind == BOARD: _register(item,true,false)
	var seen = {}
	for board in _ranges: _level_component(board,seen)
	update_view(last_position)

func walking_height(p: Vector2,allow_upper=true) -> float:
	if not _heights: return -INF
	var board = index.find_kind(cell_at(p),0,BOARD)
	if not board: return -INF
	var h = _heights[board]
	if not allow_upper or p.distance_squared_to(last_position) >= 1.: return h
	if ramp and ramp.bounds().has_point(p): return h+(ramp.level+ramp.progress(p))*RISE
	return h+storey*RISE if storey and floor_at(p,storey) else h

func blocked(p: Vector2,ground_only=false) -> bool:
	if not _heights: return false
	if not (ramp or storey) or (not ground_only and p.distance_squared_to(last_position)<1.): return super.blocked(p)
	# Animals collide with ground-floor walls even beside an upstairs player.
	var flight = ramp
	var layer = storey
	ramp = null
	storey = 0
	var result = super.blocked(p)
	ramp = flight
	storey = layer
	return result

func step_to(p: Vector2):
	if (ramp and not ramp.bounds().has_point(p) and destination(p)<0) or (not ramp and storey and not floor_at(p,storey) and not stairs_at(cell_at(p),storey)):
		ramp = null
		storey = 0
	super.step_to(p)
	ground = walking_height(p)
	if ground == -INF: ground = _world.get_ref().terrain_height(p,bool(_side))

func update_view(p: Vector2) -> bool:
	step_to(p)
	var on_floor = ramp != null or floor_at(p,storey)
	var next_level = storey+1 if ramp and ramp.progress(p)>.5 else storey
	var changed = inside != on_floor or visible_level != next_level
	inside = on_floor
	visible_level = next_level
	return changed
