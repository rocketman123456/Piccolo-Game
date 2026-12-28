extends Control

signal equipped
signal changed
signal more_requested
const Bag = preload('res://bag.gd')
const Icons = preload('res://item_icons.gd')
const Cabin = preload('res://cabin.gd')
const INK = Color('242435')
const PAPER = Color('ffe3ac')
const MINT = Color('a6e4cb')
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
var toggle: Button
var use: Button
var transfer: Button
var amount = HSlider.new()
var all: Button
var sale: Button
var category: Button
var sort_by: Button
var organize: Button
var lock: Button
var split: Button
var move_button: Button
var previous: Button
var next: Button
var quick = []
var context = PanelContainer.new()
var context_actions = VBoxContainer.new()

func button(label: String,x: int,y: int,w: int,callback: Callable) -> Button:
	var b = Button.new()
	b.text = label
	b.position = Vector2(x,y)
	b.size = Vector2(w,37)
	b.focus_mode = FOCUS_NONE
	b.mouse_default_cursor_shape = CURSOR_POINTING_HAND
	b.add_theme_font_size_override('font_size',16)
	b.pressed.connect(callback)
	add_child(b)
	return b

func _ready():
	texture_filter = TEXTURE_FILTER_NEAREST
	previous = button('上页',416,67,87,key.bind(KEY_Q))
	next = button('下页',509,67,87,key.bind(KEY_E))
	category = button('',602,67,128,key.bind(KEY_C))
	sort_by = button('',736,67,131,key.bind(KEY_O))
	organize = button('整理',873,67,90,sort_slots)
	toggle = button('切换栏',969,67,110,key.bind(KEY_T))
	button('关闭',1085,67,105,_close)
	use = button('手持',86,531,152,key.bind(KEY_F))
	lock = button('',245,531,152,key.bind(KEY_L))
	split = button('',404,531,126,key.bind(KEY_S))
	amount.position = Vector2(541,537)
	amount.size = Vector2(176,28)
	amount.min_value = 1
	amount.step = 1
	amount.focus_mode = FOCUS_NONE
	amount.value_changed.connect(_amount_changed)
	add_child(amount)
	transfer = button('',732,531,135,move_amount)
	all = button('',875,531,115,key.bind(KEY_X))
	move_button = button('移动 / 换位',1000,531,190,key.bind(KEY_M))
	quick = [button('存入已有同类',86,578,168,key.bind(KEY_G)),button('存入建材',261,578,135,key.bind(KEY_B)),button('存入作物',403,578,135,key.bind(KEY_H))]
	button('更多操作',550,578,180,_more)
	sale = button('',940,578,250,confirm_sale)
	add_child(context)
	context.add_child(context_actions)
	context.hide()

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
	if transfer.disabled: return
	_transfer(box(cursor),address(cursor),int(amount.value))
	refresh()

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
		context.hide()
		if code == KEY_ESCAPE: return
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
		b.pressed.connect(key.bind(code))
		context_actions.add_child(b)
	context.position = pointer.min(Vector2(1090,680-actions.size()*41))
	context.reset_size()
	context.show()

func _gui_input(event: InputEvent):
	if not event is InputEventMouse: return
	pointer = event.position
	hovered = -1
	for i in (PAGE*2 if chest else PAGE):
		if slot_rect(i).has_point(pointer):
			hovered = i
			break
	if event is InputEventMouseButton:
		if event.pressed: context.hide()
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

func text_at(pos: Vector2,value: String,size_px=16,color=PAPER):
	draw_string(get_theme_default_font(),pos,value,HORIZONTAL_ALIGNMENT_LEFT,-1,size_px,color)

func detail() -> String:
	var id = item_at(cursor)
	if id < 0: return '空格' if address(cursor) >= 0 else '当前页没有更多物品'
	if editing:
		var kind = id-Bag.BOARD
		var piece = cabin.preview(kind)
		var size_cells = piece.rect.size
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
	var bg = '594438' if i >= PAGE else ('44515d' if belt else '363746')
	draw_rect(rect,Color('526573') if hovered == i else Color(bg))
	if id == bag.selected and i < PAGE and slot == bag.find_slot(id): draw_rect(Rect2(p,Vector2(rect.size.x,4)),MINT)
	if i == cursor or (moving >= 0 and slot == moving and box(i) == source_box): draw_rect(rect,PAPER if i == cursor else MINT,false,3)
	if id < 0: return
	Icons.draw(self,p+Vector2(11 if chest else 28,5),id)
	draw_string(get_theme_default_font(),p+Vector2(0,63),Bag.NAMES[id],HORIZONTAL_ALIGNMENT_CENTER,rect.size.x,13 if chest else 15,PAPER)
	if editing:
		text_at(p+Vector2(8,81),GROUPS[group(id)],13,MINT)
		return
	var s = stack_at(i)
	var label = '%d/%d' % [s.durability,Bag.USES] if id in Bag.TOOLS else '×%d' % s.count
	if s.quality: label += ' '+Bag.QUALITY[s.quality]
	text_at(p+Vector2(4,81),label,12,MINT)
	if s.locked: text_at(p+Vector2(rect.size.x-17,17),'锁',14,Color('ff997e'))

func _draw():
	if not bag: return
	toggle.text = '切换栏 Y' if gamepad else '切换栏'
	draw_rect(Rect2(0,0,1280,720),Color('12142599'))
	var panel = Rect2(54,44,1172,632)
	draw_rect(panel,INK)
	draw_rect(panel,Color('c59160'),false,2)
	text_at(Vector2(86,94),'北山  /  '+('建造目录' if editing else '随身背包'),23)
	text_at(Vector2(285,93),'¥ '+str(bag.coins),18,MINT)
	for side in (2 if chest else 1):
		var title = '首行收藏   /   构件' if editing else box(side*PAGE).title
		if not editing:
			var slots = box(side*PAGE).slots
			title += '   %d / %d 格' % [slots.size()-slots.count(-1),slots.size()]
		if editing:
			var stock = bag.available_stock()
			title += '   ·   木%d 石%d 玻璃%d' % [stock.x,stock.y,stock.z]
		title += '   ·   %d / %d 页' % [pages[side]+1,page_count(side)]
		text_at(Vector2((84+576*side) if chest else 220,138),title,18,MINT if cursor/PAGE == side else PAPER)
	for i in (PAGE*2 if chest else PAGE): draw_slot(i)
	text_at(Vector2(86,468),detail(),16)
	var help = '背包满时可前往储物箱寄存或扩容。'
	if chest: help = '用滑条选择数量，也可整组存取。'
	if shipping: help = '仅出售未锁定的农产品和食品，关闭不会出售。'
	if editing: help = '将构件移到第一行即可收藏。'
	if moving >= 0: help = '选择目标格后完成换位，也可切栏或翻页。'
	elif not lock.disabled and stack_at(cursor).locked: help = LOCK_RULE
	elif gamepad:
		if not split.disabled: help += '  Start → 拆分物品。'
	else:
		help += '  点击选格，右键查看操作，拖动换位。'
		if editing: help += '双击选用。'
		elif cursor >= PAGE: help += '双击整组取回。'
		else: help += '双击手持。'
	text_at(Vector2(86,503),feedback if feedback else help,16,MINT)
	var font = get_theme_default_font()
	var lines = font.get_string_size(guide,HORIZONTAL_ALIGNMENT_LEFT,-1,15).x > 1110
	draw_multiline_string(font,Vector2(86,637 if lines else 650),guide,HORIZONTAL_ALIGNMENT_LEFT,1110,15,2,PAPER,TextServer.BREAK_MANDATORY | TextServer.BREAK_WORD_BOUND | TextServer.BREAK_ADAPTIVE)
	if drag_origin >= 0 and drag_origin != hovered: Icons.draw(self,pointer-Vector2(20,20),item_at(drag_origin))
