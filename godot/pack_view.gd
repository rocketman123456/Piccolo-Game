extends Control

const Bag = preload('res://bag.gd')
const Icons = preload('res://item_icons.gd')
const Cabin = preload('res://cabin.gd')
const INK = Color('242435')
const PAPER = Color('ffe3ac')
const MINT = Color('a6e4cb')
var bag
var sounds
var cursor = 0
var moving = -1
var chest: Bag.Chest
var shipping = false
var gamepad = false
var sale: Button
var refill: Button
const PAGE = 24
var feedback = ''
var editing = false
signal equipped
signal changed
var guide = ''
const INFO = ['翻松空田，准备播种','浇灌种子和幼苗','在翻好的田里播种白萝卜','在翻好的田里播种胡萝卜','在东南木堆采集木料','在东南石堆采集石料','搭建木墙和家具','收获蔬菜或拾取玻璃','用于地板、墙和家具','用于墙基、楼梯和瓦顶','用于格窗和推门','在田北卖货箱出售','在田北卖货箱出售']
var drag_origin = -1
var pointer = Vector2.ZERO
var hovered = -1
var toggle: Button
var use: Button
var repair: Button
var transfer: Button
var amount = HSlider.new()
var all: Button

func button(label: String,x: int,y: int,w: int,callback: Callable) -> Button:
	var b = Button.new()
	b.text = label
	b.position = Vector2(x,y)
	b.size = Vector2(w,42)
	b.focus_mode = FOCUS_NONE
	b.add_theme_font_size_override('font_size',17)
	b.pressed.connect(callback)
	add_child(b)
	return b

func _ready():
	texture_filter = TEXTURE_FILTER_NEAREST
	toggle = button('切换栏  T',782,80,116,key.bind(KEY_T))
	button('整理当前栏',910,80,126,sort_slots)
	button('关闭',1048,80,86,_close)
	use = button('手持',86,548,110,key.bind(KEY_F))
	repair = button('修理',206,548,90,key.bind(KEY_R))
	amount.position = Vector2(314,555)
	amount.size = Vector2(175,28)
	amount.min_value = 1
	amount.step = 1
	amount.focus_mode = FOCUS_NONE
	amount.value_changed.connect(_amount_changed)
	add_child(amount)
	transfer = button('',505,548,143,move_amount)
	all = button('',659,548,118,key.bind(KEY_X))
	refill = button('免费补种',837,548,112,refill_seeds)
	sale = button('',961,548,228,confirm_sale)

func show_pack(inventory,building: bool,container = null):
	bag = inventory
	editing = building
	chest = container if container else bag.storage
	shipping = chest == bag.shipping
	cursor = bag.slots.find(bag.selected)
	moving = -1
	drag_origin = -1
	hovered = -1
	for control in [toggle,repair,transfer,amount,all]: control.visible = not editing
	refill.visible = shipping
	sale.visible = shipping
	use.text = '选用构件' if editing else '手持'
	use.position.x = 216 if editing else 86
	feedback = ''
	show()
	refresh()

func layout(index: int) -> Array:
	return chest.slots if index >= PAGE else bag.slots

func item_at(index: int) -> int:
	return layout(index)[index%PAGE]

func _close():
	sounds.play('close')
	hide()

func _amount_changed(value: float):
	sounds.play('tick')
	update_amount(value)

func update_amount(value: float):
	transfer.text = ('取回' if cursor >= PAGE else '放入')+'  ×  '+str(int(value))
	changed.emit()

func refresh():
	var id = item_at(cursor)
	var tool = id in Bag.TOOLS
	var inside = cursor >= PAGE
	var n = 0 if id < 0 or editing else (chest.counts[id] if inside else bag.items[id])
	use.disabled = inside or id < 0 or (not editing and not tool and n == 0)
	repair.disabled = inside or not tool or n == Bag.USES
	amount.set_value_no_signal(1)
	amount.max_value = maxi(n,1)
	update_amount(amount.value)
	amount.editable = not editing and not tool and n > 0
	transfer.disabled = not amount.editable
	all.disabled = not amount.editable
	all.text = '全部取回' if inside else '全部放入'
	if shipping:
		var total = bag.sale_total()
		sale.text = '确认出售   ¥ %d' % total
		sale.disabled = total == 0
	queue_redraw()

func confirm_sale():
	if not shipping or sale.disabled: return
	feedback = bag.sell()
	sounds.play('coin')
	moving = -1
	refresh()

func refill_seeds():
	var before = bag.items[Bag.RADISH_SEED]+bag.items[Bag.CARROT_SEED]
	feedback = bag.refill_seeds()
	sounds.play('gather' if bag.items[Bag.RADISH_SEED]+bag.items[Bag.CARROT_SEED] > before else 'error')
	refresh()

func sort_slots():
	var id = item_at(cursor)
	if cursor >= PAGE:
		chest.sort_slots()
		cursor = PAGE+chest.slots.find(id)
	else:
		bag.sort_slots()
		cursor = bag.slots.find(id)
	moving = -1
	sounds.play('page')
	feedback = '已整理箱内物品' if cursor >= PAGE else ('已恢复构件顺序' if editing else '已整理随身背包')
	refresh()

func _transfer(source: int, quantity: int, slot = -1):
	var id = item_at(source)
	var before = chest.counts[id] if id >= 0 and id < Bag.BOARD else -1
	feedback = bag.move_items(chest,id,source >= PAGE,quantity,slot)
	sounds.play('transfer' if before >= 0 and chest.counts[id] != before else 'error')

func move_amount():
	if transfer.disabled: return
	_transfer(cursor,int(amount.value))
	moving = -1
	refresh()

func swap_slots(a: int,b: int):
	var slots = layout(a)
	if (a >= PAGE) != (b >= PAGE):
		_transfer(a,-1,b%PAGE)
	elif item_at(a) != item_at(b):
		sounds.play('transfer')
		var id = item_at(a)
		slots[a%PAGE] = item_at(b)
		slots[b%PAGE] = id
	cursor = b
	moving = -1

func key(code: int):
	var previous = cursor
	var id = item_at(cursor)
	var page = PAGE if cursor >= PAGE else 0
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
		KEY_F,KEY_ENTER:
			if page: _transfer(cursor,-1)
			elif not use.disabled:
				bag.equip(cursor)
				equipped.emit()
				hide()
		KEY_R:
			if not repair.disabled:
				feedback = bag.repair(id)
				sounds.play('repair')
		KEY_T:
			if not editing:
				var dest = bag.slots if page else chest.slots
				var index = dest.find(id) if id >= 0 else -1
				cursor = PAGE-page+(index if index >= 0 else cursor%PAGE)
		KEY_X,KEY_Z:
			_transfer(cursor,1 if code == KEY_Z else -1)
			moving = -1
		KEY_M:
			if moving < 0:
				moving = cursor
				sounds.play('select')
			else:
				if moving == cursor: sounds.play('cancel')
				swap_slots(moving,cursor)
		_:
			if code >= KEY_1 and code <= KEY_8: cursor = code-KEY_1
	if cursor != previous: sounds.play('page' if code == KEY_T else 'tick')
	refresh()

func slot_rect(i: int) -> Rect2:
	if editing: return Rect2(220+i%8*106,164+i/8*104,98,96)
	var x = 84 if i < PAGE else 660
	return Rect2(x+i%8*68,184+(i%PAGE)/8*86,63,81)

func _gui_input(event: InputEvent):
	if not event is InputEventMouse: return
	pointer = event.position
	hovered = -1
	for i in (PAGE if editing else PAGE*2):
		if slot_rect(i).has_point(pointer):
			hovered = i
			break
	if event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT:
		if event.pressed and hovered >= 0:
			if not event.double_click and cursor != hovered: sounds.play('tick')
			cursor = hovered
			moving = -1
			feedback = ''
			refresh()
			if event.double_click: key(KEY_F)
			elif item_at(cursor) >= 0: drag_origin = cursor
		elif not event.pressed:
			if drag_origin >= 0 and hovered >= 0 and drag_origin != hovered: swap_slots(drag_origin,hovered)
			drag_origin = -1
			refresh()
	queue_redraw()

func text_at(pos: Vector2, value: String, size_px=16, color=PAPER):
	draw_string(get_theme_default_font(),pos,value,HORIZONTAL_ALIGNMENT_LEFT,-1,size_px,color)

func _draw():
	if not bag: return
	toggle.text = '切换栏  Y' if gamepad else '切换栏  T'
	draw_rect(Rect2(0,0,1280,720),Color('12142599'))
	var panel = Rect2(188,62,972,598) if editing else Rect2(54,62,1172,598)
	draw_rect(panel,INK)
	draw_rect(panel,Color('c59160'),false,2)
	text_at(Vector2(panel.position.x+30,113),'北山   /   '+('建造背包' if editing else ('卖货箱' if shipping else '储物箱')),24)
	text_at(Vector2(440,111),('建材 ∞    ·    ' if bag.unlimited else '')+'持有金  ¥ '+str(bag.coins),18,MINT)
	if not editing:
		text_at(Vector2(84,165),'随身背包',19,MINT if cursor < PAGE else PAPER)
		text_at(Vector2(660,165),'卖货箱' if shipping else '储物箱',19,MINT if cursor >= PAGE else PAPER)
		if shipping:
			text_at(Vector2(774,165),'白萝卜 × %d    胡萝卜 × %d    ·    待售 ¥ %d' % [chest.counts[Bag.RADISH],chest.counts[Bag.CARROT],bag.sale_total()],16)
	for i in (PAGE if editing else PAGE*2):
		var rect = slot_rect(i)
		var p = rect.position
		var id = item_at(i)
		var bg = '594438' if i >= PAGE else ('44515d' if i<8 else '363746')
		draw_rect(rect,Color('526573') if hovered == i else Color(bg))
		if id == bag.selected and i < PAGE: draw_rect(Rect2(p,Vector2(rect.size.x,4)),MINT)
		if i == cursor or i == moving: draw_rect(rect,PAPER if i == cursor else MINT,false,3)
		if i<8: text_at(p+Vector2(4,18),str(i+1),13,MINT)
		if id < 0: continue
		Icons.draw(self,p+(Vector2(30,14) if editing else Vector2(11,3)),id)
		text_at(p+(Vector2(8,70) if editing else Vector2(4,58)),Bag.NAMES[id],15 if editing else 13)
		if editing: continue
		var n = chest.counts[id] if i >= PAGE else bag.items[id]
		text_at(p+Vector2(5,75),str(n)+('/40' if id in Bag.TOOLS else ''),13,MINT if n else Color('ff997e'))
	var selected = item_at(cursor)
	var detail = '空格'
	if editing and selected >= 0:
		var kind = selected-Bag.BOARD
		var size = Cabin.SIZES[kind]
		var cost = Cabin.COST[kind]
		detail = '%s   ·   %d×%d 格   ·   木%d 石%d 玻璃%d' % [Bag.NAMES[selected],size.x,size.y,cost.x,cost.y,cost.z]
		if kind in Cabin.FINISHES: detail += '   ·   '+' / '.join(Cabin.FINISHES[kind])
		else: detail += '   ·   双击选用，拖到第一行可加入快捷栏'
	elif selected >= 0:
		detail = Bag.NAMES[selected]+'   ·   '+INFO[selected]+'      '
		if selected in Bag.TOOLS: detail += '耐久 %d / %d' % [bag.items[selected],Bag.USES]
		else: detail += '随身 %d    箱内 %d' % [bag.items[selected],chest.counts[selected]]
		if shipping and selected in Bag.PRICES: detail += '    每份 ¥ %d' % Bag.PRICES[selected]
	var x = 220 if editing else 86
	text_at(Vector2(x,490),detail,18)
	var help = '施工期间不能转移物品' if editing else '跨栏拖动整组，或用滑条选择数量。双击背包手持，双击箱内取回。'
	if shipping: help = '只出售箱内白萝卜和胡萝卜。其余物品保留，关闭不出售。'
	if gamepad and not shipping: help = '施工期间不能转移物品' if editing else '按 Start 可手持、修理、换位或整理。'
	if moving >= 0: help = '选好目的格，再按 A 换位' if gamepad else '选好目的格，再按 M 换位'
	text_at(Vector2(x,522),feedback if feedback else help,16,MINT)
	text_at(Vector2(x,630),guide,15)
	if drag_origin >= 0 and drag_origin != hovered: Icons.draw(self,pointer-Vector2(20,20),item_at(drag_origin))
