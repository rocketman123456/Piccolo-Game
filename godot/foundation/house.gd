extends 'res://cabin.gd'

const Schema = preload('res://core/save/schema.gd')

# Every removable piece is exactly one finished item, including doors.
const PARTS = {'bench':DESK,'stove':STOVE,'board':BOARD,'wall':WALL,'door':DOOR,
	'window':WINDOW,'stairs':STAIRS,'roof':ROOF,'table':TABLE,'chair':CHAIR}
const BOUNDS = preload('res://foundation/mountain.gd').BOUNDS
const OLD_OFFSET = Vector2i((ORIGIN-BOUNDS.position)/CELL)
const PLATFORM = OLD_OFFSET+Vector2i(12,16)
var pack
var quick := false
var forest := {}
const CLOSE_DELAY = 3.0
var open_doors := {}
var _due: Array[Piece] = []

func _init(inventory):
	pack = inventory
	configure_lot(BOUNDS.position,Vector2i(BOUNDS.size/CELL))
	renderer.show_boundary = false
	ground_furniture = true
	sizes[DESK] = Vector2i(4,4)
	sizes[STOVE] = Vector2i(4,4)
	bag = {'building':false,'blueprint':Bag.BOARD,'unlocked':[]}
	for y in 2:
		for x in 3: add_layout(piece(BOARD,PLATFORM+Vector2i(x,y)*4))
	protect_layout()

# Levels can be built out of order. Paint low to high so the highest cover wins.
func shelter_image() -> Image:
	var image := Image.create(lot.size.x,lot.size.y,false,Image.FORMAT_R8)
	image.fill(Color.BLACK)
	for layer in range(1,LEVELS+1):
		var height := Color((DECK+layer*RISE)*8.0/255.0,0,0)
		for item in parts:
			if (item.kind == BOARD and item.level == layer) or (item.kind == ROOF and item.level+1 == layer):
				image.fill_rect(item.rect,height)
	return image

func set_door(item: Piece,opened: bool):
	item.opened = opened
	if opened: open_doors[item] = CLOSE_DELAY
	else: open_doors.erase(item)
	touch_piece(item)

func close_due(dt: float,p: Vector2) -> bool:
	for item in open_doors:
		open_doors[item] -= dt
		if open_doors[item] <= 0 and (item.level != storey or not touches(p,item)):
			_due.append(item)
	if _due.is_empty(): return false
	for item in _due: set_door(item,false)
	_due.clear()
	return true

func apply_change(change: Change,reverse=false):
	super.apply_change(change,reverse)
	for item in (change.added if reverse else change.removed): open_doors.erase(item)
	for item in (change.removed if reverse else change.added):
		if item.kind == DOOR and item.opened: open_doors[item] = CLOSE_DELAY

func interactive(item: Piece) -> bool:
	return item.kind in [DOOR,DESK,STOVE]

func chosen() -> String:
	return PARTS.find_key(kind)

func select(id: String):
	demolishing = id == 'remove'
	if not demolishing: bag.blueprint = Bag.BOARD+PARTS[id]
	removal = null

func start(id: String,p: Vector2):
	bag.building = true
	level = storey
	turn = 0
	select(id)
	var cell = cell_at(p)
	if not demolishing and kind == BOARD and ramp:
		_align_landing(p)
		return
	if demolishing:
		cursor = cell
		return
	var size: Vector2i = sizes[kind]
	cursor = (cell-size/2).clamp(Vector2i.ZERO,lot.size-size)
	if kind in FURNITURE_HEIGHT:
		for side in [Vector2i.UP,Vector2i.DOWN,Vector2i.LEFT,Vector2i.RIGHT]:
			cursor = (cell-size/2+side*(size/2+Vector2i.ONE*2)).clamp(Vector2i.ZERO,lot.size-size)
			if not geometry_error(preview(),p): break

func dimensions() -> String:
	if demolishing: return ''
	var size: Vector2i = sizes[kind]
	if kind == WALL: return '宽 %d 格' % size.x
	if kind == WINDOW: return '宽 %d 高 %d 格' % [size.x,panes]
	return '%d×%d 格' % [size.x,size.y]

func _align_landing(p: Vector2) -> bool:
	var span: Vector2i = sizes[BOARD]
	if turn%2: span = Vector2i(span.y,span.x)
	var next = ramp.landing(span,p)
	if level == ramp.level+1 and cursor == next: return false
	level = ramp.level+1
	cursor = next
	return true

func aim_ahead(p: Vector2,heading: Vector2) -> bool:
	if not demolishing and kind == BOARD and ramp: return _align_landing(p)
	if demolishing:
		var old = cursor
		var old_level = level
		level = storey
		var direction = heading.normalized()
		var floor_cell = cell_at(p+direction*.75)
		var found_floor := false
		for step in range(1,6):
			cursor = cell_at(p+direction*CELL*step)
			var hit = removal_target()
			if hit and hit.kind != BOARD: return old != cursor or old_level != level
			if hit and not found_floor and not hit.fixed and not touches(p,hit):
				floor_cell = cursor
				found_floor = true
		cursor = floor_cell
		return old != cursor or old_level != level
	var span: Vector2i = sizes[kind]
	if turn%2: span = Vector2i(span.y,span.x)
	var axis := 0 if absf(heading.x) > absf(heading.y) else 1
	var center: Vector2 = (p-lot_origin)/CELL
	center[axis] += signf(heading[axis])*(span[axis]*.5+1.5)
	var next := Vector2i((center-Vector2(span)*.5).round())
	if cursor == next and level == storey: return false
	cursor = next
	level = storey
	return true

func stop():
	bag.building = false
	reset_tool()
	reason = ''

func plan(p: Vector2) -> Change:
	var change = Change.new()
	if demolishing:
		removal = removal_target()
		if removal: change.removed.append(removal)
		else: change.error = '光标处没有构件'
	else:
		change.added.append(preview())
		if change.added[0].bounds().intersects(preload('res://foundation/mountain.gd').ACCESS): change.error = '请留出旧矿洞入口'
		if not change.added[0].level:
			var area: Rect2 = change.added[0].bounds().grow(.65)
			for tree in forest:
				if area.has_point(tree):
					change.error = '请先砍掉附近的树木'
					break
	if not change.error: validate(change,p)
	reason = change.error
	return change

func _valid_size(type: int,size: Vector2i) -> bool:
	var standard: Vector2i = SIZES[type]
	if type == STAIRS: return size.y == HEIGHT and size.x in [4,8]
	if type in [BOARD,WALL,ROOF,WINDOW]:
		return size.x >= (2 if type == WINDOW else 1) and size.y >= 1 and size.x <= standard.x and size.y <= standard.y
	return size == standard or size == sizes[type]

func _settle(change: Change,check: bool) -> String:
	var item = change.piece
	var id = PARTS.find_key(item.kind)
	if not id or not _valid_size(item.kind,item.size_local()): return '构件尺寸无效'
	var goods = {id:1}
	return pack.exchange(goods,{},check) if change.added else pack.exchange({},goods,check)

func quote(change: Change):
	change.error = _settle(change,true)

func commit(change: Change) -> String:
	if change.error: return change.error
	var error = _settle(change,false)
	if error: return error
	apply_change(change)
	history.append(change)
	redo.clear()
	return ''

# Reverse the piece transaction, never an old snapshot of the whole backpack.
func revisit(backward: bool,p: Vector2) -> String:
	var source_stack = history if backward else redo
	if not source_stack: return '没有可撤销的施工' if backward else '没有可重做的施工'
	var original: Change = source_stack.back()
	var change = Change.new()
	change.removed = original.added if backward else original.removed
	change.added = original.removed if backward else original.added
	validate(change,p)
	if change.error: return change.error
	var error = _settle(change,false)
	if error: return error
	apply_change(original,backward)
	source_stack.pop_back()
	var destination_stack = redo if backward else history
	destination_stack.append(original)
	return ''

func progress(crafting) -> String:
	var message := ''
	var boards := 0
	for item in parts:
		if item.fixed: continue
		if item.kind == DESK and 'work' not in crafting.books: message = crafting.learn('work')
		if item.kind == BOARD: boards += 1
	if boards >= 3 and 'house' not in crafting.books: message = crafting.learn('house')
	return message

func layout_snapshot() -> Dictionary:
	var data = super.layout_snapshot()
	data.origin = lot_origin
	return data

func load_layout(data: Dictionary) -> bool:
	if not Schema.fields(data,{storey=TYPE_INT,ramp=TYPE_INT,pieces=TYPE_ARRAY,position=TYPE_VECTOR2}): return false
	if data.storey < 0 or data.storey >= LEVELS or data.ramp < -1 or data.ramp >= data.pieces.size(): return false
	var origin = data.get('origin',ORIGIN)
	if origin not in [ORIGIN,Vector2(-12,-9),BOUNDS.position]: return false
	var offset := Vector2i((origin-BOUNDS.position)/CELL)
	for record in data.pieces:
		if not Schema.fields(record,{kind=TYPE_INT,turn=TYPE_INT,level=TYPE_INT,rect=TYPE_RECT2I,finish=TYPE_INT,opened=TYPE_BOOL}): return false
		if not PARTS.find_key(record.kind) or record.turn < 0 or record.turn > 3 or record.finish != 0: return false
		var rect: Rect2i = record.rect
		var size = Vector2i(rect.size.y,rect.size.x) if record.turn%2 else rect.size
		if not _valid_size(record.kind,size): return false
		var part = piece(record.kind,rect.position+offset,record.turn,record.level,size)
		if part.kind == WINDOW:
			if not Schema.fields(record,{panes=TYPE_INT,sill=TYPE_INT}): return false
			part.panes = record.panes
			part.sill = record.sill
		if add_layout(part): return false
		if record.kind == DOOR and record.opened: set_door(part,true)
	storey = data.storey
	if data.ramp >= 0:
		ramp = parts[_layout_count+data.ramp]
		if ramp.kind != STAIRS: return false
	update_view(data.position)
	return true
