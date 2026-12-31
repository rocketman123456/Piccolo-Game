extends Control

const EDGE = 28
const GAP = 8
const BOTTOM = 693
const SIDE_WIDTH = 290

var presenter = preload('res://ui/hud_presenter.gd').new()
@onready var field: Control = $Field
@onready var title: Label = $Field/Title
@onready var clock: Label = $Field/Clock
@onready var mission: Label = $Field/Mission
@onready var action: Label = $Field/Action
@onready var support: Label = $Field/Support
@onready var basics: Label = $Field/Basics
@onready var more: Button = $Field/More
@onready var book: Label = $Field/Book
@onready var message: Label = $Field/Message
@onready var names: Array[Label] = [$Field/Name0,$Field/Name1,$Field/Name2]
@onready var shortcuts: VBoxContainer = $Field/Shortcuts
@onready var primary: Button = $Field/Shortcuts/Primary
@onready var secondary: Button = $Field/Shortcuts/Secondary
var _hint_width := 0
var _message_width := 0

func setup_actions(t):
	primary.pressed.connect(t.perform.bind(&'interact'))
	secondary.pressed.connect(t.perform.bind(&'secondary'))

func sync_actions(t,active: bool):
	shortcuts.visible = active
	if not active: return
	var w = t.wild
	var c = t.controls
	primary.visible = KEY_F in c.titles
	if primary.visible:
		action.hide()
		primary.text = c.primary
	secondary.visible = c.quick.is_valid() or not w.held.is_empty()
	if secondary.visible:
		var label = '更多现场操作' if c.quick.is_valid() else w.held+' · 用途与登记'
		if w.held in w.forge.FOOD: label = w.held+' · 食用与更多'
		elif w.held in w.forge.CHARMS: label = w.held+' · 使用与更多'
		secondary.text = c.binding(&'secondary')+'  '+label

func prompt(context,modal: bool,occupied: bool,compact: bool):
	more.visible = not modal and not occupied
	var width = SIDE_WIDTH if compact else 512
	_set_hint(basics,context.basics,modal,width)
	_set_hint(support,context.support,modal,width)
	_set_hint(action,context.primary,modal,width)
	if modal: return
	_hint_width = width
	var beside = more.visible and more.size.x+GAP+basics.size.x <= width
	if beside:
		basics.position = Vector2(more.position.x+more.size.x+GAP,BOTTOM-basics.size.y)
	else:
		var left_bottom = more.position.y-GAP if more.visible else BOTTOM
		basics.position = Vector2(EDGE,left_bottom-basics.size.y)
	support.position = Vector2(size.x-EDGE,BOTTOM)-support.size
	var right_bottom = support.position.y-GAP if support.visible else BOTTOM
	action.position = Vector2(size.x-EDGE,right_bottom)-action.size

func _set_hint(label: Label,text: String,modal: bool,width: int):
	label.visible = not modal and not text.is_empty()
	if modal or (label.text == text and _hint_width == width): return
	if text.is_empty():
		label.text = ''
		return
	_fit(label,text,width)

# Short captions hug the text; long bindings wrap before reaching the tool tray.
func _fit(label: Label,text: String,width: int):
	label.autowrap_mode = TextServer.AUTOWRAP_OFF
	label.text = text
	label.reset_size()
	if label.size.x > width:
		label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		label.size = Vector2(width,0)
		label.size.y = label.get_minimum_size().y

func show_message(text: String,bar: Control):
	if text.is_empty():
		if message.visible:
			message.hide()
			message.text = ''
		return
	var width = 600 if bar.visible else 870
	if text != message.text or width != _message_width:
		_message_width = width
		_fit(message,text,width)
	message.show()
	var bottom = bar.position.y-16 if bar.visible else BOTTOM
	if bar.visible and bar.filters.visible: bottom += bar.filters.position.y
	if not bar.visible:
		if basics.visible: bottom = minf(bottom,basics.position.y-GAP)
		if support.visible: bottom = minf(bottom,support.position.y-GAP)
		if action.visible: bottom = minf(bottom,action.position.y-GAP)
		if more.visible: bottom = minf(bottom,more.position.y-GAP)
	message.position = Vector2(floor((size.x-message.size.x)*.5),minf(534,bottom-message.size.y))
