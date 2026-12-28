extends Control

# Context actions and the town directory share one modal input surface.
const ROWS = 11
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

func _ready():
	size = Vector2(1280,720)
	var shade = ColorRect.new()
	shade.color = Color('111322dd')
	shade.size = size
	shade.mouse_filter = MOUSE_FILTER_IGNORE
	add_child(shade)
	for label in [heading,guide,feedback]:
		label.size.x = size.x
		label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		label.mouse_filter = MOUSE_FILTER_IGNORE
		add_child(label)
	heading.position.y = 30
	feedback.position.y = 65
	heading.add_theme_font_size_override('font_size',22)
	heading.add_theme_color_override('font_color',Color('ffda82'))
	guide.position.y = 666
	guide.add_theme_font_size_override('font_size',17)
	list.position = Vector2(280,100)
	list.size.x = 720
	add_child(list)
	pager.position = Vector2(460,607)
	pager.size.x = 360
	pager.alignment = BoxContainer.ALIGNMENT_CENTER
	add_child(pager)
	for step in [-1,1]:
		var b = Button.new()
		b.focus_mode = FOCUS_NONE
		b.text = '上一页' if step < 0 else '下一页'
		b.custom_minimum_size = Vector2(112,38)
		b.pressed.connect(flip.bind(step))
		pager.add_child(b)
		if step < 0:
			counter.custom_minimum_size.x = 90
			counter.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
			pager.add_child(counter)
	hide()

func add_command(title: String,command: Callable):
	var button = Button.new()
	button.text = title
	button.custom_minimum_size.y = 39
	button.add_theme_font_size_override('font_size',18)
	button.focus_mode = FOCUS_NONE
	button.pressed.connect(execute.bind(command,list.get_child_count()))
	list.add_child(button)

func restore_page(view):
	restore_row = view.row
	view.build.call()
	restore_row = -1

func execute(command: Callable,row = -1):
	hide()
	directory = false
	var build = rebuild
	rebuild = Callable()
	if not command.is_valid():
		sounds.play('cancel')
		if parents: restore_page(parents.pop_back())
		return
	var before = sounds.play_count
	var message = command.call()
	if visible:
		# A cross-link back to an ancestor is not another level.
		for i in parents.size():
			if parents[i].build == rebuild:
				parents.resize(i)
				return
		parents.append({build=build,row=row})
	elif message is String and message and repeatable:
		restore_page({build=build,row=row})
		feedback.text = message
	else:
		parents.clear()
	if sounds.play_count == before: sounds.play('select')

func open(context,dispatch: Callable):
	if directory: return
	var options = {}
	for code in context.titles:
		if context.shortcuts[code]: continue
		options[context.titles[code]] = dispatch.bind(code)
	var next = options.keys()
	if visible and next == entries and using_pad == context.gamepad: return
	populate('更多操作',options,context.gamepad,next)

func populate(title: String,options: Dictionary,pad: bool,labels = null,refresh = Callable(),stay = true):
	repeatable = stay and refresh.is_valid()
	rebuild = refresh if refresh.is_valid() else populate.bind(title,options,pad,labels)
	feedback.text = ''
	var next = options.keys() if labels == null else labels
	var previous = 0
	if visible:
		previous = next.find(entries[index]) if index < entries.size() else -1
		if previous < 0: previous = next.size()
	directory = labels == null
	heading.text = title
	entries = next
	using_pad = pad
	guide.text = '上下选择    左右翻页    A 执行    B 返回' if pad else '上下选择    左右翻页    Enter 执行    Esc 返回'
	for child in list.get_children():
		list.remove_child(child)
		child.queue_free()
	for option in options: add_command(option,options[option])
	add_command('返回',Callable())
	index = mini(restore_row,next.size()) if restore_row >= 0 else previous
	if not visible and restore_row < 0: sounds.play('open')
	show()
	select(0)

func flip(step: int):
	var count = list.get_child_count()
	var target = posmod(page+step,ceili(float(count)/ROWS))*ROWS
	select(mini(target+index%ROWS,count-1)-index)

func select(delta: int):
	var previous = index
	list.get_child(index).self_modulate = Color.WHITE
	index = posmod(index+delta,list.get_child_count())
	if index != previous: sounds.play('tick')
	list.get_child(index).self_modulate = Color('ffca72')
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
			_: execute(Callable())
