extends Control

signal chosen(code: int)
const Icons = preload('res://item_icons.gd')
const Bag = preload('res://bag.gd')
const CELL = 76
var bag: Bag
var slots = PackedInt32Array()
var amounts = PackedInt32Array()
var selected = -1
var hover = -1

func _ready():
	position = Vector2(336,619)
	size = Vector2(8*CELL,74)
	texture_filter = TEXTURE_FILTER_NEAREST
	mouse_default_cursor_shape = CURSOR_POINTING_HAND
	mouse_exited.connect(highlight.bind(-1))
	slots.resize(8)
	amounts.resize(8)

func highlight(index: int):
	if hover == index: return
	hover = index
	queue_redraw()

func _gui_input(event: InputEvent):
	if not event is InputEventMouse: return
	var index = floori(event.position.x/CELL)
	if not Rect2(Vector2.ZERO,size).has_point(event.position): return
	highlight(index)
	if event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT and event.pressed:
		chosen.emit(KEY_1+index)
		sync()

func sync():
	var changed = selected != bag.selected
	selected = bag.selected
	for i in 8:
		var id = bag.slots[i]
		var n = bag.items[id] if id >= 0 and not bag.building else 0
		if slots[i] != id or amounts[i] != n:
			slots[i] = id
			amounts[i] = n
			changed = true
	if changed: queue_redraw()

func _draw():
	var font = get_theme_default_font()
	var gold = Color('ffe1a2')
	draw_rect(Rect2(-6,-6,size.x+12,86),Color('191827eb'))
	for i in 8:
		var id = slots[i]
		var p = Vector2(i*CELL+2,1)
		var cell = Rect2(p,Vector2(72,72))
		var held = id == selected
		draw_rect(cell,Color('785539') if held else Color('46465b' if i == hover else '2b2d40'))
		draw_rect(cell,gold if held or i == hover else Color('a67d58'),3 if held else 1)
		draw_string(font,p+Vector2(6,17),str(i+1),HORIZONTAL_ALIGNMENT_LEFT,-1,14,gold)
		if id < 0: continue
		Icons.draw(self,p+Vector2(15,13),id)
		if bag.building:
			draw_string(font,p+Vector2(0,66),Bag.NAMES[id],HORIZONTAL_ALIGNMENT_CENTER,72,13,gold)
		elif id in Bag.TOOLS:
			draw_rect(Rect2(p+Vector2(10,60),Vector2(52,4)),Color('171524'))
			draw_rect(Rect2(p+Vector2(10,60),Vector2(52.0*amounts[i]/Bag.USES,4)),Color('8fdcb9') if amounts[i]>5 else Color('f1866b'))
		else: draw_string(font,p+Vector2(4,65),str(amounts[i]),HORIZONTAL_ALIGNMENT_RIGHT,60,16,gold)
