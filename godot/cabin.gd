extends RefCounted

const ORIGIN = Vector2(-7,-5)
const SITE = Rect2i(0,0,24,40)
const LEVELS = 8
const CELL = .25
const SITE_BOUNDS = Rect2(ORIGIN,Vector2(SITE.size)*CELL)
const REACH = 1.15
const HEIGHT = 8
const RISE = HEIGHT*CELL
const MIN_WINDOW = 2
const MAX_WINDOW = HEIGHT-2
const DECK = .25
enum { BOARD, WALL, WINDOW, DOOR, TABLE, BED, ROOF, STAIRS, CHAIR, CABINET,
	BOOKCASE, SOFA, TV, DESK, STOVE, SINK, FRIDGE, PLANT, LAMP, SCREEN, BENCH, PLANTER, FENCE, LANTERN }
const Bag = preload('res://bag.gd')
static var NAMES = Bag.NAMES.slice(Bag.BOARD)
const GATE = 5
const FINISHES = {BOARD:['松木','榻榻米','青石'], WALL:['米白','深木','白灰'], ROOF:['青瓦','赤瓦','墨瓦'],
	DOOR:['木格','茶绿暖帘','绛红暖帘','靛青暖帘','琥珀暖帘','朱漆鸟居'], WINDOW:['透空','灯纸','烟蓝玻璃'], LANTERN:['石灯笼','朱提灯']}
const SIZES = [Vector2i(4,4),Vector2i(4,1),Vector2i(8,1),Vector2i(8,1),Vector2i(4,3),
	Vector2i(4,7),Vector2i(4,4),Vector2i(8,HEIGHT),Vector2i(2,2),Vector2i(4,2),
	Vector2i(4,2),Vector2i(6,3),Vector2i(4,3),Vector2i(5,3),Vector2i(4,3),Vector2i(4,3),Vector2i(3,3),
	Vector2i(2,2),Vector2i(2,2),Vector2i(5,1),Vector2i(5,2),Vector2i(4,2),Vector2i(4,1),Vector2i(2,2)]
const COST = [Vector3i(1,0,0),Vector3i(1,1,0),Vector3i(1,0,2),Vector3i(3,1,1),Vector3i(2,0,0),
	Vector3i(4,0,0),Vector3i(0,1,0),Vector3i(6,3,0),Vector3i(1,0,0),Vector3i(3,0,0),
	Vector3i(4,0,0),Vector3i(4,0,0),Vector3i(2,1,2),Vector3i(3,0,0),Vector3i(1,3,0),Vector3i(2,2,0),Vector3i(1,3,1),
	Vector3i(0,1,0),Vector3i(1,0,1),Vector3i(2,0,0),Vector3i(2,0,0),Vector3i(2,1,0),Vector3i(1,0,0),Vector3i(0,3,1)]
const UPHILL = [Vector2.UP,Vector2.RIGHT,Vector2.DOWN,Vector2.LEFT]
const FURNITURE_HEIGHT = { TABLE:.72, BED:.55, CHAIR:.91, CABINET:1.9,
	BOOKCASE:1.8, SOFA:.88, TV:1.1, DESK:.86, STOVE:.9, SINK:1.14, FRIDGE:1.7,
	PLANT:.91, LAMP:1.5, SCREEN:1.6, BENCH:.47, PLANTER:.65, FENCE:.82, LANTERN:1.1 }

class Piece:
	var kind: int
	var rect: Rect2i
	var turn: int
	var level: int
	var opened = false
	var inscription = ''
	var finish = 0
	var panes = 4
	var sill = 2
	func elevation() -> float:
		return DECK+level*RISE
	func landing(size: Vector2i,p: Vector2) -> Vector2i:
		var delta = Vector2i(UPHILL[turn])
		var origin = Vector2i(((p-ORIGIN)/CELL).floor())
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
		if size == Vector2i.ZERO: size = SIZES[k]
		rect = Rect2i(cell,Vector2i(size.y,size.x) if turn%2 else size)
	func bounds() -> Rect2:
		return Rect2(ORIGIN+Vector2(rect.position)*.25,Vector2(rect.size)*.25)
	func progress(p: Vector2) -> float:
		# A 45° stair runs one horizontal cell per vertical cell.
		return .5+(p-bounds().get_center()).dot(UPHILL[turn])/RISE
	func fits_under(furniture: Piece) -> bool:
		if not FURNITURE_HEIGHT.has(furniture.kind): return false
		var overlap = bounds().intersection(furniture.bounds())
		var start = minf(progress(overlap.position),progress(overlap.end))
		return start*RISE >= FURNITURE_HEIGHT[furniture.kind]+.25

# Only the changed piece is recorded. Its exact dimensions, floor and door state
# travel with it, and reversing an edit also reverses the materials transfer.
class Change:
	var piece: Piece
	var adding: bool
	func _init(item,add):
		piece = item
		adding = add

var bag = Bag.new()
var finishes = {BOARD:0,WALL:0,ROOF:0,DOOR:0,WINDOW:0,LANTERN:0}
var parts: Array[Piece] = []
var history: Array[Change] = []
var redo: Array[Change] = []
var editing: bool:
	get: return bag.building
var inside = false
var cursor = Vector2i(8,16)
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

func focus_bounds() -> Rect2:
	if not demolishing: return preview().bounds()
	if removal: return removal.bounds()
	return Rect2(ORIGIN+Vector2(cursor)*CELL,Vector2.ONE*CELL)

func preview() -> Piece:
	var item = Piece.new(kind,cursor,turn,level,sizes[kind])
	item.panes = panes
	item.finish = finishes.get(kind,0)
	item.opened = kind == DOOR and item.finish == GATE
	item.sill = sill
	return item

func touches(p: Vector2, item: Piece) -> bool:
	var b = item.bounds()
	return p.distance_squared_to(p.clamp(b.position,b.end)) < .19*.19

func floor_at(p: Vector2, layer: int) -> bool:
	for item in parts:
		if item.level == layer and item.kind == BOARD and item.bounds().has_point(p): return true
	return false

# The stair strip has exactly two exits. Landing support is tested at the
# destination, not inferred from the existence of a staircase or edit grid.
func destination(p: Vector2) -> int:
	if not ramp: return storey
	var t = ramp.progress(p)
	var across = ramp.turn%2
	var b = ramp.bounds()
	if p[across] < b.position[across] or p[across] >= b.end[across]: return -1
	return ramp.level+1 if t >= 1 else ramp.level

func blocked(p: Vector2) -> bool:
	var layer = destination(p)
	if layer < 0: return true
	if ramp and ramp.bounds().has_point(p): return false
	var supported = layer == 0
	for item in parts:
		if item.kind == STAIRS and (layer == item.level or layer == item.level+1) and item.bounds().has_point(p):
			var previous = item.progress(last_position)
			if layer == item.level: return previous > 0
			return previous < 1
		if item.level != layer: continue
		if item.kind == BOARD:
			if item.bounds().has_point(p): supported = true
		elif item.kind == DOOR and item.finish == GATE and item.opened:
			var delta = (p-item.bounds().get_center()).abs()
			if delta[item.turn%2] >= .66 and touches(p,item): return true
		elif item.kind not in [WINDOW,ROOF,STAIRS] and not item.opened and touches(p,item):
			return true
	return not supported

func step_to(p: Vector2):
	last_position = p
	if ramp and not ramp.bounds().has_point(p):
		storey = destination(p)
		ramp = null
	if not ramp:
		for item in parts:
			if item.kind == STAIRS and (storey == item.level or storey == item.level+1) and item.bounds().has_point(p):
				ramp = item
				storey = item.level
				break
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
	return p.distance_squared_to(p.clamp(SITE_BOUNDS.position,SITE_BOUNDS.end)) < REACH*REACH

func nearby(p: Vector2):
	if ramp: return null
	var best = null
	var distance = REACH
	for item in parts:
		if item.level != storey: continue
		if item.kind != DOOR and (not inside or not FURNITURE_HEIGHT.has(item.kind)): continue
		var b = item.bounds()
		var target = p.clamp(b.position,b.end)
		var d = p.distance_to(target)
		if d >= distance: continue
		var clear = true
		for wall in parts:
			if wall.level != storey or wall == item or wall.kind not in [WALL,DOOR] or wall.opened: continue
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
	return '查看' + NAMES[item.kind]

# Each wall cell must rest on a board on this floor, including across board seams.
func wall_error(cell: Vector2i, layer: int, p: Vector2) -> String:
	if not SITE.has_point(cell): return '越过宅地边界'
	var supported = false
	for part in parts:
		if part.level != layer or not part.rect.has_point(cell): continue
		if part.kind == BOARD: supported = true
		elif part.kind != ROOF: return '已占用：'+NAMES[part.kind]
	if not supported: return '需要地板'
	if layer == storey:
		var corner = ORIGIN+Vector2(cell)*.25
		if p.distance_squared_to(p.clamp(corner,corner+Vector2(.25,.25))) < .19*.19: return '律站在这里'
	return ''

func check(item: Piece,p: Vector2) -> String:
	if item.level < 0 or item.level >= LEVELS: return '楼层超出范围'
	if item.kind == WINDOW and (item.sill < 1 or item.panes < MIN_WINDOW or item.sill+item.panes >= HEIGHT): return '窗框超出墙面'
	if not SITE.encloses(item.rect): return '越过宅地边界'
	if item.kind == STAIRS and item.level == LEVELS-1: return '已到顶层'
	if item.kind == WALL:
		for i in item.rect.get_area():
			var cell = item.rect.position+Vector2i(i%item.rect.size.x,i/item.rect.size.x)
			var error = wall_error(cell,item.level,p)
			if error: return error
		return material_error(WALL)
	var support = 0
	for other in parts:
		if not other.rect.intersects(item.rect): continue
		if item.kind == BOARD and other.level == item.level-1:
			if other.kind == ROOF: return '下层已有屋顶'
			if other.kind == STAIRS: return '请留出梯井'
			if other.kind == BOARD: support += item.rect.intersection(other.rect).get_area()
		if other.level == item.level+1 and other.kind == BOARD:
			if item.kind == ROOF: return '上层已有楼板'
			if item.kind == STAIRS: return '先腾出上层梯井'
		if other.level != item.level: continue
		if item.kind == WINDOW:
			if other.kind == WINDOW: return '已有格窗'
			if other.kind == WALL and other.turn%2 == item.turn%2:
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
		if item.kind != BOARD: return '需要地板'
		if item.level: return '下方缺少楼板'
	if item.level == storey and item.kind not in [BOARD,ROOF,WINDOW] and touches(p,item): return '律站在这里'
	return material_error(item.kind)

func material_error(type: int) -> String:
	if bag.unlimited: return ''
	var left = bag.stock-COST[type]
	if left.x < 0: return '木材不足'
	if left.y < 0: return '石材不足'
	if left.z < 0: return '玻璃不足'
	return ''

func apply_change(change: Change,reverse=false):
	var item = change.piece
	if change.adding != reverse:
		parts.append(item)
		if not bag.unlimited: bag.stock -= COST[item.kind]
	else:
		parts.erase(item)
		if not bag.unlimited: bag.stock += COST[item.kind]

func record(item: Piece,adding: bool):
	var change = Change.new(item,adding)
	apply_change(change)
	history.append(change)
	redo.clear()

func removal_target() -> Piece:
	var target: Piece
	var priority = -1
	for item in parts:
		if item.level != level or not item.rect.has_point(cursor): continue
		var rank = 2
		if item.kind == BOARD: rank = 0
		elif item.kind == STAIRS: rank = 1
		elif item.kind == ROOF: rank = 3 if demolishing or kind == ROOF else 1
		elif item.kind == WINDOW: rank = 4
		if rank > priority:
			priority = rank
			target = item
	return target

func removal_error(target: Piece,p: Vector2) -> String:
	if not target: return '光标处没有构件'
	if target == ramp or (target.kind == BOARD and target.level == storey and touches(p,target)): return '律站在这里'
	for item in parts:
		if item == target or not target.rect.intersects(item.rect): continue
		if target.kind == BOARD:
			if item.level == level: return '先拆除地板上的构件'
			if item.level == level+1 and item.kind == BOARD: return '先拆除上层楼板'
		if target.kind == WALL and item.kind == WINDOW and item.level == level: return '先拆除格窗'
	return ''

func remove_piece(p: Vector2) -> String:
	var target = removal_target()
	var error = removal_error(target,p)
	if error: return error
	record(target,false)
	return '已拆除'+NAMES[target.kind]

func interact(p: Vector2) -> String:
	var item = nearby(p)
	if not item: return ''
	match item.kind:
		DOOR:
			if item.opened and touches(p,item): return '让开门口再关门'
			item.opened = not item.opened
			return '门已打开，可以走过去' if item.opened else '门已关好'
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
		LAMP: return '纸灯罩上印着细细的麻叶纹。'
		SCREEN: return '竹条之间透过一线光。'
		BENCH: return '长凳边缘被磨得光滑发亮。'
		PLANTER: return '花箱里开着一丛粉白色的报春花。'
		FENCE: return '栅栏上挂着几缕白色的羊毛。'
		LANTERN: return '石灯笼的底座上刻着「昭和四十二年」。'
	return ''

func place(item: Piece,p: Vector2) -> String:
	var error = check(item,p)
	if not error: record(item,true)
	return error

# Pick a footprint on the player's floor, not a stale construction cursor.
func focus_removal(p: Vector2):
	var nearest = nearby(p)
	if not nearest:
		var best = INF
		for item in parts:
			var bounds = item.bounds()
			var distance = p.distance_squared_to(p.clamp(bounds.position,bounds.end))
			if item.level != storey: distance += SITE_BOUNDS.size.length_squared()
			if distance < best:
				nearest = item
				best = distance
	if nearest:
		level = nearest.level
		cursor = nearest.rect.get_center()

func key(code: int,p: Vector2,quarter: int) -> String:
	if not editing:
		if code not in [KEY_B,KEY_X]: return interact(p) if code == KEY_F else ''
		demolishing = code == KEY_X
		bag.building = true
		level = storey
		if demolishing:
			focus_removal(p)
			refresh(p)
			return ''
		if ramp and ramp.progress(p) > .5:
			level = ramp.level+1
			bag.equip(bag.slots.find(Bag.BOARD))
			var size = preview().rect.size
			cursor = ramp.landing(size,p).clamp(Vector2i.ZERO,SITE.size-size)
		repeat = false
	elif code in [KEY_B,KEY_ESCAPE]:
		if code == KEY_ESCAPE:
			while history: apply_change(history.pop_back(),true)
		history.clear()
		redo.clear()
		bag.building = false
		demolishing = false
		removal = null
		repeat = false
		return '改建已确认' if code == KEY_B else '已放弃本次改建'
	if code == KEY_DELETE:
		demolishing = not demolishing
		repeat = false
		removal = null
	elif demolishing and code not in [KEY_LEFT,KEY_RIGHT,KEY_UP,KEY_DOWN,KEY_PAGEUP,KEY_PAGEDOWN,KEY_Z,KEY_Y,KEY_F]:
		return ''
	var result = ''
	match code:
		KEY_LEFT,KEY_RIGHT,KEY_UP,KEY_DOWN:
			var move = {KEY_LEFT:Vector2.LEFT,KEY_RIGHT:Vector2.RIGHT,KEY_UP:Vector2.UP,KEY_DOWN:Vector2.DOWN}[code]
			var delta = Vector2i(move.rotated(-quarter*PI/2).round())
			if repeat:
				var item = preview()
				item.rect.position += delta*item.rect.size
				result = place(item,p)
				if not result: cursor = item.rect.position
			else: cursor = (cursor+delta).clamp(Vector2i.ZERO,SITE.size-Vector2i.ONE)
		KEY_G:
			repeat = not repeat
			if repeat: result = '放置起点后，用方向键向相邻位置连续铺设'
		KEY_R: turn = (turn+1)%4
		KEY_H:
			if kind in FINISHES: finishes[kind] = (finishes[kind]+1)%FINISHES[kind].size()
		KEY_PAGEUP: level = mini(LEVELS-1,level+1)
		KEY_PAGEDOWN: level = maxi(0,level-1)
		KEY_BRACKETLEFT,KEY_BRACKETRIGHT:
			if kind == WINDOW:
				sill = clampi(sill+(-1 if code == KEY_BRACKETLEFT else 1),1,HEIGHT-1-panes)
		KEY_MINUS:
			if kind == STAIRS: sizes[kind].x = maxi(SIZES[BOARD].x,sizes[kind].x-SIZES[BOARD].x)
		KEY_COMMA,KEY_PERIOD:
			if kind == WINDOW:
				if code == KEY_COMMA: sizes[kind].x = wrapi(sizes[kind].x+1,2,9)
				else:
					panes = wrapi(panes+1,MIN_WINDOW,MAX_WINDOW+1)
					sill = mini(sill,HEIGHT-1-panes)
			elif kind == STAIRS and code == KEY_COMMA:
				var step = SIZES[BOARD].x
				var wider = sizes[kind].x+step
				sizes[kind].x = wider if wider <= SITE.size[turn%2] else step
			elif kind in [BOARD,WALL,ROOF]:
				if code == KEY_COMMA: sizes[kind].x = sizes[kind].x%4+1
				elif kind != WALL: sizes[kind].y = sizes[kind].y%4+1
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
		KEY_F: result = remove_piece(p) if demolishing else place(preview(),p)
	refresh(p)
	return result

func refresh(p: Vector2):
	if demolishing:
		removal = removal_target()
		reason = removal_error(removal,p)
		status = '%d/%d层  拆除模式  ·  %s\n%s' % [level+1,LEVELS,NAMES[removal.kind] if removal else '空格',reason if reason else '确认后拆除整个构件']
		return
	var next = preview()
	reason = check(next,p)
	var cost: Vector3i = COST[kind]
	var shape = '%d×%d' % [next.rect.size.x,next.rect.size.y]
	if kind == WINDOW: shape = '宽%d 高%d 离地%d格' % [sizes[kind].x,panes,sill]
	elif kind == WALL: shape = '宽%d 高%d格' % [sizes[kind].x,HEIGHT]
	elif kind == STAIRS: shape = '宽%d 长%d 高%d格 45°' % [sizes[kind].x,HEIGHT,HEIGHT]
	if kind in FINISHES: shape += ' · '+FINISHES[kind][next.finish]
	var materials = '建材 ∞' if bag.unlimited else '木%d 石%d 玻璃%d' % [cost.x,cost.y,cost.z]
	status = '%d/%d层  %s %s\n%s  ·  %d,%d  %s' % [level+1,LEVELS,NAMES[kind],shape,materials,cursor.x,cursor.y,reason if reason else '可放置']

func draw(art):
	preload('res://cabin_art.gd').new().draw(self,art)
