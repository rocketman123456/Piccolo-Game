extends Control

# The parent owns commands, history and input. This view only maps their indices
# to slots and paints the selected item's field notes.
const Paper = preload('res://paper.gd')
const Icons = preload('res://item_icons.gd')
const COLUMNS = 5
const CAPACITY = COLUMNS*4
const STEP = Vector2(150,110)
const SLOT = STEP-Vector2(8,8)
const NOTES = Rect2(762,0,334,432)
const ACTION = Rect2(NOTES.position+Vector2(20,368),Vector2(294,42))
const WRAP = TextServer.BREAK_MANDATORY | TextServer.BREAK_WORD_BOUND | TextServer.BREAK_ADAPTIVE
var cards = {}
var current = 0
var paper = Paper.box(Color('f7e8cb'),Paper.RULE)
var selected = Paper.box(Paper.PINE,Paper.GOLD,6,3)
var plain = Paper.box(Paper.SHEET,Paper.TAN,6,2)
var hovered = Paper.box(Paper.TAN,Paper.RUST,6,2)
var pushed = Paper.box(Paper.RUST,Paper.GOLD,6,2)

func _init():
	size = NOTES.end
	texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
	mouse_filter = MOUSE_FILTER_PASS
	for style in [plain,hovered,selected,pushed]:
		style.content_margin_top = 12
		style.content_margin_bottom = 4
		style.content_margin_left = 6
		style.content_margin_right = 6

func setup(button: Button,label: String):
	var slot = button.get_index()%CAPACITY
	button.position = Vector2(slot%COLUMNS,slot/COLUMNS)*STEP
	button.alignment = HORIZONTAL_ALIGNMENT_CENTER
	button.tooltip_text = label
	button.add_theme_stylebox_override('normal',plain)
	button.add_theme_stylebox_override('hover',hovered)
	button.add_theme_stylebox_override('pressed',pushed)
	button.add_theme_stylebox_override('hover_pressed',pushed)
	button.add_theme_font_size_override('font_size',17)
	var card = cards.get(label)
	if not card:
		button.text = label.get_slice('·',0).strip_edges()
		button.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		button.size = SLOT
		return
	if card.icon not in Icons.textures:
		Icons.textures[card.icon] = ImageTexture.create_from_image(Icons.paint(card.icon))
	button.icon = Icons.textures[card.icon]
	button.expand_icon = true
	button.icon_alignment = HORIZONTAL_ALIGNMENT_CENTER
	button.vertical_icon_alignment = VERTICAL_ALIGNMENT_TOP
	button.add_theme_constant_override('icon_max_width',42)
	button.text = card.name
	if card.name.length() > 7: button.add_theme_font_size_override('font_size',15)
	button.size = SLOT
	button.draw.connect(_badge.bind(button,card))

func _badge(button: Button,card: Dictionary):
	var ink = Paper.GOLD if current==button.get_index() or button.is_pressed() else Paper.RUST
	button.draw_string(Paper.lettering(),Vector2(88,24),'×%d'%card.count,HORIZONTAL_ALIGNMENT_RIGHT,46,15,ink)
	if card.held or card.action=='食用':
		button.draw_string(Paper.lettering(),Vector2(8,24),'食用' if card.action=='食用' else '手持',HORIZONTAL_ALIGNMENT_LEFT,38,15,ink)

func focus_slot(index: int):
	current = index
	queue_redraw()

func vertical(index: int,step: int) -> int:
	var count = get_child_count()
	var target = index+step*COLUMNS
	if target < 0: return mini(((count-1)/COLUMNS)*COLUMNS+index,count-1)
	if target < count: return target
	if target/COLUMNS == (count-1)/COLUMNS: return count-1
	return index%COLUMNS

func _gui_input(event):
	if not event is InputEventMouseButton or not event.pressed or event.button_index!=MOUSE_BUTTON_LEFT: return
	var button = get_child(current)
	if ACTION.has_point(event.position) and button.tooltip_text in cards:
		accept_event()
		button.pressed.emit()

func _draw():
	var font = Paper.lettering()
	var at = NOTES.position+Vector2(20,0)
	draw_style_box(paper,NOTES)
	draw_line(at+Vector2(0,54),at+Vector2(294,54),Paper.RULE)
	var label = get_child(current).tooltip_text
	var card = cards.get(label)
	if not card:
		draw_string(font,at+Vector2(0,36),'背包操作',HORIZONTAL_ALIGNMENT_LEFT,294,19,Paper.RUST)
		draw_multiline_string(font,at+Vector2(0,108),label,HORIZONTAL_ALIGNMENT_LEFT,294,21,8,Paper.PINE,WRAP)
		return
	draw_string(font,at+Vector2(0,36),card.group,HORIZONTAL_ALIGNMENT_LEFT,180,19,Paper.RUST)
	if card.held: draw_string(font,at+Vector2(180,36),'手持中',HORIZONTAL_ALIGNMENT_RIGHT,114,17,Paper.PINE)
	draw_texture_rect(get_child(current).icon,Rect2(at+Vector2(0,76),Vector2(84,84)),false)
	draw_multiline_string(font,at+Vector2(98,97),card.id,HORIZONTAL_ALIGNMENT_LEFT,196,19,2,Paper.PINE,WRAP)
	draw_string(font,at+Vector2(98,154),'持有　× %d'%card.count,HORIZONTAL_ALIGNMENT_LEFT,196,18,Paper.INK)
	draw_line(at+Vector2(0,182),at+Vector2(294,182),Paper.RULE)
	draw_multiline_string(font,at+Vector2(0,216),card.detail,HORIZONTAL_ALIGNMENT_LEFT,294,17,6,Paper.INK,WRAP)
	draw_rect(ACTION,Paper.PINE)
	draw_string(font,at+Vector2(0,396),'确认　·　'+card.action,HORIZONTAL_ALIGNMENT_CENTER,294,18,Paper.SHEET)
