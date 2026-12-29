extends Control

# Context actions and the town directory share one modal input surface.
const ROWS = 11
const Bindings = preload('res://core/input/bindings.gd')
const Paper = preload('res://paper.gd')
var list = VBoxContainer.new()
var index = 0
var guide = Label.new()
var heading = Label.new()
var feedback = Label.new()
var parents = []
var rebuild = Callable()
var repeatable = false
var restore_row = -1
var entries = []
var using_pad = false
var sounds
var directory = false
var page = 0
var counter = Label.new()
var pager = HBoxContainer.new()
var suspended = false
@onready var mark = Paper.theme().get_stylebox('selected','Button')

func _ready():
	size = Vector2(1280,720)
	theme = Paper.theme()
	for label in [heading,guide,feedback]:
		label.position.x = 170
		label.size.x = 940
		label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		label.mouse_filter = MOUSE_FILTER_IGNORE
		label.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
		add_child(label)
	heading.position = Vector2(244,34)
	heading.size.x = 792
	feedback.position.y = 70
	heading.add_theme_font_size_override('font_size',25)
	heading.add_theme_color_override('font_color',Paper.PINE)
	feedback.add_theme_color_override('font_color',Paper.RUST)
	guide.position.y = 646
	guide.theme_type_variation = &'HeadingLabel'
	list.position = Vector2(200,104)
	list.size.x = 880
	list.add_theme_constant_override('separation',5)
	add_child(list)
	pager.position = Vector2(460,601)
	pager.size.x = 360
	pager.alignment = BoxContainer.ALIGNMENT_CENTER
	add_child(pager)
	for step in [-1,1]:
		var b = Button.new()
		b.focus_mode = FOCUS_NONE
		b.mouse_default_cursor_shape = CURSOR_POINTING_HAND
		b.text = '上一页' if step < 0 else '下一页'
		b.custom_minimum_size = Vector2(112,38)
		b.pressed.connect(flip.bind(step))
		pager.add_child(b)
		if step < 0:
			counter.custom_minimum_size.x = 90
			counter.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
			pager.add_child(counter)
	hide()

func _draw():
	Paper.page(self,Rect2(112,18,1056,684))
	Paper.stamp(self,Vector2(170,36),'帐')
	draw_string(get_theme_default_font(),Vector2(1050,61),'1996',HORIZONTAL_ALIGNMENT_LEFT,-1,20,Paper.RUST)
	draw_line(Vector2(170,98),Vector2(1110,98),Paper.RULE,1)
	var y = list.position.y+(index%ROWS)*45+20
	draw_colored_polygon(PackedVector2Array([Vector2(178,y-7),Vector2(190,y),Vector2(178,y+7)]),Paper.RUST)

func add_command(title: String,command: Callable):
	var button = Button.new()
	button.text = title
	button.custom_minimum_size.y = 40
	button.add_theme_font_size_override('font_size',19)
	button.focus_mode = FOCUS_NONE
	button.mouse_default_cursor_shape = CURSOR_POINTING_HAND
	button.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	button.clip_text = true
	if get_theme_default_font().get_string_size(title,HORIZONTAL_ALIGNMENT_LEFT,-1,19).x > list.size.x-24:
		button.tooltip_text = title
	button.pressed.connect(execute.bind(command,list.get_child_count()))
	list.add_child(button)

# Save the source before dispatch: a callback may open another menu, suspend
# this one for the atlas, or discard the entire trail by changing areas.
func dismiss():
	hide()
	suspended = false
	directory = false
	repeatable = false
	rebuild = Callable()
	parents.clear()

func suspend():
	if not visible and parents: suspended = true

func resume():
	if not suspended: return
	suspended = false
	_restore_parent()

func _restore_parent():
	while parents and not visible:
		var view = parents.pop_back()
		if not view.build.is_valid(): continue
		restore_row = view.row
		view.build.call()
		restore_row = -1
	if not visible: dismiss()

func execute(command: Callable,row = -1):
	hide()
	directory = false
	if not command.is_valid():
		sounds.play('cancel')
		_restore_parent()
		return
	parents.append({build=rebuild,row=row if row >= 0 else index})
	rebuild = Callable()
	var before = sounds.play_count
	var message = command.call()
	if not visible and not suspended:
		if message is String and message and repeatable and parents:
			_restore_parent()
			feedback.text = message
		else: dismiss()
	if sounds.play_count == before: sounds.play('select')

func open(context,dispatch: Callable):
	if directory: return
	var options = {}
	for code in context.titles:
		var travel_option = context.RETURN_TITLE in context.titles and code in [KEY_TAB,KEY_M,KEY_R]
		if context.shortcuts[code] and not travel_option: continue
		options[context.titles[code]] = dispatch.bind(code)
	var next = options.keys()
	if visible and next == entries and using_pad == context.gamepad: return
	populate('街区手帐' if context.RETURN_TITLE in context.titles else '更多操作',options,context.gamepad,next)

func populate(title: String,options: Dictionary,pad: bool,labels = null,refresh = Callable(),stay = true):
	if suspended: dismiss()
	repeatable = stay and refresh.is_valid()
	rebuild = refresh if refresh.is_valid() else populate.bind(title,options,pad,labels)
	feedback.text = ''
	var next = options.keys() if labels == null else labels
	var previous = 0
	if visible:
		previous = next.find(entries[index]) if index < entries.size() else -1
		if previous < 0: previous = next.size()
	elif restore_row >= 0: previous = restore_row
	# Dynamic menus can rebuild themselves or redirect to an ancestor when
	# an item, recipe or project disappears. Never stack the same page twice.
	for i in parents.size():
		if parents[i].build == rebuild and parents[i].build.get_bound_arguments() == rebuild.get_bound_arguments():
			previous = parents[i].row
			parents.resize(i)
			break
	directory = labels == null
	heading.text = title
	entries = next
	for child in list.get_children():
		list.remove_child(child)
		child.queue_free()
	for option in options: add_command(option,options[option])
	add_command('返回',Callable())
	index = mini(previous,next.size())
	if not visible and restore_row < 0: sounds.play('open')
	show()
	select(0)
	show_device(using_pad if restore_row >= 0 else pad)

func show_device(pad: bool):
	using_pad = pad
	var accept = Bindings.label(&'interact' if pad else &'confirm',pad)
	var back = Bindings.label(&'cancel',pad)
	var choices = '上下选择    左右翻页' if pager.visible else '上下选择'
	guide.text = '%s      %s 确认      %s %s' % [choices,accept,back,'返回上一级' if parents else '返回']

func flip(step: int):
	if not pager.visible: return
	var count = list.get_child_count()
	var target = posmod(page+step,ceili(float(count)/ROWS))*ROWS
	select(mini(target+index%ROWS,count-1)-index)

func select(delta: int):
	var previous = index
	var old = list.get_child(index)
	old.remove_theme_stylebox_override('normal')
	old.remove_theme_stylebox_override('hover')
	index = posmod(index+delta,list.get_child_count())
	if index != previous: sounds.play('tick')
	var selected = list.get_child(index)
	selected.add_theme_stylebox_override('normal',mark)
	selected.add_theme_stylebox_override('hover',mark)
	queue_redraw()
	if delta and page == index/ROWS: return
	page = index/ROWS
	var total = ceili(float(list.get_child_count())/ROWS)
	pager.visible = total > 1
	counter.text = '%d / %d' % [page+1,total]
	for child in list.get_children(): child.visible = child.get_index()/ROWS == page

func key(code: int):
	match code:
		KEY_UP: select(-1)
		KEY_DOWN: select(1)
		KEY_LEFT: flip(-1)
		KEY_RIGHT: flip(1)
		KEY_ENTER,KEY_F,KEY_SPACE: list.get_child(index).pressed.emit()
		KEY_ESCAPE,KEY_V: execute(Callable())

func _gui_input(event):
	if event is InputEventMouseButton and event.pressed:
		match event.button_index:
			MOUSE_BUTTON_WHEEL_DOWN: select(1)
			MOUSE_BUTTON_WHEEL_UP: select(-1)
			MOUSE_BUTTON_RIGHT: execute(Callable())
			MOUSE_BUTTON_LEFT:
				if not Rect2(112,18,1056,684).has_point(event.position): execute(Callable())
