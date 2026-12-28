extends Control

signal picked(row: int,index: int)
const Icons = preload('res://item_icons.gd')
const Bag = preload('res://bag.gd')
const CELL = 76
const COLS = 8
const HEADER = 24
const ROW = HEADER+74
const GOLD = Color('ffe1a2')
const JADE = Color('91dfc9')
var bag: Bag
var stage: int = 0
var tools: Dictionary = {}
var tool: int = 0
var choices: Array = []
var commands = []
var slots = PackedInt32Array()
var amounts = PackedInt32Array()
var qualities = PackedInt32Array()
var selected = -1
var selected_tool = -1
var item_count = 0
var focus_row = -1
var hover = -1

func _ready():
	texture_filter = TEXTURE_FILTER_NEAREST
	mouse_exited.connect(highlight.bind(-1))
	if bag: sync()

func _items() -> Array:
	return choices if bag.building and not choices.is_empty() else bag.slots

func _bag_index(items: Array,index: int) -> int:
	return bag.plans.find(items[index]) if bag.building else index

func _selection(items: Array) -> int:
	return items.find(bag.blueprint) if bag.building else bag.find_slot(bag.held)

func _page(index: int) -> int:
	return maxi(index,0)/COLS

func _pages(count: int) -> int:
	return _page(count-1)+1

func navigate(code: int):
	if bag.building and stage == 0: return
	var picking_tool = bag.building and stage == 1
	if picking_tool: sync()
	var items = commands if picking_tool else _items()
	var current = items.find(tool) if picking_tool else _selection(items)
	var page = _page(current)
	var column = maxi(current,0)%COLS
	var step = -1 if code == KEY_LEFT or code == KEY_UP else 1
	var target = -1
	if code == KEY_LEFT or code == KEY_RIGHT:
		if current < 0: column = -1 if step > 0 else 0
		for offset in range(1,COLS+1):
			var index = page*COLS+posmod(column+offset*step,COLS)
			if index < items.size() and items[index] >= 0:
				target = index
				break
	elif code == KEY_UP or code == KEY_DOWN:
		var pages = _pages(items.size())
		for offset in range(1,pages+1):
			var start = posmod(page+offset*step,pages)*COLS
			var distance = COLS
			for index in range(start,mini(start+COLS,items.size())):
				var delta = absi(index-start-column)
				if items[index] >= 0 and delta < distance:
					target = index
					distance = delta
			if target >= 0: break
	if target < 0 or target == current: return
	if picking_tool: tool = items[target]
	else: bag.equip(_bag_index(items,target))
	sync()

func highlight(index: int):
	if hover == index: return
	hover = index
	mouse_default_cursor_shape = CURSOR_POINTING_HAND if hover >= 0 else CURSOR_ARROW
	queue_redraw()

func _gui_input(event: InputEvent):
	if not event is InputEventMouse: return
	var p = event.position
	if not Rect2(Vector2.ZERO,size).has_point(p) or fmod(p.y,ROW) < HEADER:
		highlight(-1)
		return
	var lower = p.y >= ROW
	var column = floori(p.x/CELL)
	var items = commands if lower else _items()
	var index = _page(selected_tool if lower else selected)*COLS+column
	if index >= items.size() or items[index] < 0:
		highlight(-1)
		return
	highlight(column+COLS if lower else column)
	if event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT and event.pressed:
		if lower: picked.emit(1,commands[index])
		else: picked.emit(2,_bag_index(items,index))
		sync()

func sync():
	if slots.is_empty():
		slots.resize(COLS)
		amounts.resize(COLS)
		qualities.resize(COLS)
	var height = ROW*2 if bag.building else ROW
	var resized = size.y != height
	if resized:
		size = Vector2(COLS*CELL,height)
		position = Vector2(336,693-height)
		highlight(-1)
	var items = _items()
	var index = _selection(items)
	var focus = stage if bag.building else 2
	var changed = resized or selected != index or focus_row != focus or item_count != items.size()
	selected = index
	focus_row = focus
	item_count = items.size()
	if bag.building:
		if commands.size() != tools.size():
			commands.resize(tools.size())
			changed = true
		var i = 0
		for command in tools:
			if commands[i] != command:
				commands[i] = command
				changed = true
			i += 1
		var active = commands.find(tool)
		if active != selected_tool:
			selected_tool = active
			changed = true
	var start = _page(selected)*COLS
	for i in COLS:
		var id = items[start+i] if start+i < item_count else -1
		var s = null if bag.building or id < 0 else bag.carried.stacks[start+i]
		var n = (s.durability if id in Bag.TOOLS else s.count) if s else 0
		var quality = s.quality if s else 0
		if slots[i] != id or amounts[i] != n or qualities[i] != quality:
			qualities[i] = quality
			slots[i] = id
			amounts[i] = n
			changed = true
	if changed: queue_redraw()

func _draw():
	if not bag: return
	draw_rect(Rect2(-6,-6,size.x+12,size.y+12),Color('191827eb'))
	_draw_row(2,'构件' if bag.building else '背包',selected,item_count)
	if bag.building: _draw_row(1,'建筑工具',selected_tool,commands.size())

func _draw_row(row: int,title: String,current: int,count: int):
	var font = get_theme_default_font()
	var lower = row == 1
	var y = ROW if lower else 0
	var focused = focus_row == row
	var accent = GOLD if focused else JADE
	var page = _page(current)
	var label = title+'   %d / %d' % [page+1,_pages(count)]
	if current >= 0:
		label += '    ·    '+(tools[tool] if lower else Bag.NAMES[slots[current%COLS]])
	draw_rect(Rect2(2,y+5,4,14),accent)
	draw_string(font,Vector2(14,y+17),label,HORIZONTAL_ALIGNMENT_LEFT,350,14,accent)
	if focused:
		draw_string(font,Vector2(360,y+17),'← →  选格      ↑ ↓  翻页',HORIZONTAL_ALIGNMENT_RIGHT,242,14,GOLD)
	for i in COLS:
		var index = page*COLS+i
		var p = Vector2(i*CELL+2,y+HEADER+1)
		var cell = Rect2(p,Vector2(72,72))
		var held = index == current
		var over = hover == (i+COLS if lower else i)
		var fill = Color('46465b' if over else '2b2d40')
		if held: fill = Color('785539' if focused else '305356')
		draw_rect(cell,fill)
		var border = (3 if focused else 2) if held else 1
		draw_rect(cell,accent if held or over else Color('a67d58'),false,border)
		if index >= count: continue
		if lower:
			var text: String = tools[commands[index]]
			draw_string(font,p+Vector2(0,42),text,HORIZONTAL_ALIGNMENT_CENTER,72,mini(17,68/maxi(1,text.length())),accent)
			continue
		var id = slots[i]
		if id < 0: continue
		Icons.draw(self,p+Vector2(15,9 if bag.building else 13),id)
		if qualities[i]: draw_string(font,p+Vector2(42,17),Bag.QUALITY[qualities[i]],HORIZONTAL_ALIGNMENT_LEFT,-1,12,GOLD)
		if bag.building:
			draw_string(font,p+Vector2(0,66),Bag.NAMES[id],HORIZONTAL_ALIGNMENT_CENTER,72,13,accent)
		elif id in Bag.TOOLS:
			draw_rect(Rect2(p+Vector2(10,60),Vector2(52,4)),Color('171524'))
			draw_rect(Rect2(p+Vector2(10,60),Vector2(52.0*amounts[i]/Bag.USES,4)),Color('8fdcb9') if amounts[i]>5 else Color('f1866b'))
		else: draw_string(font,p+Vector2(4,65),str(amounts[i]),HORIZONTAL_ALIGNMENT_RIGHT,60,16,GOLD)
