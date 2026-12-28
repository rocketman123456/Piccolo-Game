extends Control

# The same contextual commands are available from the pad, keyboard and mouse.
var list = VBoxContainer.new()
var index = 0
var guide = Label.new()
var entries = []
var using_pad = false
var sounds

func _ready():
	size = Vector2(1280,720)
	var shade = ColorRect.new()
	shade.color = Color('111322aa')
	shade.size = size
	shade.mouse_filter = MOUSE_FILTER_IGNORE
	add_child(shade)
	list.position.x = 428
	list.custom_minimum_size.x = 424
	guide.position = Vector2(0,663)
	guide.size.x = 1280
	guide.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	guide.add_theme_font_size_override('font_size',18)
	add_child(guide)
	add_child(list)
	hide()

func add_command(title: String,command: Callable):
	var button = Button.new()
	button.text = title
	button.custom_minimum_size.y = 35
	button.add_theme_font_size_override('font_size',18)
	button.focus_mode = FOCUS_NONE
	button.pressed.connect(execute.bind(command))
	list.add_child(button)

func execute(command: Callable):
	hide()
	if not command.is_valid():
		sounds.play('cancel')
		return
	# Let the dispatched action supply its own feedback when possible.
	var before = sounds.play_count
	command.call()
	if sounds.play_count == before: sounds.play('select')

func open(context,dispatch: Callable):
	var next = context.titles.values()
	if visible and next == entries and using_pad == context.gamepad: return
	var previous = 0
	if visible:
		previous = next.find(entries[index]) if index < entries.size() else -1
		if previous < 0: previous = next.size()
	entries = next
	using_pad = context.gamepad
	guide.text = '方向键选择    A 执行    B 返回' if using_pad else '方向键选择    Enter 执行    Esc 返回'
	for child in list.get_children():
		list.remove_child(child)
		child.queue_free()
	for code in context.titles:
		var title = context.titles[code]
		var shortcut = context.shortcuts[code]
		if shortcut: title += '     ·     '+shortcut
		add_command(title,dispatch.bind(code))
	add_command('返回',Callable())
	list.reset_size()
	list.position.y = floor((660-list.get_combined_minimum_size().y)/2)
	index = previous
	if not visible: sounds.play('open')
	show()
	select(0)

func select(delta: int):
	var previous = index
	list.get_child(index).self_modulate = Color.WHITE
	index = posmod(index+delta,list.get_child_count())
	if index != previous: sounds.play('tick')
	list.get_child(index).self_modulate = Color('ffca72')

func key(code: int):
	match code:
		KEY_UP,KEY_LEFT: select(-1)
		KEY_DOWN,KEY_RIGHT: select(1)
		KEY_ENTER,KEY_F,KEY_SPACE: list.get_child(index).pressed.emit()
		KEY_ESCAPE,KEY_V: execute(Callable())

func _gui_input(event):
	if event is InputEventMouseButton and event.pressed: execute(Callable())
