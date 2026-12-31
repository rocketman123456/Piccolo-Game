extends Control

# Context actions and the town directory share one modal input surface.
const ROWS = 9
const ROW_HEIGHT = 42
const GAP = 4
const INSET = 62
const Bindings = preload('res://core/input/bindings.gd')
const Paper = preload('res://paper.gd')
const InventoryGrid = preload('res://ui/inventory_grid.gd')
var grid = InventoryGrid.new()
var _inventory = null
var rows_list = VBoxContainer.new()
var list: Control = rows_list
var board = Control.new()
var sections = {}
var columns = []
const COLUMN_WIDTH = 262
const COLUMN_STEP = 278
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
var era := ''
var trail = Label.new()
var sheet := Rect2()
var line = Paper.entry(Color('f7e8cb'),Paper.TAN)
var hover = Paper.entry(Paper.TAN,Paper.RUST)
var mark = Paper.entry(Paper.PINE,Paper.GOLD)
var pressed = Paper.entry(Paper.RUST,Paper.GOLD)

func _ready():
	size = Vector2(1280,720)
	theme = Paper.theme()
	for label in [heading,trail,guide,feedback]:
		label.mouse_filter = MOUSE_FILTER_IGNORE
		label.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
		add_child(label)
	heading.add_theme_font_size_override('font_size',25)
	heading.add_theme_color_override('font_color',Paper.PINE)
	trail.add_theme_font_size_override('font_size',15)
	trail.add_theme_color_override('font_color',Paper.RUST)
	feedback.add_theme_font_size_override('font_size',16)
	feedback.add_theme_color_override('font_color',Paper.RUST)
	guide.add_theme_font_size_override('font_size',16)
	guide.add_theme_color_override('font_color',Paper.PINE)
	guide.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	rows_list.add_theme_constant_override('separation',GAP)
	add_child(board)
	add_child(grid)
	grid.hide()
	add_child(list)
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
	if not sheet.has_area(): return
	Paper.page(self,sheet)
	Paper.stamp(self,sheet.position+Vector2(INSET,27),'物' if list==grid else '帐')
	var position_label = '%02d  /  %02d' % [index+1,list.get_child_count()]
	draw_string(Paper.lettering(),Vector2(sheet.end.x-192,trail.position.y+17),position_label,HORIZONTAL_ALIGNMENT_RIGHT,108,15,Paper.RUST)
	var foot = Vector2(list.position.x,guide.position.y-7)
	draw_line(foot,foot+Vector2(list.size.x,0),Paper.RULE,1)
	if list==board:
		for i in columns.size():
			var start = board.position+Vector2(i*COLUMN_STEP,-14)
			draw_string(Paper.lettering(),start,columns[i].title,HORIZONTAL_ALIGNMENT_LEFT,COLUMN_WIDTH,20,Paper.RUST)
			draw_line(start+Vector2(0,6),start+Vector2(COLUMN_WIDTH,6),Paper.RULE,1)
		return
	var left = Vector2(list.position.x,list.position.y-9)
	draw_line(left,left+Vector2(list.size.x,0),Paper.RULE,1)
	if list==grid: return
	var at = list.position+Vector2(-13,(index%ROWS)*(ROW_HEIGHT+GAP)+ROW_HEIGHT/2)
	draw_colored_polygon(PackedVector2Array([at+Vector2(-5,-6),at+Vector2(4,0),at+Vector2(-5,6)]),Paper.RUST)
	if heading.text == '鸣坂手帐':
		for i in mini(entries.size()-page*ROWS,ROWS):
			var origin = list.position+Vector2(-42,i*(ROW_HEIGHT+GAP)+ROW_HEIGHT/2+6)
			draw_string(Paper.lettering(),origin,'%02d' % (page*ROWS+i+1),HORIZONTAL_ALIGNMENT_CENTER,22,16,Paper.RUST)

func _layout_board():
	sheet = Rect2(44,60,1192,600)
	trail.position = sheet.position+Vector2(114,17)
	heading.position = sheet.position+Vector2(114,38)
	trail.size.x = 870
	heading.size.x = 900
	board.position = sheet.position+Vector2(48,134)
	board.size = Vector2(1096,410)
	guide.position = sheet.position+Vector2(48,550)
	guide.size.x = board.size.x
	feedback.position = sheet.position+Vector2(470,40)
	feedback.size.x = 640
	for i in columns.size():
		var col = columns[i]
		for row in col.count:
			var button = board.get_child(col.first+row)
			button.position = Vector2(i*COLUMN_STEP,row*(ROW_HEIGHT+GAP))
			button.size = Vector2(COLUMN_WIDTH,ROW_HEIGHT)

func _layout_page(title: String):
	if list==board:
		_layout_board()
		return
	if list==grid:
		sheet = Rect2(44,36,1192,648)
		trail.position = sheet.position+Vector2(114,17)
		heading.position = sheet.position+Vector2(114,38)
		trail.size.x = 870
		heading.size.x = 970
		grid.position = sheet.position+Vector2(48,110)
		feedback.position = sheet.position+Vector2(48,76)
		feedback.size.x = grid.size.x
		pager.position = grid.position+Vector2(0,443)
		pager.size.x = grid.size.x
		guide.position = sheet.position+Vector2(48,604)
		guide.size.x = grid.size.x
		return
	var font = get_theme_default_font()
	var margin = INSET+26 if title == '鸣坂手帐' else INSET
	var width = font.get_string_size(title,HORIZONTAL_ALIGNMENT_LEFT,-1,25).x+margin+134
	var available = size.x-104-margin-72
	for i in entries.size():
		var button = list.get_child(i)
		var text_width = font.get_string_size(button.text,HORIZONTAL_ALIGNMENT_LEFT,-1,19).x
		if text_width > available:
			var points = maxi(15,floori(19*available/text_width))
			button.add_theme_font_size_override('font_size',points)
			button.tooltip_text = button.text
		width = maxf(width,text_width+margin+72)
	width = clampf(ceilf(width),552,size.x-104)
	var count = list.get_child_count()
	var rows = mini(count,ROWS)
	var list_height = rows*(ROW_HEIGHT+GAP)-GAP
	var height = 112+list_height+66+(44 if count > ROWS else 0)
	sheet = Rect2(((size-Vector2(width,height))*.5).floor(),Vector2(width,height))
	var start = sheet.position+Vector2(margin,0)
	var inner_width = width-margin-36
	trail.position = sheet.position+Vector2(INSET+52,17)
	trail.size.x = width-INSET-254
	heading.position = sheet.position+Vector2(INSET+52,38)
	heading.size.x = width-INSET-130
	feedback.position = start+Vector2(0,77)
	feedback.size.x = inner_width
	feedback.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	list.position = start+Vector2(0,112)
	list.size = Vector2(inner_width,list_height)
	pager.position = list.position+Vector2(0,list_height+7)
	pager.size.x = inner_width
	guide.position = Vector2(start.x,sheet.end.y-43)
	guide.size.x = inner_width

func add_command(title: String,command: Callable):
	var button = Button.new()
	button.text = title
	button.custom_minimum_size.y = ROW_HEIGHT
	button.alignment = HORIZONTAL_ALIGNMENT_LEFT
	if list!=grid:
		button.add_theme_stylebox_override('normal',line)
		button.add_theme_stylebox_override('hover',hover)
		button.add_theme_stylebox_override('pressed',pressed)
		button.add_theme_stylebox_override('hover_pressed',pressed)
		button.add_theme_font_size_override('font_size',19)
	button.focus_mode = FOCUS_NONE
	button.mouse_default_cursor_shape = CURSOR_POINTING_HAND
	button.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	button.clip_text = true
	button.pressed.connect(execute.bind(command,list.get_child_count()))
	list.add_child(button)
	button.gui_input.connect(_point.bind(button))
	if list==grid: grid.setup(button,title)

# Motion rather than mouse_entered: rebuilding under a stationary pointer
# must not steal restored keyboard or controller focus.
func _point(event: InputEvent,button: Button):
	if event is InputEventMouseMotion and event.relative and button.get_index()!=index:
		select(button.get_index()-index)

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
	while parents and not visible and not suspended:
		var view = parents.pop_back()
		if not view.build.is_valid(): continue
		restore_row = view.row
		view.build.call()
		restore_row = -1
	if not visible and not suspended: dismiss()

func execute(command: Callable,row = -1):
	hide()
	directory = false
	if not command.is_valid():
		sounds.play('cancel')
		_restore_parent()
		return
	parents.append({build=rebuild,row=row if row >= 0 else index,title=heading.text.get_slice('·',0).strip_edges()})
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
		if context.shortcuts[code]: continue
		options[context.titles[code]] = dispatch.bind(code)
	var next = options.keys()
	if visible and next == entries and using_pad == context.gamepad: return
	populate('更多操作',options,context.gamepad,next)

# Like sections, these are consumed by the next menu; the caller's refresh
# callback rebuilds both the commands and the item data when returning.
func show_inventory(cards: Dictionary):
	_inventory = cards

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
	var path := PackedStringArray()
	for view in parents:
		path.append(view.get('title','地图'))
	trail.text = '  ›  '.join(path)+'  ›' if parents else '鸣坂町   /   '+era+'   /   目录'
	entries = next
	for child in list.get_children():
		list.remove_child(child)
		child.queue_free()
	columns.clear()
	if _inventory != null: grid.cards = _inventory
	elif list==grid: grid.cards = {}
	grid.visible = _inventory != null
	_inventory = null
	list = grid if grid.visible else (board if sections else rows_list)
	board.visible = list==board
	rows_list.visible = list==rows_list
	var first = 0
	for title_key in sections:
		var count = sections[title_key].size()
		columns.append({title=title_key,first=first,count=count})
		first += count
	if columns: columns.back().count += 1
	sections = {}
	for option in options: add_command(option,options[option])
	add_command('返回',Callable())
	list.get_child(-1).alignment = HORIZONTAL_ALIGNMENT_CENTER
	index = mini(previous,next.size())
	if not visible and restore_row < 0: sounds.play('open')
	show()
	select(0)
	_layout_page(title)
	show_device(using_pad if restore_row >= 0 else pad)

func show_device(pad: bool):
	using_pad = pad
	var accept = Bindings.label(&'interact' if pad else &'confirm',pad)
	var back = Bindings.label(&'cancel',pad)
	var choices = '上下选择    左右翻页' if pager.visible else '上下选择'
	if list==board: choices = '上下选择    左右换栏'
	if list==grid:
		choices = '方向选择'
		if pager.visible:
			choices += '    '+(Bindings.pair(&'previous_item',&'next_item',pad)+' 翻页' if pad else '移至边缘翻页')
	guide.text = '%s      %s 确认      %s %s' % [choices,accept,back,'返回上一级' if parents else '关闭']

func flip(step: int):
	if list==board:
		for i in columns.size():
			var col = columns[i]
			if index>=col.first+col.count: continue
			var dest = columns[posmod(i+step,columns.size())]
			select(dest.first+mini(index-col.first,dest.count-1)-index)
			return
	if not pager.visible: return
	var count = list.get_child_count()
	var capacity = InventoryGrid.CAPACITY if list==grid else ROWS
	var target = posmod(page+step,ceili(float(count)/capacity))*capacity
	select(mini(target+index%capacity,count-1)-index)

func select(delta: int):
	var previous = index
	index = posmod(index+delta,list.get_child_count())
	if index != previous:
		var old = list.get_child(previous)
		old.add_theme_stylebox_override('normal',grid.plain if list==grid else line)
		old.add_theme_stylebox_override('hover',grid.hovered if list==grid else hover)
		old.remove_theme_color_override('font_color')
		old.remove_theme_color_override('font_hover_color')
		sounds.play('tick')
	var selected = list.get_child(index)
	var highlight = grid.selected if list==grid else mark
	selected.add_theme_stylebox_override('normal',highlight)
	selected.add_theme_stylebox_override('hover',highlight)
	selected.add_theme_color_override('font_color',Paper.SHEET)
	selected.add_theme_color_override('font_hover_color',Paper.SHEET)
	queue_redraw()
	if list==board:
		pager.hide()
		page = 0
		return
	if list==grid: grid.focus_slot(index)
	var capacity = InventoryGrid.CAPACITY if list==grid else ROWS
	if delta:
		if page == index/capacity: return
		for i in range(page*capacity,mini((page+1)*capacity,list.get_child_count())):
			list.get_child(i).hide()
	page = index/capacity
	var total = ceili(float(list.get_child_count())/capacity)
	pager.visible = total > 1
	counter.text = '%d / %d' % [page+1,total]
	if delta:
		for i in range(page*capacity,mini((page+1)*capacity,list.get_child_count())):
			list.get_child(i).show()
	else:
		for child in list.get_children(): child.visible = child.get_index()/capacity == page

func key(code: int):
	match code:
		KEY_UP,KEY_DOWN:
			var step = -1 if code==KEY_UP else 1
			select(grid.vertical(index,step)-index if list==grid else step)
		KEY_LEFT,KEY_RIGHT:
			var step = -1 if code==KEY_LEFT else 1
			if list==grid: select(step)
			else: flip(step)
		KEY_ENTER,KEY_F,KEY_SPACE: list.get_child(index).pressed.emit()
		KEY_ESCAPE,KEY_V: execute(Callable())

func _input(event):
	if not is_visible_in_tree() or not event is InputEventMouseButton: return
	if event.button_index==MOUSE_BUTTON_RIGHT:
		get_viewport().set_input_as_handled()
		if event.pressed: execute(Callable())

func _gui_input(event):
	if event is InputEventMouseButton and event.pressed:
		match event.button_index:
			MOUSE_BUTTON_WHEEL_DOWN: select(1)
			MOUSE_BUTTON_WHEEL_UP: select(-1)
			MOUSE_BUTTON_LEFT:
				if not sheet.grow(7).has_point(event.position): execute(Callable())
