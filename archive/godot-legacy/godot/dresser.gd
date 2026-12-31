extends Control

signal applied(recipes: Array)

const Looks = preload('res://looks.gd')
const Pixels = preload('res://pixels.gd')
const Animals = preload('res://animals.gd')
var subjects = ['律','奈绪','源叔','秋']
var catalog = Looks
var category = '人物'
var spacing = 37
var pause_button: Button
var sounds
const DIRECTIONS = ['正面','右侧','背面','左侧']
const ACTIONS = ['','walk','run','hoe','sow','water','harvest','hammer','gather','reach',
	'refill','axe','pick','shovel','sickle','rod','net','shears','bucket','pour','bug_net']
const MOTIONS = ['站立','行走','跑步','锄地','播种','浇水','收获','敲打','采集','伸手',
	'汲水','砍伐','挥镐','铲土','挥镰','垂钓','撒网','剪毛','提桶','倒水','捕虫']
const Paper = preload('res://paper.gd')
var photo = Paper.box(Paper.SHEET.lerp(Paper.BLUE,.25),Paper.TAN,6,2)

var original: Array
var drafts: Array
var person = 0
var direction = 0
var motion = 0
var phase = 0
var pixels
var preview = TextureRect.new()
var timer = Timer.new()
var gamepad = false
var rows = []
var row = 0
var column = 0
var cursor_frame = Panel.new()
var people: Array[Button] = []
var motions: Array[Button] = []
var choices = {}

func _button(text: String, x: int, y: int, w: int, h: int, callback: Callable) -> Button:
	var b = Button.new()
	b.text = text
	b.clip_text = true
	b.add_theme_font_size_override('font_size',14 if w < 50 else 17)
	b.position = Vector2(x,y)
	b.size = Vector2(w,h)
	b.focus_mode = FOCUS_NONE
	b.mouse_default_cursor_shape = CURSOR_POINTING_HAND
	b.pressed.connect(callback)
	add_child(b)
	return b

func _init(animals = false):
	if animals:
		catalog = Animals
		subjects = Animals.NAMES
		category = '动物'
		spacing = 48

func _ready():
	process_mode = Node.PROCESS_MODE_ALWAYS
	size = Vector2(1280,720)
	theme = Paper.theme()
	var width = 648/subjects.size()
	for i in subjects.size():
		var b = _button(subjects[i],566+i*width,56,width-8,40,_select.bind(i))
		b.toggle_mode = true
		b.add_theme_stylebox_override('normal',Paper.box([Paper.SAGE,Paper.TAN,Paper.SHEET.lerp(Paper.BLUE,.28)][i%3],Paper.INK))
		people.append(b)
	preview.position = Vector2(76,132)
	preview.size = Vector2(448,336)
	preview.texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
	preview.mouse_filter = MOUSE_FILTER_IGNORE
	add_child(preview)
	_button('向左转',76,483,126,37,_rotate.bind(-1))
	_button('向右转',398,483,126,37,_rotate.bind(1))
	var count = 3 if catalog == Animals else MOTIONS.size()
	var stride = 90 if catalog == Animals else 41
	for i in count:
		var y_pos = 547 if catalog == Animals else 527+38*(i/11)
		var b = _button(MOTIONS[i],76+stride*(i%11),y_pos,stride-2,35,_play.bind(i))
		b.toggle_mode = true
		motions.append(b)
	if catalog == Animals:
		pause_button = _button('暂停',346,547,88,38,_pause)
		pause_button.toggle_mode = true
		_button('下一帧',436,547,88,38,_step)
	timer.timeout.connect(_advance)
	add_child(timer)
	visibility_changed.connect(_sync_timer)
	var y = 120
	for field in catalog.FIELDS:
		_add_row(field,y)
		y += spacing
	_button('随机搭配',76,625,210,42,_shuffle)
	_button('还原当前'+category,314,625,210,42,_reset)
	_button('取消',900,625,126,42,hide)
	var apply = _button('确认全部',1040,625,166,42,_apply)
	apply.add_theme_stylebox_override('normal',Paper.box(Paper.RUST,Paper.INK,6,1,2))
	apply.add_theme_color_override('font_color',Paper.SHEET)
	# Group the actual controls by screen row, including colour swatches.
	var lines = {}
	for child in get_children():
		if child is Button:
			var y_pos = child.position.y
			if not lines.has(y_pos): lines[y_pos] = []
			lines[y_pos].append(child)
	var heights = lines.keys()
	heights.sort()
	for height in heights:
		var line = lines[height]
		for i in line.size():
			line[i].button_down.connect(_focus_button.bind(rows.size(),i))
		rows.append(line)
	cursor_frame.mouse_filter = MOUSE_FILTER_IGNORE
	cursor_frame.add_theme_stylebox_override('panel',Paper.box(Color.TRANSPARENT,Paper.RUST,8,2))
	add_child(cursor_frame)
	if drafts.is_empty(): hide()
	else: _select(person)

func _add_row(field: String, y: int):
	var options = catalog.FIELDS[field]
	var swatches = field in catalog.PALETTE
	var stride = floori((422.0 if swatches else 542.0)/options.size())
	choices[field] = []
	for i in options.size():
		var b = _button('' if swatches else options[i],668+i*stride,y,stride-5,31,_choose.bind(field,i))
		b.toggle_mode = true
		if swatches:
			var dye = Color(catalog.PALETTE[field][i])
			b.tooltip_text = options[i]
			b.add_theme_stylebox_override('normal',Paper.box(dye,Paper.TAN))
			b.add_theme_stylebox_override('hover',Paper.box(dye,Paper.RUST,6,2))
			var selected = Paper.box(dye,Paper.INK,6,2)
			b.add_theme_stylebox_override('pressed',selected)
			b.add_theme_stylebox_override('hover_pressed',selected)
			b.add_theme_color_override('font_pressed_color',Paper.INK if dye.get_luminance() > .38 else Paper.SHEET)
			b.add_theme_color_override('font_hover_pressed_color',b.get_theme_color('font_pressed_color'))
		choices[field].append(b)

func _focus_button(line: int,index: int):
	row = line
	column = index
	var button = rows[row][column]
	cursor_frame.position = button.position-Vector2(3,3)
	cursor_frame.size = button.size+Vector2(6,6)

func navigate(code: int):
	match code:
		KEY_ESCAPE: hide()
		KEY_UP,KEY_DOWN:
			var line = posmod(row+(-1 if code == KEY_UP else 1),rows.size())
			_focus_button(line,mini(column,rows[line].size()-1))
			sounds.play('tick')
		KEY_LEFT,KEY_RIGHT:
			_focus_button(row,posmod(column+(-1 if code == KEY_LEFT else 1),rows[row].size()))
			sounds.play('tick')
		KEY_ENTER:
			var selected = rows[row][column]
			if selected == pause_button: selected.button_pressed = not selected.button_pressed
			selected.pressed.emit()

func open(recipes: Array):
	original = recipes.duplicate(true)
	drafts = original.duplicate(true)
	person = 0
	direction = 0
	motion = 0
	phase = 0
	if is_node_ready():
		if pause_button: pause_button.button_pressed = false
		_select(person)
		_focus_button(0,0)
	show()
	sounds.play('open')
	hidden.connect(_cancel,CONNECT_ONE_SHOT)

func _cancel():
	sounds.play('cancel')

func _select(index: int):
	if person != index: sounds.play('page')
	person = index
	for i in people.size(): people[i].set_pressed_no_signal(i == person)
	for field in choices:
		for i in choices[field].size():
			var selected = i == drafts[person][field]
			choices[field][i].set_pressed_no_signal(selected)
			if field in catalog.PALETTE: choices[field][i].text = '●' if selected else ''
	pixels = Animals.new(drafts[person]) if catalog == Animals else Pixels.new(drafts[person])
	if catalog == Animals:
		preview.scale = Vector2.ONE * pixels.preview_scale()
		preview.position = Vector2(300,468)-preview.size*preview.scale*Vector2(.5,1)
	_play(motion)
	queue_redraw()

func _choose(field: String, index: int):
	if drafts[person][field] != index: sounds.play('cloth')
	drafts[person][field] = index
	_select(person)

func _shuffle():
	var changed = false
	for field in catalog.FIELDS:
		var value = randi_range(0,catalog.FIELDS[field].size()-1)
		if drafts[person][field] != value: changed = true
		drafts[person][field] = value
	if changed: sounds.play('cloth')
	_select(person)

func _reset():
	if drafts[person] == original[person]: return
	sounds.play('cancel')
	drafts[person] = original[person].duplicate(true)
	_select(person)

func _apply():
	hidden.disconnect(_cancel)
	sounds.play('select')
	applied.emit(drafts)
	hide()

func _rotate(delta: int):
	sounds.play('tick')
	direction = posmod(direction+delta,DIRECTIONS.size())
	_show_frame()
	queue_redraw()

func _play(index: int):
	if motion != index: sounds.play('select')
	motion = index
	phase = 0
	for i in motions.size(): motions[i].set_pressed_no_signal(i == motion)
	_show_frame()
	_sync_timer()

func _pause():
	sounds.play('select')
	_sync_timer()

func _step():
	sounds.play('tick')
	pause_button.button_pressed = true
	_sync_timer()
	_advance()

func _sync_timer():
	if pause_button:
		pause_button.text = '继续' if pause_button.button_pressed else '暂停'
		if is_visible_in_tree() and not pause_button.button_pressed:
			timer.start(pixels.interval(ACTIONS[motion]))
		else: timer.stop()
	elif is_visible_in_tree() and motion != 0:
		match ACTIONS[motion]:
			'walk': timer.start(0.12)
			'run': timer.start(0.075)
			_: timer.start(0.20)
	else:
		timer.stop()

func _advance():
	phase = (phase+1)%(8 if catalog == Animals or Pixels.GAITS.has(ACTIONS[motion]) else 4)
	_show_frame()

func _show_frame():
	preview.flip_h = direction == 3
	var facing = 2 if direction%2 else direction/2
	preview.texture = pixels.frame(facing,phase,ACTIONS[motion])

func _text(x: int, y: int, value: String, px: int, color: Color):
	draw_string(get_theme_default_font(),Vector2(x,y),value,HORIZONTAL_ALIGNMENT_LEFT,-1,px,color)

func _draw():
	if drafts.is_empty(): return
	Paper.page(self,Rect2(28,18,1224,684))
	draw_line(Vector2(545,52),Vector2(545,590),Paper.TAN,2)
	for y in range(75,590,72):
		draw_circle(Vector2(545,y),6,Paper.TAN)
		draw_circle(Vector2(545,y),4,Paper.INK)
	draw_rect(Rect2(76,55,42,42),Paper.RUST)
	draw_rect(Rect2(79,58,36,36),Paper.SHEET,false,1)
	_text(85,85,'绘',24,Paper.SHEET)
	_text(132,85,category+'造型手帐',26,Paper.INK)
	_text(394,83,'试绘  ·  '+subjects[person],18,Paper.PINE)
	_draw_landscape()
	_text(282,508,DIRECTIONS[direction],18,Paper.PINE)
	var y = 142
	for field in catalog.FIELDS:
		var dye = field in catalog.PALETTE
		draw_rect(Rect2(567,y-17,5,17),Paper.GOLD if dye else Paper.SAGE)
		_text(584,y,catalog.LABELS[field],17,Paper.INK)
		if dye:
			_text(1098,y,catalog.FIELDS[field][drafts[person][field]],17,Paper.PINE)
		y += spacing
	draw_line(Vector2(76,606),Vector2(1206,606),Paper.TAN,2)
	_text(564,652,'方向键选择   A 确认   B 返回' if gamepad else '方向键选择   Enter 确认   Esc 返回',16,Paper.PINE)

func _draw_landscape():
	draw_style_box(photo,Rect2(76,118,448,358))
	draw_circle(Vector2(445,186),32,Paper.GOLD)
	draw_line(Vector2(113,194),Vector2(216,194),Paper.SHEET,4)
	draw_line(Vector2(148,185),Vector2(198,185),Paper.SHEET,3)
	draw_line(Vector2(411,207),Vector2(489,207),Paper.SHEET,4)
	draw_colored_polygon(PackedVector2Array([Vector2(78,344),Vector2(170,252),Vector2(337,362),Vector2(430,283),Vector2(522,339),Vector2(522,432),Vector2(78,432)]),Paper.SHEET.lerp(Paper.BLUE,.46))
	draw_colored_polygon(PackedVector2Array([Vector2(78,329),Vector2(203,384),Vector2(409,371),Vector2(522,315),Vector2(522,473),Vector2(78,473)]),Paper.SAGE)
	draw_rect(Rect2(78,425,444,48),Paper.TAN)
	draw_line(Vector2(78,425),Vector2(522,425),Paper.PINE)
	draw_rect(Rect2(203,458,194,9),Color(Paper.INK,.17))
