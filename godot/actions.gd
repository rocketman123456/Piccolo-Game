extends Control

# The same contextual commands are available from the pad, keyboard and mouse.
var list = VBoxContainer.new()
var index = 0

func _ready():
	size = Vector2(1280,720)
	var shade = ColorRect.new()
	shade.color = Color('111322aa')
	shade.size = size
	shade.mouse_filter = MOUSE_FILTER_IGNORE
	add_child(shade)
	list.position.x = 460
	list.custom_minimum_size.x = 360
	add_child(list)
	hide()

func add_command(title: String,command: Callable):
	var button = Button.new()
	button.text = title
	button.custom_minimum_size.y = 40
	button.add_theme_font_size_override('font_size',18)
	button.focus_mode = FOCUS_NONE
	button.pressed.connect(execute.bind(command))
	list.add_child(button)

func execute(command: Callable):
	hide()
	if command.is_valid(): command.call()

func open(commands: Dictionary):
	for child in list.get_children():
		list.remove_child(child)
		child.queue_free()
	for title in commands: add_command(title,commands[title])
	add_command('返回',Callable())
	list.reset_size()
	list.position.y = floor((720-list.get_combined_minimum_size().y)/2)
	index = 0
	show()
	select(0)

func select(delta: int):
	list.get_child(index).self_modulate = Color.WHITE
	index = posmod(index+delta,list.get_child_count())
	list.get_child(index).self_modulate = Color('ffca72')

func key(code: int):
	match code:
		KEY_UP,KEY_LEFT: select(-1)
		KEY_DOWN,KEY_RIGHT: select(1)
		KEY_ENTER,KEY_F,KEY_SPACE: list.get_child(index).pressed.emit()
		KEY_ESCAPE,KEY_V: hide()

func _gui_input(event):
	if event is InputEventMouseButton and event.pressed: hide()
