extends Control

signal equipped
signal changed
signal more_requested
const Bag = preload('res://bag.gd')
const Icons = preload('res://item_icons.gd')
const Cabin = preload('res://cabin.gd')
const MountainLot = preload('res://mountain_lot.gd')
const Paper = preload('res://paper.gd')
const Bindings = preload('res://core/input/bindings.gd')
var context_index = 0
var slot_tile = Paper.box(Paper.SHEET,Paper.RULE)
var index_tab = Paper.box(Paper.SAGE,Paper.SAGE,5,0)
const PAGE = 24
const LOCK_RULE = '锁定本组：不能移动、拆分、出售或消耗；工具仍可手持使用，正常磨损。'
const SORT = ['类型','名称','品质','售价']
const GROUPS = ['全部','结构','门窗','起居','厨房','庭院','装饰']
const PURPOSE = ['房间基础','分隔空间','采光与通风','出入与题字','用餐','睡觉与恢复','遮蔽屋顶','连接楼层','落座','存放服饰','查阅图鉴','休息','查看预报','查看经营记录','烹饪','清洗','储藏食材','绿化','照明','隔断','休息','庭院绿化','庭院围栏','庭院照明']
var bag
var cabin
var sounds
var chest: Bag.Chest
var shipping = false
var gamepad = false
var editing = false
var feedback = ''
var guide = ''
var cursor = 0
var moving = -1
var source_box: Bag.Chest
var drag_origin = -1
var pointer = Vector2.ZERO
var hovered = -1
var sort_mode = 0
var filter = 0
var pages = [0,0]
var indices = [[],[]]
var catalog = []
@onready var toggle: Button = $Toggle
@onready var use: Button = $Use
@onready var transfer: Button = $Transfer
@onready var amount: HSlider = $Amount
@onready var all: Button = $All
@onready var sale: Button = $Sale
@onready var category: Button = $Category
@onready var sort_by: Button = $Sort
@onready var organize: Button = $Organize
@onready var lock: Button = $Lock
@onready var split: Button = $Split
@onready var move_button: Button = $Move
@onready var previous: Button = $Previous
@onready var next: Button = $Next
@onready var quick: Array[Button] = [$Existing,$Materials,$Crops]
@onready var context: PanelContainer = $Context
@onready var context_actions: VBoxContainer = $Context/Actions

func _ready():
	context.visibility_changed.connect(_context_visibility)
	$ContextBackdrop.gui_input.connect(_context_input)
	previous.pressed.connect(key.bind(KEY_Q))
	next.pressed.connect(key.bind(KEY_E))
	category.pressed.connect(key.bind(KEY_C))
	sort_by.pressed.connect(key.bind(KEY_O))
	organize.pressed.connect(sort_slots)
	toggle.pressed.connect(key.bind(KEY_T))
	$Close.pressed.connect(key.bind(KEY_ESCAPE))
	use.pressed.connect(key.bind(KEY_F))
	lock.pressed.connect(key.bind(KEY_L))
	split.pressed.connect(key.bind(KEY_S))
	amount.value_changed.connect(_amount_changed)
	transfer.pressed.connect(key.bind(KEY_ENTER))
	all.pressed.connect(key.bind(KEY_X))
	move_button.pressed.connect(key.bind(KEY_M))
	$Existing.pressed.connect(key.bind(KEY_G))
	$Materials.pressed.connect(key.bind(KEY_B))
	$Crops.pressed.connect(key.bind(KEY_H))
	$More.pressed.connect(_more)
	sale.pressed.connect(confirm_sale)

func show_pack(inventory,building: bool,container = null):
	bag = inventory
	editing = building
	chest = null if building else container
	shipping = chest == bag.shipping
	pages = [0,0]
	filter = 0
	moving = -1
	drag_origin = -1
	hovered = -1
	feedback = ''
	context.hide()
	show()
	focus_slot(bag.find_slot(bag.selected))

func focus_slot(slot: int):
	filter = 0
	slot = maxi(0,slot)
	if editing and slot >= 8:
		var index = bag.plans[slot]-Bag.BOARD
		pages[0] = index/16
		cursor = 8+index%16
	else:
		pages[0] = slot/PAGE
		cursor = slot%PAGE
	refresh()

func sort_label() -> String:
	return SORT[sort_mode]

func group(id: int) -> int:
	match id:
		Bag.BOARD,Bag.WALL,Bag.ROOF,Bag.STAIRS: return 1
		Bag.DOOR,Bag.WINDOW: return 2
		Bag.STOVE,Bag.SINK,Bag.FRIDGE: return 4
		Bag.BENCH,Bag.PLANTER,Bag.FENCE,Bag.LANTERN: return 5
		Bag.PLANT,Bag.LAMP,Bag.SCREEN: return 6
	return 3

func box(index: int) -> Bag.Chest:
	return chest if index >= PAGE else bag.carried

func page_count(side: int) -> int:
	var n = indices[side].size()
	return maxi(1,(n+15)/16 if editing else (n+PAGE-1)/PAGE)

func rebuild():
	for side in (2 if chest else 1):
		var ids = chest.slots if side else bag.slots
		var visible_slots = indices[side]
		visible_slots.clear()
		# The eight favorite slots can move independently of catalog order.
		if editing:
			catalog.resize(ids.size())
			for i in ids.size(): catalog[ids[i]-Bag.BOARD] = i
		for i in ids.size():
			if editing:
				if not filter or group(Bag.BOARD+i) == filter: visible_slots.append(catalog[i])
			elif not filter or (ids[i] >= 0 and Bag.Chest.category(ids[i]) == filter): visible_slots.append(i)
		pages[side] = mini(pages[side],page_count(side)-1)

func address(index: int) -> int:
	if index < 0 or (index >= PAGE and not chest): return -1
	if editing and index < 8: return index
	var side = index/PAGE
	var offset = pages[side]*16+index-8 if editing else pages[side]*PAGE+index%PAGE
	return indices[side][offset] if offset < indices[side].size() else -1

func item_at(index: int) -> int:
	var i = address(index)
	if i < 0: return -1
	return bag.plans[i] if editing else box(index).slots[i]

func stack_at(index: int):
	var i = address(index)
	return box(index).stacks[i] if not editing and i >= 0 else null

func _more():
	context.hide()
	more_requested.emit()

func _close():
	sounds.play('close')
	hide()

func _amount_changed(value: float):
	feedback = ''
	sounds.play('tick')
	update_amount(value)
	queue_redraw()

func adjustable() -> bool:
	return amount.editable and amount.max_value > 1

func update_amount(value: float):
	context.hide()
	transfer.text = ('取回' if cursor >= PAGE else '放入')+' × '+str(int(value))
	split.text = '拆出 × %d' % int(value)
	split.disabled = not amount.editable or (chest != null and value >= amount.max_value)
	changed.emit()

func refresh():
	rebuild()
	var id = item_at(cursor)
	var s = stack_at(cursor)
	var inside = cursor >= PAGE
	var busy = moving >= 0
	var n = s.count if s else 0
	use.disabled = inside or id < 0 or busy
	use.text = '选用构件' if editing else '手持'
	for control in [lock,split,sort_by]: control.visible = not editing
	lock.disabled = busy or not s
	lock.text = '解锁' if s and s.locked else '锁定'
	amount.set_value_no_signal(1)
	move_button.disabled = not busy and (id < 0 or (s and s.locked))
	move_button.text = '完成换位' if busy else '移动 / 换位'
	$Close.text = '取消换位' if busy else '关闭'
	amount.max_value = maxi(n if chest else n-1,1)
	amount.visible = not busy and s != null and not s.locked and (n > 1 or chest != null)
	amount.editable = amount.visible
	transfer.disabled = not chest or not amount.editable
	all.disabled = transfer.disabled
	all.text = '全部取回' if inside else '全部放入'
	for b in [transfer,all,toggle]: b.visible = chest != null
	for b in quick:
		b.visible = chest != null
		b.disabled = busy
	sale.visible = shipping
	if shipping:
		var total = bag.sale_total()
		sale.text = '确认出售   ¥ %d' % total
		sale.disabled = busy or total == 0
	category.text = '分类 · '+(GROUPS if editing else Bag.TYPES)[filter]
	sort_by.text = '按'+sort_label()
	organize.text = '重置收藏' if editing else '整理'
	for b in [category,sort_by,organize]: b.disabled = busy
	previous.disabled = page_count(cursor/PAGE) < 2
	next.disabled = previous.disabled
	update_amount(1)
	queue_redraw()

func confirm_sale():
	if not shipping or sale.disabled: return
	feedback = bag.sell()
	sounds.play('coin')
	refresh()

func sort_slots():
	if moving >= 0: return
	context.hide()
	if cursor >= PAGE: chest.sort_slots(sort_mode)
	else: bag.sort_slots(sort_mode)
	sounds.play('page')
	feedback = '已恢复构件顺序' if editing else '已按'+sort_label()+'整理，锁定物品保留原位'
	refresh()

func _transfer(origin: Bag.Chest,i: int,quantity: int,destination = -1):
	if not chest or i < 0: return
	var id = origin.slots[i]
	var before = chest.counts[id] if id >= 0 else 0
	feedback = bag.move_items(chest,id,origin == chest,quantity,destination,i)
	sounds.play('transfer' if id >= 0 and before != chest.counts[id] else 'error')

func move_amount():
	if not transfer.disabled: key(KEY_ENTER)

func swap_slots(a: int,b: int):
	if editing:
		var id = bag.plans[a]
		bag.plans[a] = bag.plans[b]
		bag.plans[b] = id
		feedback = '已更新收藏'
	else:
		source_box = box(a)
		moving = address(a)
		finish_move(b)
	refresh()

func finish_move(b: int):
	var dest = address(b)
	if dest < 0 or moving < 0: feedback = '请选择有效的目标格'
	elif editing:
		if b >= 8 and moving >= 8: feedback = '请将构件移到第一行的收藏格'
		else: swap_slots(moving,dest)
	elif source_box == box(b):
		feedback = source_box.swap(moving,dest)
		bag.sync()
	else: _transfer(source_box,moving,-1,dest)
	cursor = b
	moving = -1

func switch_side():
	if not chest: return
	var id = item_at(cursor)
	var side = 1-cursor/PAGE
	var match_slot = box(side*PAGE).slots.find(id) if id >= 0 else -1
	var index = indices[side].find(match_slot)
	if index >= 0: pages[side] = index/PAGE
	cursor = side*PAGE+(index%PAGE if index >= 0 else cursor%PAGE)

func key(code: int):
	if context.visible:
		match code:
			KEY_UP,KEY_DOWN:
				_select_context(-1 if code == KEY_UP else 1)
				return
			KEY_ENTER,KEY_F,KEY_KP_ENTER:
				context_actions.get_child(context_index).pressed.emit()
				return
		context.hide()
		if code == KEY_ESCAPE:
			sounds.play('cancel')
			queue_redraw()
			return
	var old = cursor
	var id = item_at(cursor)
	var side = cursor/PAGE
	var page = side*PAGE
	var i = address(cursor)
	var s = stack_at(cursor)
	var origin = box(cursor)
	feedback = ''
	drag_origin = -1
	match code:
		KEY_ESCAPE,KEY_I:
			if moving >= 0:
				moving = -1
				sounds.play('cancel')
			else: _close()
		KEY_UP: cursor = page+posmod(cursor-8,PAGE)
		KEY_DOWN: cursor = page+(cursor+8)%PAGE
		KEY_LEFT: cursor = page+posmod(cursor-1,PAGE)
		KEY_RIGHT: cursor = page+(cursor+1)%PAGE
		KEY_Q,KEY_E:
			pages[side] = posmod(pages[side]+(1 if code == KEY_E else -1),page_count(side))
			cursor = page+(8 if editing else 0)
		KEY_T: switch_side()
		KEY_BRACKETLEFT,KEY_BRACKETRIGHT,KEY_PAGEUP,KEY_PAGEDOWN:
			if adjustable():
				match code:
					KEY_BRACKETLEFT: amount.value -= 1
					KEY_BRACKETRIGHT: amount.value += 1
					KEY_PAGEUP: amount.value += 10
					KEY_PAGEDOWN: amount.value -= 10
			return
		KEY_M:
			if moving >= 0: finish_move(cursor)
			elif id >= 0 and (not s or not s.locked):
				moving = i
				source_box = origin
				sounds.play('select')
			else: feedback = '请选择未锁定物品'
		KEY_1,KEY_2,KEY_3,KEY_4,KEY_5,KEY_6,KEY_7,KEY_8:
			filter = 0
			pages[0] = 0
			cursor = code-KEY_1
		_:
			if moving >= 0: return
			match code:
				KEY_F,KEY_ENTER,KEY_KP_ENTER:
					if chest and code != KEY_F: _transfer(origin,i,int(amount.value))
					elif page: _transfer(origin,i,-1)
					elif not use.disabled:
						bag.equip(i)
						equipped.emit()
						hide()
				KEY_X,KEY_Z: _transfer(origin,i,1 if code == KEY_Z else -1)
				KEY_C:
					filter = (filter+1)%(GROUPS.size() if editing else Bag.TYPES.size())
					pages = [0,0]
					cursor = page+(8 if editing else 0)
				KEY_O:
					if not editing: sort_mode = (sort_mode+1)%SORT.size()
				KEY_L:
					if s:
						s.locked = not s.locked
						feedback = LOCK_RULE if s.locked else '已解锁'
				KEY_S:
					if not s: return
					feedback = origin.split(i,int(amount.value))
					if split.disabled:
						queue_redraw()
						return
				KEY_G,KEY_B,KEY_H:
					if chest: feedback = bag.deposit(chest,code)
				_: return
	if cursor != old: sounds.play('page' if code == KEY_T else 'tick')
	refresh()

func slot_rect(i: int) -> Rect2:
	if not chest: return Rect2(220+i%8*106,155+i/8*96,98,90)
	var x = 84 if i < PAGE else 660
	return Rect2(x+i%8*68,155+(i%PAGE)/8*96,63,90)

func _context_visibility():
	$ContextBackdrop.visible = context.is_visible_in_tree()
	queue_redraw()

func _context_input(event: InputEvent):
	if event is InputEventMouseButton and event.pressed:
		if event.button_index in [MOUSE_BUTTON_WHEEL_UP,MOUSE_BUTTON_WHEEL_DOWN]:
			_select_context(1 if event.button_index == MOUSE_BUTTON_WHEEL_DOWN else -1)
		else: key(KEY_ESCAPE)

func _select_context(delta: int):
	var old = context_actions.get_child(context_index)
	old.remove_theme_stylebox_override('normal')
	old.remove_theme_stylebox_override('hover')
	context_index = posmod(context_index+delta,context_actions.get_child_count())
	var selected = context_actions.get_child(context_index)
	var style = get_theme_stylebox('selected','Button')
	selected.add_theme_stylebox_override('normal',style)
	selected.add_theme_stylebox_override('hover',style)
	if delta: sounds.play('tick')

func _context_command(code: int):
	context.hide()
	key(code)

func popup_actions():
	for b in context_actions.get_children():
		context_actions.remove_child(b)
		b.queue_free()
	var actions = {}
	if not move_button.disabled: actions[KEY_M] = '移动 / 合并'
	if not use.disabled: actions[KEY_F] = use.text
	if not split.disabled: actions[KEY_S] = split.text
	if not lock.disabled: actions[KEY_L] = lock.text
	if not transfer.disabled:
		actions[KEY_ENTER] = transfer.text
		actions[KEY_X] = all.text
		actions[KEY_Z] = '取回一个' if cursor >= PAGE else '放入一个'
	if actions.is_empty(): return
	for code in actions:
		var b = Button.new()
		b.focus_mode = FOCUS_NONE
		b.text = actions[code]
		b.mouse_default_cursor_shape = CURSOR_POINTING_HAND
		b.custom_minimum_size = Vector2(156,36)
		b.pressed.connect(_context_command.bind(code))
		context_actions.add_child(b)
	context_index = 0
	_select_context(0)
	context.show()
	context.reset_size()
	context.position = pointer.min(size-context.size-Vector2(12,12))

func _gui_input(event: InputEvent):
	if not event is InputEventMouse: return
	pointer = event.position
	hovered = -1
	for i in (PAGE*2 if chest else PAGE):
		if slot_rect(i).has_point(pointer):
			hovered = i
			break
	if event is InputEventMouseButton:
		if event.pressed and hovered >= 0 and event.button_index in [MOUSE_BUTTON_LEFT,MOUSE_BUTTON_RIGHT]:
			if moving >= 0:
				finish_move(hovered)
				refresh()
				return
			if cursor != hovered:
				cursor = hovered
				sounds.play('tick')
				refresh()
			feedback = ''
			if event.button_index == MOUSE_BUTTON_RIGHT: popup_actions()
			elif event.double_click: key(KEY_F)
			elif not move_button.disabled: drag_origin = cursor
		elif not event.pressed and event.button_index == MOUSE_BUTTON_LEFT:
			if drag_origin >= 0 and hovered >= 0 and drag_origin != hovered:
				source_box = box(drag_origin)
				moving = address(drag_origin)
				finish_move(hovered)
				refresh()
			drag_origin = -1
	queue_redraw()

func text_at(pos: Vector2,value: String,size_px=16,color=Paper.INK):
	draw_string(get_theme_default_font(),pos,value,HORIZONTAL_ALIGNMENT_LEFT,1200-pos.x,size_px,color)

func detail() -> String:
	var id = item_at(cursor)
	if id < 0: return '空格' if address(cursor) >= 0 else '当前页没有更多物品'
	if editing:
		var kind = id-Bag.BOARD
		var piece = cabin.preview(kind)
		var size_cells = piece.rect.size
		if cabin is MountainLot:
			var quote = cabin.quote_piece(piece)
			var part = cabin.part_id(piece)
			var supply = cabin.part_summary(piece) if part else ''
			return '%s · %d×%d 格   %s%s   %s' % [Bag.NAMES[id],size_cells.x,size_cells.y,supply,cabin.estimate(quote),quote.error]
		if kind == Cabin.WALL and piece.finish >= Cabin.PANEL_START and piece.finish < Cabin.PANEL_START+Bag.PANELS.size():
			var i = piece.finish-Cabin.PANEL_START
			var n = piece.rect.get_area()
			return '%s · %d 格   %s×%d   可建 %d   ·   切换材质可改用现场施工' % [Cabin.FINISHES[kind][piece.finish],n,Bag.NAMES[Bag.PANELS[i]],n,bag.available_panel(i)/n]
		var cost = cabin.price(piece)
		var resources = bag.available_stock()
		var count = 2147483647
		for i in 3:
			if cost[i]: count = mini(count,resources[i]/cost[i])
		var finishes = ''
		if kind in Cabin.FINISHES: finishes = '   ·   '+' / '.join(Cabin.FINISHES[kind])
		if id == Bag.DOOR and 'torii' not in bag.unlocked: finishes += '（鸟居未解锁）'
		if id == Bag.LANTERN and 'lantern' not in bag.unlocked: finishes += '（朱提灯未解锁）'
		return '%s · %s   %d×%d 格   木%d 石%d 玻璃%d   可建 %s%s' % [Bag.NAMES[id],PURPOSE[kind],size_cells.x,size_cells.y,cost.x,cost.y,cost.z,'∞' if count == 2147483647 else str(count),finishes]
	var s = stack_at(cursor)
	var description = Bag.NAMES[id]+'   ·   '+Bag.TYPES[Bag.Chest.category(id)]+'   ·   '+Bag.QUALITY[s.quality]
	if id in Bag.TOOLS: description += '   耐久 %d / %d   升级 +%d' % [s.durability,Bag.USES,bag.tool_level[id]]
	else: description += '   本组 %d / %d' % [s.count,Bag.Chest.limit(id)]
	description += '   随身 %d' % bag.carried.counts[id]
	if chest: description += '   箱内 %d' % chest.counts[id]
	if id in Bag.PRICES: description += '   单价 ¥%d' % Bag.Chest.price(id,s.quality)
	if s.locked: description += '   已锁定'
	return description

func draw_slot(i: int):
	var rect = slot_rect(i)
	var p = rect.position
	var id = item_at(i)
	var slot = address(i)
	var belt = i < PAGE and slot >= 0 and slot < 8 and (i < 8 or not editing)
	var origin = moving >= 0 and slot == moving and box(i) == source_box
	var fill = Paper.SHEET.lerp(Paper.TAN,.45) if i >= PAGE else Paper.SHEET
	if belt: fill = Paper.SHEET.lerp(Paper.SAGE,.36)
	if hovered == i: fill = Paper.SAGE
	if i == cursor: fill = Paper.SHEET.lerp(Paper.GOLD,.78)
	slot_tile.bg_color = fill
	slot_tile.border_color = Paper.RUST if i == cursor else (Paper.PINE if origin else Paper.RULE)
	slot_tile.set_border_width_all(3 if i == cursor or origin else 1)
	draw_style_box(slot_tile,rect)
	if i == cursor: draw_rect(Rect2(p+Vector2(1,1),Vector2(4,rect.size.y-2)),Paper.RUST)
	if id < 0: return
	if id == bag.selected and i < PAGE and slot == bag.find_slot(id):
		draw_rect(Rect2(p+Vector2(7,0),Vector2(rect.size.x-14,5)),Paper.PINE)
	Icons.draw(self,p+Vector2(roundf((rect.size.x-42)/2),6),id)
	var font = get_theme_default_font()
	draw_string(font,p+Vector2(0,63),Bag.NAMES[id],HORIZONTAL_ALIGNMENT_CENTER,rect.size.x,14 if chest else 16,Paper.INK)
	var label: String
	if editing:
		label = GROUPS[group(id)]
	else:
		var s = stack_at(i)
		label = '%d/%d' % [s.durability,Bag.USES] if id in Bag.TOOLS else '×%d' % s.count
		if s.quality: label += ' '+Bag.QUALITY[s.quality]
		if s.locked:
			var corner = p+Vector2(rect.size.x-22,4)
			draw_rect(Rect2(corner,Vector2(18,18)),Paper.RUST)
			text_at(corner+Vector2(2,14),'锁',14,Paper.SHEET)
	draw_string(font,p+Vector2(0,81),label,HORIZONTAL_ALIGNMENT_CENTER,rect.size.x,12 if chest else 14,Paper.PINE)

func _draw():
	if not bag: return
	toggle.text = '切换栏 '+Bindings.label(&'inventory',true) if gamepad else '切换栏'
	Paper.page(self,Rect2(36,36,1208,648))
	Paper.stamp(self,Vector2(85,66),'图' if editing else '物')
	text_at(Vector2(136,94),'建造目录' if editing else '随身背包',25,Paper.PINE)
	draw_string(get_theme_default_font(),Vector2(249,93),'¥ '+str(bag.coins),HORIZONTAL_ALIGNMENT_LEFT,156,18,Paper.RUST)
	for side in (2 if chest else 1):
		var title = '首行收藏   /   构件' if editing else box(side*PAGE).title
		if not editing:
			var slots = box(side*PAGE).slots
			title += '   %d / %d 格' % [slots.size()-slots.count(-1),slots.size()]
		if editing:
			var stock = cabin.available_stock()
			title += '   ·   木%d 石%d 玻璃%d' % [stock.x,stock.y,stock.z]
		title += '   ·   %d / %d 页' % [pages[side]+1,page_count(side)]
		var x = (84+576*side) if chest else 220
		var active = cursor/PAGE == side
		index_tab.bg_color = Paper.PINE if active else Paper.TAN
		draw_style_box(index_tab,Rect2(x,116,539 if chest else 840,31))
		text_at(Vector2(x+14,138),title,18,Paper.SHEET if active else Paper.INK)
	for i in (PAGE*2 if chest else PAGE): draw_slot(i)
	draw_rect(Rect2(84,446,1115,34),Paper.SHEET.lerp(Paper.TAN,.65))
	draw_rect(Rect2(84,446,5,34),Paper.RUST)
	text_at(Vector2(99,469),detail(),17)
	var help = '背包满时可前往储物箱寄存或扩容。'
	if chest: help = '用滑条选择数量，也可整组存取。'
	if shipping: help = '仅出售未锁定的农产品和食品，关闭不会出售。'
	if editing: help = '将构件移到第一行即可收藏。'
	if moving >= 0:
		help = '选择目标格后确认换位。' if chest else '选择目标格后确认换位，可跨页移动。'
		if editing: help = '选择首行收藏格，再确认换位。'
	elif not lock.disabled and stack_at(cursor).locked: help = LOCK_RULE
	elif gamepad:
		if not split.disabled: help += '  %s → 拆分物品。' % Bindings.label(&'notebook',true)
	else:
		help += '  点击选格，右键查看操作，拖动换位。'
		if editing: help += '双击选用。'
		elif cursor >= PAGE: help += '双击整组取回。'
		else: help += '双击手持。'
	text_at(Vector2(87,507),feedback if feedback else help,17,Paper.RUST if feedback else Paper.PINE)
	draw_line(Vector2(85,519),Vector2(1199,519),Paper.RULE)
	var font = get_theme_default_font()
	var hints = guide
	if context.visible:
		var accept = Bindings.label(&'interact' if gamepad else &'confirm',gamepad)
		hints = '上下选择      %s 确认      %s 返回背包' % [accept,Bindings.label(&'cancel',gamepad)]
	var lines = font.get_string_size(hints,HORIZONTAL_ALIGNMENT_LEFT,-1,17).x > 1084
	index_tab.bg_color = Paper.PINE
	draw_style_box(index_tab,Rect2(84,622,1115,46))
	draw_multiline_string(font,Vector2(99,640 if lines else 651),hints,HORIZONTAL_ALIGNMENT_CENTER,1084,17,2,Paper.SHEET,TextServer.BREAK_MANDATORY | TextServer.BREAK_WORD_BOUND | TextServer.BREAK_ADAPTIVE)
	if drag_origin >= 0 and drag_origin != hovered: Icons.draw(self,pointer-Vector2(20,20),item_at(drag_origin))
