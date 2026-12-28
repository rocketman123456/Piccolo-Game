extends Control

var title: Label
var clock: Label
var mission: Label
var action: Label
var support: Label
var basics: Label
var more = Button.new()
var book: Label
var message: Label
var names: Array[Label] = []

func panel(pos: Vector2, width: float, size_px: int, centered=false, gold=false) -> Label:
	var label = Label.new()
	var bg = StyleBoxFlat.new()
	bg.bg_color = Color('222432ed') if not gold else Color('ffe4a9f7')
	bg.border_color = Color('ba8757') if gold else Color('cfa469')
	bg.border_width_left = 3
	bg.set_corner_radius_all(3)
	bg.content_margin_left = 14
	bg.content_margin_right = 14
	bg.content_margin_top = 8
	bg.content_margin_bottom = 8
	bg.shadow_color = Color('17142b55')
	bg.shadow_size = 5
	label.add_theme_stylebox_override('normal',bg)
	label.add_theme_color_override('font_color', Color('442f32') if gold else Color('fff1cd'))
	label.add_theme_font_size_override('font_size',size_px)
	label.position = pos
	label.size.x = width
	if centered: label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	add_child(label)
	return label

func _ready():
	var font = SystemFont.new()
	font.font_names = PackedStringArray(['PingFang SC','Microsoft YaHei','Noto Sans CJK SC'])
	theme = Theme.new()
	theme.default_font = font
	title = panel(Vector2(28,24),260,23,false,true)
	mission = panel(Vector2(28,80),260,17)
	clock = panel(Vector2(912,24),340,19,true)
	for i in 3: names.append(panel(Vector2.ZERO,68,16,true,i==0))
	action = panel(Vector2.ZERO,0,20,true,true)
	action.hide()
	support = panel(Vector2.ZERO,0,16)
	basics = panel(Vector2.ZERO,0,16)
	more.position = Vector2(28,651)
	more.size = Vector2(190,42)
	more.focus_mode = Control.FOCUS_NONE
	more.add_theme_font_size_override('font_size',18)
	add_child(more)
	message = panel(Vector2(0,534),0,22,true)
	book = panel(Vector2(927,92),325,19)

func prompt(context,modal: bool,busy: bool):
	more.visible = not modal and not busy
	_set_hint(basics,context.basics,modal)
	_set_hint(support,context.support,modal)
	_set_hint(action,context.primary,modal)
	basics.position = Vector2(28,643-basics.size.y)
	support.position = Vector2(1252,693)-support.size
	action.position = Vector2(1252,support.position.y-7)-action.size

func _set_hint(label: Label,text: String,modal: bool):
	label.visible = not modal and not text.is_empty()
	if modal or label.text == text: return
	label.text = text
	label.reset_size()

func center_text(label: Label, text: String):
	if label.text == text and label.visible == (text != ''): return
	label.text = text
	label.visible = not text.is_empty()
	label.reset_size()
	label.position.x = floor((1280-label.size.x)*.5)
