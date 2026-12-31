extends RefCounted

const ORIGIN = Vector2(-7,-5)
const SITE = Rect2i(0,0,24,40)
const LEVELS = 8
const CELL = .25
const SITE_BOUNDS = Rect2(ORIGIN,Vector2(SITE.size)*CELL)
const REACH = 1.15
const NO_REFUND_SPACE = '背包与储物箱没有足够空间'
const HEIGHT = 8
const RISE = HEIGHT*CELL
const MIN_WINDOW = 2
const MAX_WINDOW = HEIGHT-2
const DECK = .25
enum { BOARD, WALL, WINDOW, DOOR, TABLE, BED, ROOF, STAIRS, CHAIR, CABINET,
	BOOKCASE, SOFA, TV, DESK, STOVE, SINK, FRIDGE, PLANT, LAMP, SCREEN, BENCH, PLANTER, FENCE, LANTERN }
const Bag = preload('res://bag.gd')
static var NAMES = Bag.NAMES.slice(Bag.BOARD,Bag.LANTERN+1)
const HOUSE = KEY_F6
const FURNISH = KEY_F7
const WALL_VIEW = KEY_F8
enum { AUTO_WALLS, HALF_WALLS, FULL_WALLS }
const WALL_VIEWS = ['自动','半墙','全墙']
const ROOM_SIZE = Vector2i(12,12)
const TOOLS = {HOUSE:'整屋落成',KEY_L:'直线墙 / 栅栏',KEY_U:'矩形地板 / 屋顶',KEY_O:'绘制房间',KEY_J:'沿楼板铺顶',
	KEY_K:'区域拆除',KEY_P:'区域涂装',KEY_EQUAL:'区域替换材质',KEY_M:'移动构件',KEY_9:'复制构件',KEY_C:'吸管取样',
	KEY_HOME:'框选移动',KEY_INSERT:'框选复制',KEY_T:'房间模板 · 切换户型',KEY_0:'切换楼层显示',
	KEY_N:'切换自动吸附',KEY_BACKSPACE:'取消选区 · 单件放置'}
enum { ADJACENT, ISOLATED, BELOW, ALL_LEVELS }
const VIEWS = ['邻层参照','仅本层','本层及以下','全楼']
const ROOMS = ['寝室','书斋','厨房']
const WIDER = -11
const SHORTER = -12
const LONGER = -13
const GATE = 5
const PANEL_START = 3
const PROTECTED = '原有构件不能改动或复制'
const RESERVED = '请留出通道与互动区域'
const FINISHES = {BOARD:['松木','榻榻米','青石'], WALL:['米白','深木','白灰','拼板木墙','砌石墙','朱漆格墙'], ROOF:['青瓦','赤瓦','墨瓦','神社歇山顶'],
	TABLE:['木桌','残旧供奉箱','供奉箱','铃绳供奉台','长明供奉台','手水钵','御神镜','月井','祭坛'],
	SCREEN:['屏风','绘马架','风铃架'], FENCE:['木栅栏','朱栏','朱柱','注连绳'],
	DOOR:['木格','茶绿暖帘','绛红暖帘','靛青暖帘','琥珀暖帘','朱漆鸟居'], WINDOW:['透空','灯纸','烟蓝玻璃'], LANTERN:['石灯笼','朱提灯']}
const HouseCatalog = preload('res://data/buildings/house_catalog.gd')
static var SIZES = HouseCatalog.sizes
static var COST = HouseCatalog.prices
const UPHILL = [Vector2.UP,Vector2.RIGHT,Vector2.DOWN,Vector2.LEFT]
const FURNITURE_HEIGHT = { TABLE:.72, BED:.55, CHAIR:.91, CABINET:1.9,
	BOOKCASE:1.8, SOFA:.88, TV:1.1, DESK:.86, STOVE:.9, SINK:1.14, FRIDGE:1.7,
	PLANT:.91, LAMP:1.5, SCREEN:1.6, BENCH:.47, PLANTER:.65, FENCE:.82, LANTERN:1.1 }

class Piece:
	var lot_origin = ORIGIN
	var fixed = false
	var kind: int
	var rect: Rect2i
	var turn: int
	var level: int
	var opened = false
	var inscription = ''
	var prefabs = 0
	var finish = 0
	var panes = 4
	var sill = 2
	func elevation() -> float:
		return DECK+level*RISE
	func exit_strip(upper: bool) -> Rect2i:
		var strip = rect
		var axis = 1-turn%2
		var positive = (UPHILL[turn][axis] > 0) == upper
		strip.position[axis] = rect.end[axis] if positive else rect.position[axis]-1
		strip.size[axis] = 1
		return strip
	func landing(size: Vector2i,p: Vector2) -> Vector2i:
		var delta = Vector2i(UPHILL[turn])
		var origin = Vector2i(((p-lot_origin)/CELL).floor())
		for axis in 2:
			if delta[axis] < 0: origin[axis] = rect.position[axis]-size[axis]
			elif delta[axis] > 0: origin[axis] = rect.end[axis]
			else:
				var offset = origin[axis]-rect.position[axis]
				origin[axis] = rect.position[axis]+mini(offset/size[axis]*size[axis],rect.size[axis]-size[axis])
		return origin
	func _init(k,cell,rotation=0,floor_index=0,size=Vector2i.ZERO):
		kind = k
		turn = int(rotation)
		level = floor_index
		if size == Vector2i.ZERO: size = HouseCatalog.sizes[k]
		rect = Rect2i(cell,Vector2i(size.y,size.x) if turn%2 else size)
	func bounds() -> Rect2:
		return Rect2(lot_origin+Vector2(rect.position)*CELL,Vector2(rect.size)*CELL)
	func progress(p: Vector2) -> float:
		# A 45° stair runs one horizontal cell per vertical cell.
		return .5+(p-bounds().get_center()).dot(UPHILL[turn])/RISE
	func fits_under(furniture: Piece) -> bool:
		if not FURNITURE_HEIGHT.has(furniture.kind): return false
		var overlap = bounds().intersection(furniture.bounds())
		var start = minf(progress(overlap.position),progress(overlap.end))
		var height = FURNITURE_HEIGHT[furniture.kind]
		if furniture.kind == TABLE: height = [.72,.56,.56,1.7,1.7,1.0,1.21,.66,1.13][furniture.finish]
		elif furniture.kind == FENCE: height = [.82,.82,2.0,1.74][furniture.finish]
		return start*RISE >= height+.25

	func size_local() -> Vector2i:
		return Vector2i(rect.size.y,rect.size.x) if turn%2 else rect.size
	func copy_at(pos: Vector2i,rotation: int) -> Piece:
		var other = Piece.new(kind,pos,rotation,level,size_local())
		other.lot_origin = lot_origin
		other.opened = opened
		other.inscription = inscription
		other.finish = finish
		other.panes = panes
		other.sill = sill
		return other

# A gesture is one transaction. Moves and finish changes replace pieces, never
# mutate the objects retained by earlier commands.
class Change:
	var equipment = Bag.HAMMER
	var added = []
	var removed = []
	var positions = {}
	var cost = Vector3i.ZERO
	var panels = Vector2i.ZERO
	var stock = {}
	var materials = {}
	var checkpoint = {}
	var error = ''
	var conflict: Piece
	var piece: Piece:
		get: return added[0] if added else removed[0]

# Static scenery and the foundation lot supply their own construction state.
var bag:
	get:
		if bag == null: bag = Bag.new()
		return bag
var lot_origin = ORIGIN
var lot = SITE
var lot_bounds = SITE_BOUNDS
var reserved: Array[Rect2] = []
var ground_furniture := false
var _layout_count = 0
var _layout_switches = {}
var finishes = {BOARD:0,WALL:0,ROOF:0,DOOR:0,WINDOW:0,LANTERN:0,TABLE:0,SCREEN:0,FENCE:0}
var parts: Array[Piece] = []
var history: Array[Change] = []
var redo: Array[Change] = []
var editing: bool:
	get: return bag.building
var inside = false
var cursor = Vector2i(8,16):
	set(value):
		cursor = value
		_aimed = false
# Direct coordinate assignments are exact origins; point() targets a cell
# under the pointer or directional cursor, not necessarily the first cell.
var _aimed = false
var dragging = false
var _press_cell: Vector2i
var _opening_start: Vector2i
var _press_tool: int
var _press_anchor: Vector2i
var _press_turn: int
var _press_player: Vector2
var kind: int:
	get: return bag.blueprint-Bag.BOARD
var turn = 0
var level = 0
var storey = 0
var ground = .07
var ramp: Piece
var last_position = Vector2.ZERO
var visible_level = 0
var repeat = false
var demolishing = false
var removal: Piece
var sizes = SIZES.duplicate()
var panes = 4
var sill = 2
var status = ''
var reason = ''
var index = preload('res://cabin_index.gd').new()
var revision = 0
var dirty = {}
var tool = 0
var anchor = Vector2i(-1,-1)
var moving: Piece
var group = []
var group_bounds = Rect2i()
var source: Piece
var room = 0
var visibility = ADJACENT
var wall_view = AUTO_WALLS
var snap = false
var draft: Change
var selection = Rect2i()
var renderer = preload('res://cabin_art.gd').new()

func configure_lot(origin: Vector2,size: Vector2i):
	lot_origin = origin
	lot = Rect2i(Vector2i.ZERO,size)
	lot_bounds = Rect2(origin,Vector2(size)*CELL)
	cursor = cursor.clamp(Vector2i.ZERO,size-Vector2i.ONE)
	for item in parts:
		item.lot_origin = origin
		dirty[chunk(item)] = true

func piece(type: int,pos: Vector2i,rotation = 0,floor_index = 0,size = Vector2i.ZERO) -> Piece:
	var item = Piece.new(type,pos,rotation,floor_index,size)
	item.lot_origin = lot_origin
	return item

func add_layout(item: Piece) -> String:
	var error = geometry_error(item,Vector2.INF,true)
	if error: return error
	parts.append(item)
	index.update(item,true,item.kind == ROOF)
	if renderer.chunks: touch_piece(item)
	else: dirty[chunk(item)] = true
	revision += 1
	return ''

# Fixed pieces stay at the front of parts through every edit and undo.
func protect_layout():
	reset_tool()
	history.clear()
	redo.clear()
	for i in range(_layout_count,parts.size()): _protect(parts[i])

func _protect(item: Piece):
	_layout_count += 1
	item.fixed = true
	if item.kind in [DOOR,LAMP,LANTERN]: _layout_switches[item] = item.opened

func protect_piece(item: Piece):
	if item.fixed: return
	reset_tool()
	history.clear()
	redo.clear()
	var i = parts.find(item,_layout_count)
	parts[i] = parts[_layout_count]
	parts[_layout_count] = item
	_protect(item)

func is_protected(item: Piece) -> bool:
	return item != null and item.fixed

func focus_bounds() -> Rect2:
	if tool: return Rect2(lot_origin+Vector2(selection.position)*CELL,Vector2(selection.size)*CELL)
	if not demolishing: return preview().bounds()
	if removal: return removal.bounds()
	return Rect2(lot_origin+Vector2(cursor)*CELL,Vector2.ONE*CELL)

func preview(type = -1) -> Piece:
	var aim = type < 0 and _aimed and not tool and not demolishing
	if type < 0: type = kind
	var item = piece(type,cursor,turn,level,sizes[type])
	if aim:
		if type == WALL: _fit_wall(item)
		elif type in [WINDOW,DOOR]: _fit_opening(item)
	item.panes = panes
	item.finish = finishes.get(type,0)
	item.opened = type == DOOR and item.finish == GATE
	item.sill = sill
	return item

# Use the board's own edges, even when it is a partial tile. At a corner
# prefer the selected axis, then the side still missing its wall.
func _fit_wall(item: Piece):
	var board = index.find_kind(cursor,level,BOARD)
	if not board: return
	var rect: Rect2i = board.rect
	var best = -3
	for axis in [turn%2,1-turn%2]:
		var across = 1-axis
		var edge = mini(cursor[across]-rect.position[across],rect.end[across]-1-cursor[across])
		var width = mini(sizes[WALL].x,rect.size[axis])
		var start = cursor
		start[axis] = mini(cursor[axis],rect.end[axis]-width)
		var end = start
		end[axis] += width-1
		if _corner(start,axis): start[axis] += 1
		if _corner(end,axis): end[axis] -= 1
		var length = end[axis]-start[axis]+1
		if length <= 0: continue
		var score = int(edge == 0)*4+int(rect.size[axis] > 1)
		if index.find_kind(start,level,WALL) or index.find_kind(end,level,WALL): score -= 2
		if score <= best: continue
		best = score
		item.turn = axis+2*(turn/2)
		item.rect = Rect2i(start,Vector2i.ONE)
		item.rect.size[axis] = length

func _corner(cell: Vector2i,axis: int) -> bool:
	var wall = index.find_kind(cell,level,WALL)
	return wall != null and wall.turn%2 != axis

func _fit_opening(item: Piece):
	var drawn = dragging and cursor != _opening_start
	var start = _opening_start if drawn else cursor
	var wall = index.find_kind(start,level,WALL)
	if not wall and not drawn: return
	var axis = wall.turn%2 if wall else (cursor-start).abs().max_axis_index()
	var width = sizes[item.kind].x
	var pos = start
	var delta = cursor[axis]-start[axis]
	if drawn and item.kind == WINDOW:
		width = clampi(absi(delta)+1,2,8)
		if delta < 0: pos[axis] -= width-1
	else:
		# A click or fixed-width door slides back at the end of a run.
		var ends = Vector2i.ZERO
		for side in 2:
			var cell = start
			for i in width-1:
				cell[axis] += 2*side-1
				var next = index.find_kind(cell,level,WALL)
				if not next or next.turn%2 != axis: break
				ends[side] += 1
		if item.kind == WINDOW: width = maxi(2,mini(width,ends.x+ends.y+1))
		pos[axis] -= mini(width-1,ends.x) if delta < 0 else clampi(width-1-ends.y,0,ends.x)
	item.turn = axis+2*(turn/2)
	item.rect = Rect2i(pos,Vector2i.ONE)
	item.rect.size[axis] = width

func touches(p: Vector2, item: Piece) -> bool:
	var b = item.bounds()
	return p.distance_squared_to(p.clamp(b.position,b.end)) < .19*.19

func cell_at(p: Vector2) -> Vector2i:
	return Vector2i(((p-lot_origin)/CELL).floor())

func floor_at(p: Vector2, layer: int) -> bool:
	return index.find_kind(cell_at(p),layer,BOARD) != null

func stairs_at(cell: Vector2i,layer: int) -> Piece:
	var stair = index.find_kind(cell,layer,STAIRS)
	# On a shared landing the approach end selects the flight, not its height.
	if not layer or (stair and stair.exit_strip(false).has_point(cell_at(last_position))): return stair
	var below = index.find_kind(cell,layer-1,STAIRS)
	return below if below else stair

# The stair strip has exactly two exits. Landing support is tested at the
# destination, not inferred from the existence of a staircase or edit grid.
func destination(p: Vector2) -> int:
	if not ramp: return storey
	if ramp.bounds().has_point(p): return ramp.level
	var upper = ramp.progress(p) >= 1
	var cell = cell_at(p)
	if not lot.has_point(cell) or not ramp.exit_strip(upper).has_point(cell): return -1
	var layer = ramp.level+int(upper)
	if layer and not index.find_kind(cell,layer,BOARD): return -1
	return layer

func blocked(p: Vector2) -> bool:
	var layer = destination(p)
	if layer < 0: return true
	if ramp and ramp.bounds().has_point(p): return false
	var cell = cell_at(p)
	var stair = stairs_at(cell,layer)
	if stair:
		return not stair.exit_strip(layer > stair.level).has_point(cell_at(last_position))
	if not ramp and layer and not index.find_kind(cell,layer,BOARD): return true
	if not lot.grow(1).has_point(cell): return false
	var low = cell_at(p-Vector2.ONE*.19)
	var high = cell_at(p+Vector2.ONE*.19)
	for y in range(low.y,high.y+1):
		for x in range(low.x,high.x+1):
			for item in index.at(Vector2i(x,y),layer):
				if item.kind in [BOARD,WINDOW,ROOF,STAIRS]: continue
				if item.kind == DOOR and item.opened:
					if item.finish != GATE or absf((p-item.bounds().get_center())[item.turn%2]) < .66: continue
				if touches(p,item): return true
	return false

func step_to(p: Vector2):
	if ramp and not ramp.bounds().has_point(p):
		var layer = destination(p)
		if layer < 0: return
		storey = layer
		ramp = null
	if not ramp:
		ramp = stairs_at(cell_at(p),storey)
		if ramp: storey = ramp.level
	last_position = p
	ground = DECK+storey*RISE
	if ramp: ground += ramp.progress(p)*RISE
	elif not storey and not floor_at(p,0): ground = .07

func update_view(p: Vector2) -> bool:
	step_to(p)
	var on_floor = ground >= DECK
	var next_level = storey+1 if ramp and ramp.progress(p) > .5 else storey
	var changed = inside != on_floor or visible_level != next_level
	inside = on_floor
	visible_level = next_level
	return changed

func near_site(p: Vector2) -> bool:
	return p.distance_squared_to(p.clamp(lot_bounds.position,lot_bounds.end)) < REACH*REACH

func interactive(item: Piece) -> bool:
	return item.kind == DOOR or (inside and FURNITURE_HEIGHT.has(item.kind))

func nearby(p: Vector2):
	if ramp: return null
	var best = null
	var distance = REACH
	if not near_site(p): return null
	var candidates = index.query(Rect2i(cell_at(p),Vector2i.ONE).grow(ceili(REACH/CELL)),storey)
	for item in candidates:
		if not interactive(item): continue
		var b = item.bounds()
		var target = p.clamp(b.position,b.end)
		var d = p.distance_to(target)
		if d >= distance: continue
		var clear = true
		for wall in candidates:
			if wall == item or wall.kind not in [WALL,DOOR] or wall.opened: continue
			var bounds = wall.bounds()
			var box = AABB(Vector3(bounds.position.x,0,bounds.position.y),Vector3(bounds.size.x,1,bounds.size.y))
			if box.intersects_segment(Vector3(p.x,.5,p.y),Vector3(target.x,.5,target.y)) != null:
				clear = false
				break
		if clear:
			best = item
			distance = d
	return best

func hint(p: Vector2) -> String:
	var item = nearby(p)
	if not item: return ''
	if item.kind == DOOR: return '关门' if item.opened else '拉开木门'
	if item.kind in [LAMP,LANTERN]: return ('点亮' if item.opened else '熄灭')+NAMES[item.kind]
	return '查看' + NAMES[item.kind]

# An obstacle can meet the foot of a stair on this floor or the head of
# one below. Only stairs bordering the footprint can reserve its cells.
func covers_exit(rect: Rect2i,layer: int) -> bool:
	for axis in 2:
		for edge in [rect.position[axis]-1,rect.end[axis]]:
			var cell = rect.position
			cell[axis] = edge
			for i in rect.size[1-axis]:
				var stair = index.find_kind(cell,layer,STAIRS)
				if stair and stair.exit_strip(false).intersects(rect): return true
				if layer:
					var below = index.find_kind(cell,layer-1,STAIRS)
					if below and below.exit_strip(true).intersects(rect): return true
				cell[1-axis] += 1
	return false

func exit_error(stair: Piece,upper: bool) -> String:
	var strip = stair.exit_strip(upper)
	if not lot.encloses(strip): return '请给楼梯出口留一格'
	for other in index.query(strip,stair.level+int(upper)):
		if other != moving and other.kind not in [BOARD,ROOF]: return '楼梯出口被挡住了'
	return ''

# Each wall cell must rest on a board on this floor, including across board seams.
func wall_error(cell: Vector2i, layer: int, p: Vector2,layout = false) -> String:
	if not lot.has_point(cell): return '越过宅地边界'
	var supported = false
	for part in index.at(cell,layer):
		if part.kind == BOARD: supported = true
		elif part.kind != ROOF: return '已占用：'+NAMES[part.kind]
	if covers_exit(Rect2i(cell,Vector2i.ONE),layer): return '请留出楼梯出口'
	if not supported: return '需要地板'
	var corner = lot_origin+Vector2(cell)*CELL
	if not layout and not layer and _reserved(Rect2(corner,Vector2.ONE*CELL)): return RESERVED
	if layer == storey and p.distance_squared_to(p.clamp(corner,corner+Vector2.ONE*CELL)) < .19*.19: return '律站在这里'
	return ''

func check(item: Piece,p: Vector2) -> String:
	if item.kind == DOOR: return placement(item,p).error
	var error = geometry_error(item,p)
	return error if error else quote_piece(item).error

func quote_piece(item: Piece) -> Change:
	var change = Change.new()
	change.added.append(item)
	quote(change)
	return change

func quote(change: Change):
	for item in change.removed:
		change.cost -= price(item)
		change.panels -= panel_price(item)
	for item in change.added:
		change.cost += price(item)
		change.panels += panel_price(item)
	change.error = material_error(change.cost,change.equipment,change.panels)

func available_stock() -> Vector3i:
	return bag.available_stock()

func finish_error(item: Piece) -> String:
	if item.kind == DOOR and item.finish == GATE and 'torii' not in bag.unlocked: return '尚未解锁朱漆鸟居图纸'
	if item.kind == LANTERN and item.finish == 1 and 'lantern' not in bag.unlocked: return '尚未解锁朱提灯图纸'
	return ''

func _reserved(bounds: Rect2) -> bool:
	for area in reserved:
		if area.intersects(bounds): return true
	return false

func geometry_error(item: Piece,p: Vector2,layout = false) -> String:
	item.lot_origin = lot_origin
	if not layout:
		var locked = finish_error(item)
		if locked: return locked
		if reserved and not item.level and item.kind not in [BOARD,ROOF,WINDOW,WALL] and _reserved(item.bounds()): return RESERVED
	if item.level < 0 or item.level >= LEVELS: return '楼层超出范围'
	if item.kind == WINDOW and (item.sill < 1 or item.panes < MIN_WINDOW or item.sill+item.panes >= HEIGHT): return '窗框超出墙面'
	if not lot.encloses(item.rect): return '越过宅地边界'
	if item.kind == STAIRS and item.level == LEVELS-1: return '已到顶层'
	if item.kind == STAIRS:
		for upper in [false,true]:
			var error = exit_error(item,upper)
			if error: return error
	if item.kind == WALL:
		for i in item.rect.get_area():
			var cell = item.rect.position+Vector2i(i%item.rect.size.x,i/item.rect.size.x)
			var error = wall_error(cell,item.level,p,layout)
			if error: return error
		return ''
	if item.kind not in [BOARD,ROOF,WINDOW] and covers_exit(item.rect,item.level): return '请留出楼梯出口'
	var support = 0
	if item.kind == STAIRS and item.level:
		for below in index.query(item.rect,item.level-1):
			if below.kind != STAIRS: continue
			if below.rect != item.rect or below.turn != item.turn: return '请与下层楼梯同向、同宽并对齐'
			support = item.rect.get_area()
	if item.kind == BOARD and item.level:
		for other in index.query(item.rect,item.level-1):
			if other.kind == ROOF: return '下层已有屋顶'
			if other.kind == STAIRS: return '请留出梯井'
			if other.kind == BOARD: support += item.rect.intersection(other.rect).get_area()
	# The top landing has no floorboards across its stairwell. Its ceiling
	# may span the opening, but a flight on this level still needs headroom.
	if layout and item.kind == ROOF and item.level:
		for below in index.query(item.rect,item.level-1):
			if below.kind == STAIRS: support += item.rect.intersection(below.rect).get_area()
	if item.kind in [ROOF,STAIRS]:
		for other in index.query(item.rect,item.level+1):
			if other.kind == BOARD: return '上层已有楼板' if item.kind == ROOF else '先腾出上层梯井'
	for other in index.query(item.rect,item.level):
		if item.kind == WINDOW:
			if other.kind == WINDOW: return '已有格窗'
			if other.kind == WALL and other.turn%2 == item.turn%2:
				if other.fixed and not layout: return PROTECTED
				support += item.rect.intersection(other.rect).get_area()
		elif other.kind == BOARD:
			if item.kind == BOARD: return '已有地板'
			support += item.rect.intersection(other.rect).get_area()
		elif item.kind == ROOF or other.kind == ROOF:
			if item.kind == other.kind: return '已有屋顶'
			if item.kind == STAIRS or other.kind == STAIRS: return '梯井不能封顶'
		elif item.kind != BOARD:
			if item.kind == STAIRS and item.fits_under(other): continue
			if other.kind == STAIRS and other.fits_under(item): continue
			return '已有构件'
	if support != item.rect.get_area():
		if item.kind == WINDOW: return '需要同向连续实墙'
		if item.kind == BOARD:
			if item.level: return '下方缺少楼板'
		elif not (ground_furniture and not item.level and item.kind in FURNITURE_HEIGHT): return '需要地板'
	if item.level == storey and item.kind not in [BOARD,ROOF,WINDOW] and touches(p,item): return '律站在这里'
	return ''

func price(item: Piece) -> Vector3i:
	var area = item.rect.get_area()
	var units = ceili(area/4.0)
	match item.kind:
		BOARD: return Vector3i(0,units,0) if item.finish == 2 else Vector3i(units,0,0)
		ROOF: return Vector3i(0,units,0)
		WALL: return Vector3i.ZERO if item.finish >= PANEL_START and item.finish < PANEL_START+Bag.PANELS.size() else Vector3i(area,units,0)
		FENCE: return Vector3i(area,0,0)
		WINDOW: return Vector3i(units,0,ceili(area*item.panes/8.0))
		STAIRS: return Vector3i(ceili(area*6.0/64),ceili(area*3.0/64),0)
	return COST[item.kind]

func panel_price(item: Piece) -> Vector2i:
	var panels = Vector2i.ZERO
	if item.kind == WALL and item.finish >= PANEL_START and item.finish < PANEL_START+Bag.PANELS.size():
		panels[item.finish-PANEL_START] = item.rect.get_area()
	return panels

func material_error(cost: Vector3i,equipment = Bag.HAMMER,panels := Vector2i.ZERO) -> String:
	var left = bag.available_stock()-cost
	if left.x < 0: return '木材不足'
	if left.y < 0: return '石材不足'
	if left.z < 0: return '玻璃不足'
	if equipment >= 0 and bag.items[equipment] < 1: return equipment_error(equipment)
	for i in 2:
		if panels[i] > 0 and panels[i] > bag.available_panel(i): return Bag.NAMES[Bag.PANELS[i]]+'不足，请在北山制作'
	if (cost.x < 0 or cost.y < 0 or cost.z < 0 or panels.x < 0 or panels.y < 0) and not bag.can_change_stock(-cost,-panels): return NO_REFUND_SPACE
	return ''

func equipment_error(equipment: int) -> String:
	if bag.find_slot(equipment) < 0: return '请先取回'+Bag.NAMES[equipment]
	return Bag.NAMES[equipment]+'损坏，请先修理'

func touch_piece(item: Piece):
	dirty[chunk(item)] = true
	if ground_furniture and not item.level and item.kind == BOARD:
		# A floor can replace part of a furniture plinth in a neighbouring chunk.
		for furnishing in index.query(item.rect,0):
			if furnishing.kind in FURNITURE_HEIGHT: dirty[chunk(furnishing)] = true
	elif item.kind == WINDOW:
		for wall in index.query(item.rect,item.level):
			if wall.kind == WALL: dirty[chunk(wall)] = true
	elif item.kind == ROOF:
		if item.finish == 3:
			for tile in parts:
				if tile.kind == ROOF and tile.level == item.level and tile.finish == 3: dirty[chunk(tile)] = true
		# Only roof runs parallel to this tile's slope can change height.
		var strip = item.rect
		var axis = 1-item.turn%2
		strip.position[axis] = 0
		strip.size[axis] = lot.size[axis]
		for tile in index.query(strip,item.level):
			if tile.kind == ROOF and tile.turn%2 == item.turn%2: dirty[chunk(tile)] = true

func chunk(item: Piece) -> Vector3i:
	return Vector3i(item.rect.position.x/8,item.rect.position.y/8,item.level)

func apply_change(change: Change,reverse=false):
	# Swap the compact supply checkpoint; one copy suffices in both directions.
	if change.stock:
		var saved = bag.stock_snapshot()
		bag.restore_stock(change.stock)
		change.stock = saved
	var erase = change.added if reverse else change.removed
	var add = change.removed if reverse else change.added
	for item in erase:
		index.update(item,false,item.kind == ROOF)
		touch_piece(item)
	if erase:
		var keep = 0
		var gone = {}
		for item in erase: gone[item] = true
		for i in parts.size():
			if parts[i] in gone:
				if not reverse: change.positions[parts[i]] = i
			else:
				parts[keep] = parts[i]
				keep += 1
		parts.resize(keep)
	if reverse:
		for item in change.positions: parts.insert(change.positions[item],item)
	else: parts.append_array(add)
	for item in add:
		index.update(item,true,item.kind == ROOF)
		touch_piece(item)
	revision += 1

func commit(change: Change) -> String:
	if change.error: return change.error
	var before = bag.stock_snapshot()
	if not bag.change_stock(-change.cost,-change.panels,change.equipment):
		if bag.items[change.equipment] < 1: return equipment_error(change.equipment)
		return NO_REFUND_SPACE
	apply_change(change)
	change.stock = before
	history.append(change)
	redo.clear()
	return ''

func removal_target() -> Piece:
	var target: Piece
	var priority = -1
	for item in index.at(cursor,level):
		var rank = 2
		if item.kind == BOARD: rank = 0
		elif item.kind == STAIRS: rank = 1
		elif item.kind == ROOF: rank = 3 if demolishing or kind == ROOF else 1
		elif item.kind == WINDOW: rank = 4
		if not item.fixed: rank += 5
		if rank > priority:
			priority = rank
			target = item
	return target

func removal_error(target: Piece,p: Vector2,removed = {}) -> String:
	if not target: return '光标处没有构件'
	if target.fixed: return PROTECTED
	if target == ramp or (target.kind == BOARD and target.level == storey and touches(p,target)): return '律站在这里'
	if target.kind == BOARD:
		for item in index.query(target.rect,target.level):
			if item != target and not removed.has(item): return '先拆除地板上的构件'
		for item in index.query(target.rect,target.level+1):
			if item.kind == BOARD: return '先拆除上层楼板'
	elif target.kind == STAIRS:
		var above = index.find_kind(target.rect.position,target.level+1,STAIRS)
		if above and not removed.has(above): return '先拆除上层楼梯'
	elif target.kind == WALL:
		for item in index.query(target.rect,target.level):
			if item.kind == WINDOW and not removed.has(item): return '先拆除格窗'
	return ''

func demolition(target: Piece,p: Vector2) -> Change:
	var change = Change.new()
	change.equipment = Bag.build_tool(KEY_DELETE)
	if target:
		change.removed.append(target)
		validate(change,p)
	else: change.error = '光标处没有构件'
	return change

func remove_piece(p: Vector2) -> String:
	var target = removal_target()
	var error = commit(demolition(target,p))
	return error if error else '已拆除'+NAMES[target.kind]

func interact(p: Vector2) -> String:
	var item = nearby(p)
	if not item: return ''
	match item.kind:
		DOOR:
			if item.opened and touches(p,item): return '让开门口再关门'
			item.opened = not item.opened
			touch_piece(item)
			return '门已打开，可以走过去' if item.opened else '门已关好'
		LAMP,LANTERN:
			item.opened = not item.opened
			touch_piece(item)
			return NAMES[item.kind]+('已熄灭' if item.opened else '已点亮')
		TABLE: return '桌上摊着鸣坂商店街的春祭传单。'
		BED: return '床头留着一枚褪色的北山御守。'
		CHAIR: return '椅垫是用旧浴衣缝的。'
		CABINET: return '柜里叠着晒过的棉被，带着淡淡的木香。'
		BOOKCASE: return '一排旧漫画中间夹着一本鸣坂町志。'
		SOFA: return '坐垫缝里卡着一枚十圆硬币。'
		TV: return '电视机上贴着手写的频道表，三频道被圈了起来。'
		DESK: return '摊开的作业本上，画了一张北山参道的地图。'
		STOVE: return '灶上的搪瓷锅还留着味噌汤的香气。'
		SINK: return '水槽边沾着几片刚洗下来的萝卜叶。'
		FRIDGE: return '冰箱门上吸着一张商店街的特价单。'
		PLANT: return '新叶刚刚展开，颜色比老叶浅得多。'
		SCREEN: return '竹条之间透过一线光。'
		BENCH: return '长凳边缘被磨得光滑发亮。'
		PLANTER: return '花箱里开着一丛粉白色的报春花。'
		FENCE: return '栅栏上挂着几缕白色的羊毛。'
	return ''

# An aligned door cuts its own opening. Keep both wall stubs, and reject
# the whole operation rather than silently removing a window on that wall.
func placement(item: Piece,p: Vector2) -> Change:
	var change = Change.new()
	change.added.append(item)
	if item.kind == DOOR:
		var axis = item.turn%2
		var span = 0
		for other in index.query(item.rect,item.level):
			if other.kind != WALL or other.turn%2 != axis: continue
			if other.fixed:
				change.error = PROTECTED
				return change
			span += item.rect.intersection(other.rect).get_area()
			change.removed.append(other)
			if other.rect.position[axis] < item.rect.position[axis]:
				var left = other.copy_at(other.rect.position,other.turn)
				left.rect.size[axis] = item.rect.position[axis]-other.rect.position[axis]
				change.added.append(left)
			if other.rect.end[axis] > item.rect.end[axis]:
				var right = other.copy_at(other.rect.position,other.turn)
				right.rect.position[axis] = item.rect.end[axis]
				right.rect.size[axis] = other.rect.end[axis]-item.rect.end[axis]
				change.added.append(right)
		if (span or (dragging and cursor != _opening_start)) and span != SIZES[DOOR].x:
			change.error = '需要同向连续实墙'
			return change
		# Revalidate surviving windows after their new support is staged.
		for i in range(1,change.added.size()):
			for window in index.query(change.added[i].rect,item.level):
				if window.kind != WINDOW or window.rect.intersects(item.rect): continue
				change.removed.append(window)
				change.added.append(window)
	validate(change,p)
	return change

func place(item: Piece,p: Vector2) -> String:
	return commit(placement(item,p))

# Stage geometry in the cell index only. Later pieces see earlier support (room
# walls on their new floor); a rejected preview never touches stock or history.
func validate(change: Change,p: Vector2,painting = false):
	var removed = {}
	for item in change.removed:
		if item.fixed:
			change.error = PROTECTED
			change.conflict = item
			return
		removed[item] = true
	if not painting:
		for item in removed:
			change.error = removal_error(item,p,removed)
			if change.error:
				change.conflict = item
				return
	if not painting and change.added:
		for item in removed: index.update(item,false,item.kind == ROOF)
		var staged = 0
		for item in change.added:
			change.error = geometry_error(item,p)
			if change.error:
				change.conflict = item
				break
			if staged+1 == change.added.size(): break
			index.update(item,true,item.kind == ROOF)
			staged += 1
		for i in staged:
			var item = change.added[i]
			index.update(item,false,item.kind == ROOF)
		for item in removed: index.update(item,true,item.kind == ROOF)
	if not change.error: quote(change)

func _placing_stair() -> bool:
	return moving.kind == STAIRS if moving else not tool and not demolishing and kind == STAIRS

func point(cell: Vector2i):
	cursor = cell.clamp(Vector2i.ZERO,lot.size-Vector2i.ONE)
	_aimed = true
	if not tool and not demolishing:
		if kind == WALL and index.find_kind(cursor,level,BOARD): return
		if kind in [WINDOW,DOOR] and index.find_kind(cursor,level,WALL): return
	if _placing_stair():
		cursor = cursor / SIZES[BOARD] * SIZES[BOARD]
		return
	if not snap or demolishing or tool in [KEY_K,KEY_C,KEY_P,KEY_EQUAL,KEY_J,KEY_INSERT,KEY_HOME,KEY_T,HOUSE] or (tool in [KEY_M,KEY_9] and not moving): return
	var item = moving.copy_at(cursor,turn) if moving else preview(drawing_kind())
	var footprint = item.rect
	if tool in [KEY_L,KEY_O,KEY_U]: footprint.size = Vector2i.ONE
	var best = 3
	var dest = cursor
	var rotation = turn
	for other in index.query(footprint.grow(2),level):
		if other == moving: continue
		var rect = other.rect
		var options = []
		var align = turn
		if other.kind == WALL and tool not in [KEY_L,KEY_O,KEY_U] and item.kind in [DOOR,WINDOW]:
			align = other.turn%2+2*(turn/2)
			var origin = cursor
			var across = 1-align%2
			origin[across] = rect.position[across]
			options.append(origin)
			if item.kind == DOOR and moving:
				options.clear()
				for edge in [rect.end[align%2],rect.position[align%2]-item.size_local().x]:
					origin[align%2] = edge
					options.append(origin)
		elif other.kind in [WALL,FENCE,BOARD,TABLE,CHAIR]:
			if other.kind == BOARD and item.kind not in [BOARD,ROOF]: continue
			for axis in 2:
				var cross_axis = 1-axis
				for edge in [rect.position[axis]-footprint.size[axis],rect.end[axis]]:
					var origin = cursor
					origin[axis] = edge
					if other.kind in [TABLE,CHAIR]: origin[cross_axis] = rect.get_center()[cross_axis]-footprint.size[cross_axis]/2
					elif absi(rect.position[cross_axis]-cursor[cross_axis]) <= 1: origin[cross_axis] = rect.position[cross_axis]
					options.append(origin)
		for pos in options:
			var distance = (pos-cursor).length_squared()
			if distance < best and lot.has_point(pos):
				dest = pos
				best = distance
				rotation = align
	cursor = dest
	turn = rotation
	_aimed = true

func can_drag() -> bool:
	if not editing or demolishing or picking() or group: return false
	if tool: return tool in [KEY_L,KEY_U,KEY_O,KEY_K,KEY_P,KEY_EQUAL,KEY_INSERT,KEY_HOME]
	return kind in [BOARD,ROOF,WALL,FENCE,WINDOW,DOOR]

func pointer_begin(cell: Vector2i,p: Vector2):
	_press_cell = cell
	_press_tool = tool
	_press_anchor = anchor
	_press_turn = turn
	dragging = true
	pointer_move(cell,p)

func pointer_move(cell: Vector2i,p: Vector2):
	if not dragging: return
	_press_player = p
	tool = _press_tool
	anchor = _press_anchor
	turn = _press_turn
	if cell == _press_cell:
		point(cell)
		if not tool and kind in [WINDOW,DOOR]: _opening_start = cursor
	else:
		if not tool:
			if kind in [BOARD,ROOF]: tool = KEY_U
			elif kind in [WALL,FENCE]: tool = KEY_L
		if tool and anchor.x < 0: anchor = _press_cell
		cursor = cell.clamp(Vector2i.ZERO,lot.size-Vector2i.ONE)
		_aimed = true
	refresh(p)

func pointer_cancel():
	if not dragging: return
	dragging = false
	tool = _press_tool
	anchor = _press_anchor
	turn = _press_turn
	if not tool: draft = null
	point(_press_cell)
	refresh(_press_player)

func pointer_end(cell: Vector2i,p: Vector2) -> String:
	if not dragging: return ''
	pointer_move(cell,p)
	var result = ''
	if tool:
		result = use_tool(p,draft)
		tool = _press_tool
		if result: anchor = _press_anchor
	else: result = commit(draft)
	dragging = false
	if not tool: draft = null
	refresh(p)
	return result

func reset_tool(mode = 0):
	dragging = false
	anchor = Vector2i(-1,-1)
	moving = null
	source = null
	group.clear()
	draft = null
	tool = mode
	repeat = false
	demolishing = false
	removal = null

func action_title() -> String:
	match tool:
		0: return '放置'+NAMES[kind]
		KEY_C: return '吸取构件与材质'
		KEY_M: return '移到这里' if moving else '选取构件'
		KEY_9: return '放置副本' if moving else '选取原件'
		KEY_INSERT,KEY_HOME:
			if group: return '放置组合'
			if anchor.x >= 0: return '选取框内构件'
		KEY_T: return '建造'+ROOMS[room]
		HOUSE: return '整屋落成 · 接着摆家具'
		KEY_EQUAL:
			if not source: return '吸取待替换材质'
		KEY_J: return '确认铺顶'
	return '确定起点' if anchor.x < 0 else '确认选区'

func sample(item: Piece):
	bag.equip(bag.slots.find(Bag.BOARD+item.kind))
	sizes[item.kind] = item.size_local()
	turn = item.turn
	if item.kind in FINISHES: finishes[item.kind] = item.finish
	if item.kind == WINDOW:
		panes = item.panes
		sill = item.sill

func line(change: Change,type: int,start: Vector2i,length: int,axis: int):
	for i in range(0,length,4):
		var pos = start
		pos[axis] += i
		var item = piece(type,pos,axis,level,Vector2i(mini(4,length-i),1))
		item.finish = finishes.get(type,0)
		change.added.append(item)

func pave_rect(change: Change,type: int,rect: Rect2i):
	for y in range(rect.position.y,rect.end.y,4):
		for x in range(rect.position.x,rect.end.x,4):
			var item = piece(type,Vector2i(x,y),turn,level)
			item.rect.size = Vector2i(mini(4,rect.end.x-x),mini(4,rect.end.y-y))
			item.finish = finishes[type]
			change.added.append(item)

# Subtract existing surfaces without disturbing the pieces or their finishes.
func _subtract(uncovered: Array,occupied: Rect2i):
	for i in range(uncovered.size()-1,-1,-1):
		var rect = uncovered[i]
		var cut = rect.intersection(occupied)
		if not cut.has_area(): continue
		uncovered.remove_at(i)
		for axis in 2:
			if rect.position[axis] < cut.position[axis]:
				var left = rect
				left.size[axis] = cut.position[axis]-rect.position[axis]
				uncovered.append(left)
			if rect.end[axis] > cut.end[axis]:
				var right = rect
				right.size[axis] = rect.end[axis]-cut.end[axis]
				right.position[axis] = cut.end[axis]
				uncovered.append(right)
			rect.position[axis] = cut.position[axis]
			rect.size[axis] = cut.size[axis]

func _room_floor(change: Change):
	var uncovered = [selection]
	for part in index.query(selection,level):
		if part.kind == BOARD: _subtract(uncovered,part.rect)
	for rect in uncovered: pave_rect(change,BOARD,rect)

func connected_roof(change: Change):
	var first = index.find_kind(cursor,level,BOARD)
	if not first:
		change.error = '请指向地板'
		return
	var open = [first]
	var seen = {first:true}
	while open:
		var board = open.pop_back()
		selection = selection.merge(board.rect)
		for other in index.query(board.rect.grow(1),level):
			if other.kind != BOARD or seen.has(other): continue
			var overlap = board.rect.grow(1).intersection(other.rect)
			if not board.rect.grow_individual(1,0,1,0).intersects(overlap) and not board.rect.grow_individual(0,1,0,1).intersects(overlap): continue
			seen[other] = true
			open.append(other)
		# Retain holes for existing roofs, stairwells and upper floors.
		var uncovered = [board.rect]
		for layer in [level,level+1]:
			for part in index.query(board.rect,layer):
				if not (part.kind in [STAIRS,ROOF] if layer == level else part.kind == BOARD): continue
				_subtract(uncovered,part.rect)
		for rect in uncovered: pave_rect(change,ROOF,rect)
	if not change.added: change.error = '没有可铺顶的楼板'

func drawing_kind() -> int:
	if source: return source.kind
	match tool:
		KEY_L: return FENCE if kind == FENCE else WALL
		KEY_U: return ROOF if kind == ROOF else BOARD
		KEY_J: return ROOF
	return kind

# Rotate whole footprints about the selection, keeping its top-left at the cursor.
func transform_piece(item: Piece,bounds: Rect2i,rotation: int):
	var pos = item.rect.position-bounds.position
	var size = bounds.size
	var extent = item.rect.size
	for i in rotation:
		pos = Vector2i(size.y-pos.y-extent.y,pos.x)
		size = Vector2i(size.y,size.x)
		extent = Vector2i(extent.y,extent.x)
	item.rect = Rect2i(cursor+pos,extent)
	item.turn = (item.turn+rotation)%4
	item.level = level

func furnish(change: Change):
	var bounds = Rect2i(Vector2i.ZERO,ROOM_SIZE)
	selection = Rect2i(cursor,bounds.size)
	pave_rect(change,BOARD,bounds)
	line(change,WALL,Vector2i.ZERO,12,0)
	for x in [0,11]: line(change,WALL,Vector2i(x,1),10,1)
	for x in [0,10]: line(change,WALL,Vector2i(x,11),2,0)
	var layout = [[DOOR,2,11],[WINDOW,2,0]]
	if tool == HOUSE:
		pave_rect(change,ROOF,bounds)
	else:
		match room:
			0: layout.append_array([[BED,1,2],[CABINET,6,1],[LAMP,8,5]])
			1: layout.append_array([[BOOKCASE,1,1],[DESK,5,4],[CHAIR,6,7],[PLANT,9,1]])
			2: layout.append_array([[SINK,1,1],[STOVE,5,1],[TABLE,3,6],[CHAIR,7,6]])
	for entry in layout:
		var item = piece(entry[0],Vector2i(entry[1],entry[2]))
		if tool != HOUSE:
			item.finish = finishes.get(item.kind,0)
			item.opened = item.kind == DOOR and item.finish == GATE
		change.added.append(item)
	for item in change.added:
		if tool == HOUSE: item.finish = 0
		if item.kind in [BOARD,ROOF]: item.turn = 0
		transform_piece(item,bounds,turn)

func collect_group(change: Change,p: Vector2):
	var selected = {}
	var windows = []
	for item in index.query(selection,level):
		if item.fixed or item.kind in [BOARD,ROOF] or not selection.has_point(item.rect.get_center()): continue
		selected[item] = true
		if item.kind == WINDOW: windows.append(item)
		else: change.removed.append(item)
	# Stage supporting walls before openings, independent of cursor direction.
	change.removed.append_array(windows)
	if not selected: change.error = '框内没有构件中心 · 不含楼板和屋顶'
	if tool == KEY_HOME:
		for item in selected:
			change.error = removal_error(item,p,selected)
			if change.error:
				change.conflict = item
				break

func paint(change: Change):
	var type = drawing_kind()
	if type not in FINISHES:
		change.error = '请选择带材质的构件'
		return
	for old in index.query(selection,level):
		if old.fixed or old.kind != type or old.finish == finishes[type]: continue
		if source and old.finish != source.finish: continue
		var item = old.copy_at(old.rect.position,old.turn)
		item.finish = finishes[type]
		if type == DOOR and item.finish == GATE: item.opened = true
		change.error = finish_error(item)
		if change.error: return
		change.removed.append(old)
		change.added.append(item)
	if not change.added: change.error = '没有可替换的材质'

func picking() -> bool:
	return tool == KEY_C or (tool in [KEY_M,KEY_9] and not moving) or (tool == KEY_EQUAL and not source)

func plan(p: Vector2) -> Change:
	var change = Change.new()
	change.equipment = Bag.build_tool(tool)
	selection = Rect2i(cursor,Vector2i.ONE)
	if picking():
		var target = removal_target()
		if target:
			selection = target.rect
			if tool == KEY_M: change.error = removal_error(target,p)
			if tool == KEY_9 and target.fixed: change.error = PROTECTED
			if tool == KEY_EQUAL and target.kind not in FINISHES: change.error = '该构件没有可替换的材质'
		else: change.error = '光标处没有构件'
		return change
	if moving:
		var item = moving.copy_at(cursor,turn)
		item.level = level
		selection = item.rect
		if tool == KEY_M:
			change.removed.append(moving)
			if item.rect == moving.rect and turn == moving.turn and level == moving.level: change.error = '请选择新位置或旋转'
		change.added.append(item)
	elif group:
		if tool == KEY_HOME:
			change.removed.assign(group)
			if cursor == group_bounds.position and not turn and level == group[0].level: change.error = '请选择新位置或旋转'
		for old in group:
			var item = old.copy_at(old.rect.position,old.turn)
			transform_piece(item,group_bounds,turn)
			selection = selection.merge(item.rect)
			change.added.append(item)
	elif tool in [KEY_T,HOUSE]: furnish(change)
	elif tool == KEY_J: connected_roof(change)
	elif anchor.x < 0: return change
	else:
		selection = selection.merge(Rect2i(anchor,Vector2i.ONE))
		var start = selection.position
		var size = selection.size
		match tool:
			KEY_L:
				var axis = 0 if size.x >= size.y else 1
				selection.position[1-axis] = anchor[1-axis]
				selection.size[1-axis] = 1
				var length = size[axis]
				start = selection.position
				if drawing_kind() == WALL:
					if _corner(start,axis):
						start[axis] += 1
						length -= 1
					if _corner(selection.end-Vector2i.ONE,axis): length -= 1
				if length > 0: line(change,drawing_kind(),start,length,axis)
				else: change.error = '已占用：墙体'
			KEY_U: pave_rect(change,drawing_kind(),selection)
			KEY_O:
				if size.x < 3 or size.y < 3: change.error = '房间至少需要 3×3 格'
				else:
					_room_floor(change)
					for y in [start.y,selection.end.y-1]: line(change,WALL,Vector2i(start.x,y),size.x,0)
					for x in [start.x,selection.end.x-1]: line(change,WALL,Vector2i(x,start.y+1),size.y-2,1)
			KEY_K:
				for item in index.query(selection,level):
					if not item.fixed: change.removed.append(item)
				if not change.removed: change.error = '选区没有构件'
			KEY_P,KEY_EQUAL: paint(change)
			KEY_INSERT,KEY_HOME:
				collect_group(change,p)
				return change
	if not change.error: validate(change,p,tool in [KEY_P,KEY_EQUAL])
	return change

func use_tool(p: Vector2,change: Change = null) -> String:
	if not change: change = plan(p)
	if change.error: return change.error
	if picking():
		var item = removal_target()
		sample(item)
		if tool == KEY_C: reset_tool()
		elif tool == KEY_EQUAL:
			source = item
			finishes[item.kind] = (item.finish+1)%FINISHES[item.kind].size()
		else: moving = item
	elif anchor.x < 0 and tool not in [KEY_M,KEY_9,KEY_J,KEY_T,HOUSE]: anchor = cursor
	elif tool in [KEY_INSERT,KEY_HOME] and not group:
		group.assign(change.removed)
		group_bounds = group[0].rect
		for item in group: group_bounds = group_bounds.merge(item.rect)
		turn = 0
		cursor = group_bounds.position
	else:
		var error = commit(change)
		if error: return error
		if tool == HOUSE:
			cursor += (ROOM_SIZE-SIZES[TABLE])/2
			reset_tool()
			turn = 0
			bag.equip(bag.find_slot(Bag.TABLE))
		elif tool not in [KEY_9,KEY_INSERT]: reset_tool(tool)
	return ''

func focus_furniture(p: Vector2):
	turn = 0
	var item = preview()
	if not geometry_error(item,p): return
	var nearest = INF
	for board in parts:
		if board.kind != BOARD or board.level != level: continue
		item.rect.position = board.rect.get_center()-item.rect.size/2
		var distance = item.bounds().get_center().distance_squared_to(p)
		if distance < nearest and not geometry_error(item,p):
			nearest = distance
			cursor = item.rect.position

# Pick a footprint on the player's floor, not a stale construction cursor.
func focus_removal(p: Vector2):
	var nearest = nearby(p)
	if not nearest or nearest.fixed:
		nearest = null
		var best = INF
		for item in parts:
			if item.fixed: continue
			var bounds = item.bounds()
			var distance = p.distance_squared_to(p.clamp(bounds.position,bounds.end))
			if item.level != storey: distance += lot_bounds.size.length_squared()
			if distance < best:
				nearest = item
				best = distance
	if nearest:
		level = nearest.level
		cursor = nearest.rect.get_center()

func cycle_dimension(horizontal: bool):
	if kind == STAIRS and horizontal:
		sizes[kind].x = 4 if sizes[kind].x == 8 else 8
	elif kind == WINDOW:
		if horizontal: sizes[kind].x = wrapi(sizes[kind].x+1,2,9)
		else:
			panes = wrapi(panes+1,MIN_WINDOW,MAX_WINDOW+1)
			sill = mini(sill,HEIGHT-1-panes)
	elif kind in [BOARD,WALL,ROOF]:
		if horizontal: sizes[kind].x = sizes[kind].x%4+1
		elif kind != WALL: sizes[kind].y = sizes[kind].y%4+1

func key(code: int,p: Vector2,quarter: int) -> String:
	if dragging: pointer_cancel()
	if not editing:
		if code not in [KEY_B,KEY_X]: return interact(p) if code == KEY_F else ''
		reset_tool()
		demolishing = code == KEY_X
		bag.building = true
		level = storey
		_aimed = true
		if demolishing:
			focus_removal(p)
			refresh(p)
			return ''
		if ramp and ramp.progress(p) > .5:
			level = ramp.level+1
			bag.equip(bag.slots.find(Bag.BOARD))
			# A narrow gap at the site edge needs a shorter platform, not a
			# clamped board overlapping the stairwell.
			var axis = 1-ramp.turn%2
			var space = lot.size[axis]-ramp.rect.end[axis] if UPHILL[ramp.turn][axis] > 0 else ramp.rect.position[axis]
			var local_axis = axis if turn%2 == 0 else 1-axis
			sizes[BOARD][local_axis] = mini(sizes[BOARD][local_axis],maxi(space,1))
			var size = preview().rect.size
			cursor = ramp.landing(size,p).clamp(Vector2i.ZERO,lot.size-size)
		elif kind == BOARD:
			# A previous furniture selection may have left the cursor at the lot edge.
			cursor = cursor.min((lot.size-preview().rect.size).max(Vector2i.ZERO))
		repeat = false
	elif code in [KEY_B,KEY_ESCAPE]:
		if code == KEY_ESCAPE:
			while history: apply_change(history.pop_back(),true)
		history.clear()
		redo.clear()
		bag.building = false
		reset_tool()
		return '改建已确认' if code == KEY_B else '已放弃本次改建'
	if code in TOOLS:
		if code == KEY_0: visibility = (visibility+1)%VIEWS.size()
		elif code == HOUSE:
			reset_tool(HOUSE)
			turn = 0
			if not parts:
				# Face the entrance toward the player and keep the approach clear.
				var cell = cell_at(p)
				cursor.x = clampi(cell.x-ROOM_SIZE.x/2,1,lot.size.x-ROOM_SIZE.x-1)
				if cell.y < lot.size.y/2:
					cursor.y = cell.y+3
					turn = 2
				else: cursor.y = cell.y-ROOM_SIZE.y-3
			else: cursor = cursor.min(lot.size-ROOM_SIZE)
		elif code == KEY_T:
			room = (room+1)%ROOMS.size() if tool == KEY_T else 0
			reset_tool(KEY_T)
		elif code == KEY_N:
			snap = not snap
			point(cursor)
		else:
			reset_tool(0 if code == KEY_BACKSPACE or tool == code else code)
			if tool == KEY_L and kind != FENCE: bag.equip(bag.slots.find(Bag.WALL))
			if tool == KEY_U and kind != ROOF: bag.equip(bag.slots.find(Bag.BOARD))
			if tool == KEY_J: bag.equip(bag.slots.find(Bag.ROOF))
		refresh(p)
		return ''
	if code == KEY_DELETE:
		var active = not demolishing
		reset_tool()
		demolishing = active
	elif demolishing and code not in [KEY_LEFT,KEY_RIGHT,KEY_UP,KEY_DOWN,KEY_PAGEUP,KEY_PAGEDOWN,KEY_Z,KEY_Y,KEY_F]:
		return ''
	var result = ''
	if tool and code in [KEY_X,KEY_G,KEY_Z,KEY_Y]: reset_tool()
	if tool and code in [KEY_PAGEUP,KEY_PAGEDOWN] and not moving and not group and tool not in [KEY_T,HOUSE]: reset_tool()
	match code:
		KEY_LEFT,KEY_RIGHT,KEY_UP,KEY_DOWN:
			var move = {KEY_LEFT:Vector2.LEFT,KEY_RIGHT:Vector2.RIGHT,KEY_UP:Vector2.UP,KEY_DOWN:Vector2.DOWN}[code]
			var delta = Vector2i(move.rotated(-quarter*PI/2).round())
			if repeat:
				var item = preview()
				item.rect.position += delta*item.rect.size
				result = place(item,p)
				if not result: cursor = item.rect.position
			else:
				var old = cursor
				if _placing_stair():
					point(cursor+delta*SIZES[BOARD])
				else:
					point(cursor+delta)
					if cursor == old:
						cursor = (old+delta).clamp(Vector2i.ZERO,lot.size-Vector2i.ONE)
						_aimed = true
		KEY_G:
			repeat = not repeat
			if repeat: result = '放置起点后，用方向键向相邻位置连续铺设'
		KEY_R: turn = (turn+1)%4
		KEY_H:
			var type = drawing_kind()
			if type in FINISHES: finishes[type] = (finishes[type]+1)%FINISHES[type].size()
		KEY_PAGEUP: level = mini(LEVELS-1,level+1)
		KEY_PAGEDOWN: level = maxi(0,level-1)
		KEY_BRACKETLEFT,KEY_BRACKETRIGHT:
			if kind == WINDOW:
				sill = clampi(sill+(-1 if code == KEY_BRACKETLEFT else 1),1,HEIGHT-1-panes)
		KEY_MINUS,WIDER:
			var delta = -1 if code == KEY_MINUS else 1
			if kind == STAIRS:
				var step = SIZES[BOARD].x
				sizes[kind].x = clampi(sizes[kind].x+delta*step,step,lot.size[turn%2]/step*step)
			elif kind == WINDOW: sizes[kind].x = clampi(sizes[kind].x+delta,2,8)
			elif kind in [BOARD,WALL,ROOF]: sizes[kind].x = clampi(sizes[kind].x+delta,1,4)
		SHORTER,LONGER:
			var delta = -1 if code == SHORTER else 1
			if kind == WINDOW:
				panes = clampi(panes+delta,MIN_WINDOW,MAX_WINDOW)
				sill = mini(sill,HEIGHT-1-panes)
			elif kind in [BOARD,ROOF]: sizes[kind].y = clampi(sizes[kind].y+delta,1,4)
		KEY_COMMA,KEY_PERIOD:
			if kind == STAIRS and code == KEY_COMMA:
				var step = SIZES[BOARD].x
				var wider = sizes[kind].x+step
				sizes[kind].x = wider if wider <= lot.size[turn%2] else step
			else: cycle_dimension(code == KEY_COMMA)
		KEY_X: result = remove_piece(p)
		KEY_Z:
			if history:
				var change = history.pop_back()
				apply_change(change,true)
				redo.append(change)
			else: result = '没有可撤销的改动'
		KEY_Y:
			if redo:
				var change = redo.pop_back()
				apply_change(change)
				history.append(change)
			else: result = '没有可重做的改动'
		KEY_F:
			if tool: result = use_tool(p)
			elif demolishing: result = remove_piece(p)
			else: result = place(preview(),p)
	refresh(p)
	return result

func estimate(change: Change) -> String:
	var cost = change.cost
	var panels = change.panels
	var equipment = change.equipment
	var have = bag.available_stock()
	var result = ''
	for id in change.materials:
		var n = change.materials[id]
		if n: result += '%s%s×%d ' % ['返' if n < 0 else '',id,absi(n)]
	for i in 3:
		if not cost[i]: continue
		result += '%s%s%d/%d ' % [['木','石','玻'][i],'返' if cost[i] < 0 else '',absi(cost[i]),have[i]]
	for i in 2:
		if panels[i]: result += '%s%s%d/%d ' % [Bag.NAMES[Bag.PANELS[i]],'返' if panels[i] < 0 else '',absi(panels[i]),bag.available_panel(i)]
	return result+Bag.NAMES[equipment]+'1/'+str(bag.items[equipment])

func refresh(p: Vector2):
	if _placing_stair(): point(cursor)
	var prefix = '%d/%d层 %s · %s %s' % [level+1,LEVELS,VIEWS[visibility],WALL_VIEWS[wall_view],'吸附 ' if snap else '']
	if tool:
		draft = plan(p)
		reason = draft.error
		var label = TOOLS[tool]
		if tool == KEY_T: label = ROOMS[room]+'模板'
		elif source: label = NAMES[source.kind]+FINISHES[source.kind][source.finish]+'→'+FINISHES[source.kind][finishes[source.kind]]
		elif moving: label += '·'+NAMES[moving.kind]
		if tool in [KEY_L,KEY_U,KEY_J,KEY_P]:
			var type = drawing_kind()
			label = {KEY_L:'直线',KEY_U:'矩形',KEY_J:'铺顶',KEY_P:'涂装'}[tool]+NAMES[type]
			if type in FINISHES: label += '·'+FINISHES[type][finishes[type]]
		var count = maxi(draft.added.size(),draft.removed.size())
		status = prefix+label+' %d×%d  %d件\n' % [selection.size.x,selection.size.y,count]
		if count and (draft.added or tool == KEY_K): status += estimate(draft)+'  '
		status += reason if reason else action_title()
		return
	if demolishing:
		removal = removal_target()
		var change = demolition(removal,p)
		reason = change.error
		status = prefix+'拆除模式  ·  '+(NAMES[removal.kind] if removal else '空格')+'\n'
		if removal: status += estimate(change)+'  '
		status += reason
		return
	var next = preview()
	var single = placement(next,p)
	if dragging: draft = single
	reason = single.error
	if single.removed: prefix += '开门洞 '
	var shape = '%d×%d' % [next.rect.size.x,next.rect.size.y]
	if kind == WINDOW: shape = '宽%d 高%d 离地%d格' % [next.size_local().x,panes,sill]
	elif kind == WALL: shape = '宽%d 高%d格' % [next.size_local().x,HEIGHT]
	elif kind == STAIRS: shape = '宽%d 长%d格 · 4格对齐' % [sizes[kind].x,HEIGHT]
	if kind in FINISHES: shape += ' · '+FINISHES[kind][next.finish]
	status = prefix+'%s %s  %d,%d\n%s  %s' % [NAMES[kind],shape,cursor.x,cursor.y,estimate(single),reason if reason else '可放置']

func snapshot() -> Dictionary:
	return _snapshot(0)

func layout_snapshot() -> Dictionary:
	var data = _snapshot(_layout_count)
	var switches = {}
	for item in _layout_switches:
		if item.opened != _layout_switches[item]: switches[_switch_key(item)] = item.opened
	data.switches = switches
	if ramp and ramp.fixed: data.layout_ramp = _switch_key(ramp)
	return data

func _switch_key(item: Piece) -> Vector3i:
	return Vector3i(item.rect.position.x,item.rect.position.y,item.level)

func _snapshot(first: int) -> Dictionary:
	var pieces = []
	var flight = -1
	for i in range(first,parts.size()):
		var item = parts[i]
		if item == ramp: flight = pieces.size()
		pieces.append({'kind':item.kind,'rect':item.rect,'turn':item.turn,'level':item.level,'opened':item.opened,
			'finish':item.finish,'sill':item.sill,'panes':item.panes,'inscription':item.inscription})
		if item.prefabs: pieces.back().prefabs = item.prefabs
	return {'stair_grid':true,'pieces':pieces,'finishes':finishes.duplicate(),'sizes':sizes.duplicate(),'panes':panes,'sill':sill,
		'cursor':cursor,'turn':turn,'level':level,'snap':snap,'storey':storey,'position':last_position,'ramp':flight}

# Old stairs could end a few cells short of a tiled landing. Only shift uphill
# into an empty gap, never detach a working exit or move the player off the run.
func _align_old_stair(stair: Piece,p: Vector2):
	var axis = 1-stair.turn%2
	var direction = Vector2i(UPHILL[stair.turn])
	var gap = posmod(-direction[axis]*stair.rect.position[axis],SIZES[BOARD][axis])
	if not gap: return
	var upper = stair.level+1
	var strip = stair.exit_strip(true)
	for i in gap:
		if index.query(strip,upper): return
		strip.position += direction
	for i in strip.size[1-axis]:
		var cell = strip.position
		cell[1-axis] += i
		if not index.find_kind(cell,upper,BOARD): return
	var aligned = stair.copy_at(stair.rect.position+direction*gap,stair.turn)
	if stair == ramp and not aligned.bounds().has_point(p): return
	index.update(stair,false,false)
	var error = geometry_error(aligned,Vector2.INF if stair == ramp else p)
	if not error:
		stair.rect = aligned.rect
		dirty[chunk(stair)] = true
	index.update(stair,true,false)

func restore(data: Dictionary):
	_layout_count = 0
	_layout_switches.clear()
	restore_layout(data)

func restore_layout(data: Dictionary):
	reset_tool()
	history.clear()
	redo.clear()
	for i in range(_layout_count,parts.size()):
		var item = parts[i]
		index.update(item,false,item.kind == ROOF)
		touch_piece(item)
	parts.resize(_layout_count)
	var switches = data.get('switches',{})
	for item in _layout_switches:
		var opened = switches.get(_switch_key(item),_layout_switches[item])
		if opened != item.opened:
			item.opened = opened
			touch_piece(item)
	for record in data.get('pieces',[]):
		var item = piece(record.kind,record.rect.position,record.turn,record.level)
		item.rect = record.rect
		item.opened = record.opened
		item.finish = record.finish
		item.sill = record.sill
		item.panes = record.panes
		item.inscription = record.inscription
		item.prefabs = record.get('prefabs',0)
		parts.append(item)
		index.update(item,true,item.kind == ROOF)
		touch_piece(item)
	var saved_finishes = data.get('finishes',{})
	for type in FINISHES: finishes[type] = saved_finishes.get(type,0)
	sizes = data.get('sizes',SIZES).duplicate()
	panes = data.get('panes',4)
	sill = data.get('sill',2)
	cursor = data.get('cursor',Vector2i(8,16)).clamp(Vector2i.ZERO,lot.size-Vector2i.ONE)
	turn = data.get('turn',0)
	level = data.get('level',0)
	snap = data.get('snap',false)
	storey = data.get('storey',0)
	var flight = data.get('ramp',-1)
	ramp = parts[_layout_count+flight] if flight >= 0 else null
	if data.has('layout_ramp'):
		var key = data.layout_ramp
		ramp = index.find_kind(Vector2i(key.x,key.y),key.z,STAIRS)
	if data and not data.has('stair_grid'):
		for item in parts:
			if not item.fixed and item.kind == STAIRS: _align_old_stair(item,data.position)
	update_view(data.get('position',Vector2.ZERO))
	revision += 1

func draw(art):
	renderer.draw(self,art)

func redraw(world,old):
	return renderer.redraw(self,world,old)

func redraw_ghost(world,old,player):
	return renderer.redraw_ghost(self,world,old,player)
