extends Control

signal picked(row: int,index: int)
const Icons = preload('res://item_icons.gd')
const Bindings = preload('res://core/input/bindings.gd')
const Bag = preload('res://bag.gd')
const Cabin = preload('res://cabin.gd')
const FURNITURE = [Bag.TABLE,Bag.CHAIR,Bag.BED,Bag.CABINET,Bag.BOOKCASE,Bag.SOFA,Bag.TV,Bag.DESK,
	Bag.STOVE,Bag.SINK,Bag.FRIDGE,Bag.PLANT,Bag.LAMP,Bag.SCREEN,Bag.BENCH,Bag.PLANTER,Bag.LANTERN]
const CELL = 76
const COLS = 8
const HEADER = 24
const ROW = HEADER+74
const Paper = preload('res://paper.gd')
var tray = Paper.box(Paper.SHEET,Paper.INK,10,2,4)
var slot_tile = Paper.box(Paper.SHEET,Paper.TAN)
var tab = Paper.box(Paper.SAGE,Paper.SAGE,4,0)
var bag: Bag
var stage: int = 0
var tools: Dictionary = {}
var tool: int = 0
var choices: Array = []
var commands = []
var slots = PackedInt32Array()
var amounts = PackedInt32Array()
var qualities = PackedInt32Array()
var selected = -1
var selected_tool = -1
var durability = -1
var item_count = 0
var focus_row = -1
var hover = -1
var field_world
var field_names := PackedStringArray()
var field_held := ''
var gamepad := false
const TABS = ['常用','工具','农事','牧渔','食用','设施','物料','全部']
var filters = HBoxContainer.new()
var filter_toggle = Button.new()
var category := 0
var page_index := 0
var filtered: Array[String] = []
var displayed: Array[String] = []
var revision := -1
var back: Button
var forward: Button

func _tab(caption: String,callback: Callable,width: int) -> Button:
	var b = Button.new()
	b.text = caption
	b.focus_mode = FOCUS_NONE
	b.mouse_default_cursor_shape = CURSOR_POINTING_HAND
	b.custom_minimum_size = Vector2(width,34)
	b.add_theme_font_size_override('font_size',15)
	b.pressed.connect(callback)
	filters.add_child(b)
	return b

func _toggle_filters(open: bool):
	filters.visible = open
	if open: sync_field(field_world)

func _choose(selection: int):
	category = selection
	page_index = 0
	revision = -1
	queue_redraw()
	sync_field(field_world)

func _turn(step: int):
	page_index = posmod(page_index+step,_pages(filtered.size()))
	queue_redraw()
	sync_field(field_world)

func _matches(w,id: String) -> bool:
	match TABS[category]:
		'全部': return true
		'农事': return id.ends_with('锄') or id.ends_with('镰刀') or id in ['肥料','粪肥','水壶','水桶','清水'] or w.ui.group(w,id)=='种苗'
		'牧渔':
			if id.ends_with('钓竿') or id in ['鱼饵','渔网','捕虫网','水桶','奶桶','剪毛剪','清水','饲料']: return true
			for diet in w.beasts.FOOD.values():
				if id in diet: return true
			return false
		'食用': return id in w.forge.FOOD or id in w.forge.CHARMS
		'物料': return w.ui.group(w,id) in ['物料','农产']
	return w.ui.group(w,id)==TABS[category]

func field_slots(w) -> Array[String]:
	if not category: return w.ui.tray(w)
	if revision!=w.inventory_revision:
		revision = w.inventory_revision
		filtered.clear()
		for id in w.items:
			if _matches(w,id): filtered.append(id)
		page_index = mini(page_index,_pages(filtered.size())-1)
	for i in COLS:
		var index = page_index*COLS+i
		displayed[i] = filtered[index] if index<filtered.size() else ''
	return displayed

func shortcut(w,column: int):
	var id = field_slots(w)[column]
	if not id: w.say('这一格没有物品')
	else: w.ui.equip(w,'' if w.held==id else id)


func _ready():
	texture_filter = TEXTURE_FILTER_NEAREST
	theme = Paper.theme()
	mouse_exited.connect(highlight.bind(-1))
	displayed.resize(COLS)
	filter_toggle.position = Vector2(2,0)
	filter_toggle.size = Vector2(92,24)
	filter_toggle.text = '分类筛选'
	filter_toggle.toggle_mode = true
	filter_toggle.focus_mode = FOCUS_NONE
	filter_toggle.mouse_default_cursor_shape = CURSOR_POINTING_HAND
	filter_toggle.add_theme_font_size_override('font_size',15)
	filter_toggle.toggled.connect(_toggle_filters)
	filter_toggle.hide()
	add_child(filter_toggle)
	filters.position = Vector2(0,-42)
	filters.add_theme_constant_override('separation',2)
	filters.hide()
	add_child(filters)
	for i in TABS.size():
		var b = _tab(TABS[i],_choose.bind(i),62)
		b.toggle_mode = true
	back = _tab('‹',_turn.bind(-1),43)
	forward = _tab('›',_turn.bind(1),43)
	if bag: sync()

func _items() -> Array:
	return choices if bag.building and not choices.is_empty() else bag.slots

func _bag_index(items: Array,index: int) -> int:
	return bag.plans.find(items[index]) if bag.building else index

func _selection(items: Array) -> int:
	return items.find(bag.blueprint) if bag.building else bag.find_slot(bag.held)

func _page(index: int) -> int:
	return maxi(index,0)/COLS

func _pages(count: int) -> int:
	return _page(count-1)+1

func cycle_furniture(step: int):
	var index = posmod(FURNITURE.find(bag.selected)+step,FURNITURE.size())
	bag.equip(bag.find_slot(FURNITURE[index]))

func navigate(code: int):
	if bag.building and stage == 0: return
	var picking_tool = bag.building and stage == 1
	if picking_tool: sync()
	var items = commands if picking_tool else _items()
	var current = items.find(tool) if picking_tool else _selection(items)
	var page = _page(current)
	var column = maxi(current,0)%COLS
	var step = -1 if code == KEY_LEFT or code == KEY_UP else 1
	var target = -1
	if code == KEY_LEFT or code == KEY_RIGHT:
		if current < 0: column = -1 if step > 0 else 0
		for offset in range(1,COLS+1):
			var index = page*COLS+posmod(column+offset*step,COLS)
			if index < items.size() and items[index] >= 0:
				target = index
				break
	elif code == KEY_UP or code == KEY_DOWN:
		var pages = _pages(items.size())
		for offset in range(1,pages+1):
			var start = posmod(page+offset*step,pages)*COLS
			var distance = COLS
			for index in range(start,mini(start+COLS,items.size())):
				var delta = absi(index-start-column)
				if items[index] >= 0 and delta < distance:
					target = index
					distance = delta
			if target >= 0: break
	if target < 0 or target == current: return
	if picking_tool: tool = items[target]
	else: bag.equip(_bag_index(items,target))
	sync()

func highlight(index: int):
	if hover == index: return
	hover = index
	mouse_default_cursor_shape = CURSOR_POINTING_HAND if hover >= 0 else CURSOR_ARROW
	queue_redraw()

func _gui_input(event: InputEvent):
	if not event is InputEventMouse: return
	var p = event.position
	if not Rect2(Vector2.ZERO,size).has_point(p) or fmod(p.y,ROW) < HEADER:
		highlight(-1)
		return
	var lower = p.y >= ROW
	var column = floori(p.x/CELL)
	if field_world:
		highlight(column if field_names[column] else -1)
		if event is InputEventMouseButton and event.pressed:
			if event.button_index==MOUSE_BUTTON_LEFT:
				shortcut(field_world,column)
				accept_event()
			elif event.button_index==MOUSE_BUTTON_RIGHT and field_names[column]:
				field_world.ui.describe(field_world,field_names[column])
				accept_event()
			elif category and event.button_index in [MOUSE_BUTTON_WHEEL_UP,MOUSE_BUTTON_WHEEL_DOWN]:
				_turn(-1 if event.button_index==MOUSE_BUTTON_WHEEL_UP else 1)
				accept_event()
		return
	var items = commands if lower else _items()
	var index = _page(selected_tool if lower else selected)*COLS+column
	if index >= items.size() or items[index] < 0:
		highlight(-1)
		return
	highlight(column+COLS if lower else column)
	if event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT and event.pressed:
		if lower: picked.emit(1,commands[index])
		else: picked.emit(2,_bag_index(items,index))
		sync()

func sync():
	if field_world:
		field_world = null
		highlight(-1)
		filter_toggle.button_pressed = false
		filter_toggle.hide()
		queue_redraw()
	if slots.is_empty():
		slots.resize(COLS)
		amounts.resize(COLS)
		qualities.resize(COLS)
	var height = ROW*2 if bag.building else ROW
	var resized = size.y != height
	if resized:
		size = Vector2(COLS*CELL,height)
		position = Vector2(336,693-height)
		highlight(-1)
	var items = _items()
	var index = _selection(items)
	var focus = stage if bag.building else 2
	var changed = resized or selected != index or focus_row != focus or item_count != items.size()
	selected = index
	focus_row = focus
	item_count = items.size()
	if bag.building:
		if commands.size() != tools.size():
			commands.resize(tools.size())
			changed = true
		var i = 0
		for command in tools:
			if commands[i] != command:
				commands[i] = command
				changed = true
			i += 1
		var active = commands.find(tool)
		var equipment = Bag.build_tool(tool)
		var uses = bag.items[equipment] if equipment >= 0 else -1
		if active != selected_tool or durability != uses:
			selected_tool = active
			durability = uses
			changed = true
	var start = _page(selected)*COLS
	for i in COLS:
		var id = items[start+i] if start+i < item_count else -1
		var s = null if bag.building or id < 0 else bag.carried.stacks[start+i]
		var n = (s.durability if id in Bag.TOOLS else s.count) if s else 0
		var quality = s.quality if s else 0
		if slots[i] != id or amounts[i] != n or qualities[i] != quality:
			qualities[i] = quality
			slots[i] = id
			amounts[i] = n
			changed = true
	if changed: queue_redraw()

func sync_field(w):
	var entering = field_world!=w
	field_world = w
	if entering or gamepad!=w.town.pad.active:
		gamepad = w.town.pad.active
		highlight(-1)
		queue_redraw()
	if entering:
		revision = -1
		size = Vector2(COLS*CELL,ROW)
		position = Vector2(336,693-ROW)
		filter_toggle.show()
		field_names.resize(COLS)
		slots.resize(COLS)
		amounts.resize(COLS)
		qualities.resize(COLS)
	var changed = entering
	var current = -1
	var names = field_slots(w)
	if filters.visible:
		for i in TABS.size(): filters.get_child(i).set_pressed_no_signal(i==category)
		back.disabled = not category or filtered.size()<=COLS
		forward.disabled = back.disabled
	for i in COLS:
		var id = names[i]
		var n = w.count(id) if id else 0
		if n and id in Icons.tool_ids: n = 1
		var grade = w.instances[id][w.selected(id)].quality if id in w.instances else (w.flora.grade(w,id) if n else 0)
		if id and id==w.held: current = i
		if entering or field_names[i]!=id:
			field_names[i] = id
			slots[i] = w.ui.icon_for(w,id) if id else -1
			changed = true
		if amounts[i]!=n or qualities[i]!=grade:
			amounts[i] = n
			qualities[i] = grade
			changed = true
	if hover >= 0 and hover<COLS and not field_names[hover]: highlight(-1)
	if changed or selected!=current or field_held!=w.held: queue_redraw()
	field_held = w.held
	selected = current

func _draw():
	if not bag: return
	draw_style_box(tray,Rect2(-6,-6,size.x+12,size.y+12))
	if field_world:
		_draw_row(2,'快捷栏',selected,COLS)
		return
	var title = '家具' if tool == Cabin.FURNISH and stage != 1 else '构件'
	_draw_row(2,title if bag.building else '背包',selected,item_count)
	if bag.building: _draw_row(1,'建筑工具',selected_tool,commands.size())

func _draw_row(row: int,title: String,current: int,count: int):
	var font = get_theme_default_font()
	var lower = row == 1
	var y = ROW if lower else 0
	var focused = field_world or focus_row == row
	var accent = Paper.RUST if focused else Paper.PINE
	var page = _page(current)
	var label = '%d / %d' % [page+1,_pages(count)]
	if field_world:
		label = '%s %d/%d'%[TABS[category],page_index+1,_pages(filtered.size())] if category else '常用'
		var focus = hover if hover>=0 and hover<COLS else current
		if focus>=0: label += '　'+field_names[focus]+' ×'+str(amounts[focus])
		elif field_held: label += '　手持 '+field_held
	elif current >= 0:
		label += '  ·  '+(tools[tool] if lower else Bag.NAMES[slots[current%COLS]])
		if lower and durability >= 0:
			var equipment = Bag.build_tool(tool)
			label += '   %s %s' % [Bag.NAMES[equipment],('%d/%d' % [durability,Bag.USES]) if durability else ('需修理' if bag.find_slot(equipment) >= 0 else '未携带')]
		elif lower: label += '   不耗耐久'
	var start = 103 if filter_toggle.visible else 83
	if not filter_toggle.visible:
		tab.bg_color = accent
		draw_style_box(tab,Rect2(2,y+1,72,21))
		draw_string(font,Vector2(2,y+17),title,HORIZONTAL_ALIGNMENT_CENTER,72,15,Paper.SHEET)
	var split = 371 if field_world else 425
	draw_string(font,Vector2(start,y+17),label,HORIZONTAL_ALIGNMENT_LEFT,split-start-2,15,Paper.INK)
	if focused:
		var tip = '← → 选格    ↑ ↓ 翻页'
		if field_world:
			if gamepad: tip = Bindings.pair(&'previous_item',&'next_item',true)+' 切换'
			else: tip = '再点收起 · 右键用途'
		draw_string(font,Vector2(split,y+17),tip,HORIZONTAL_ALIGNMENT_RIGHT,603-split,15,Paper.PINE)
	for i in COLS:
		var index = page*COLS+i
		var p = Vector2(i*CELL+2,y+HEADER+1)
		var cell = Rect2(p,Vector2(72,72))
		var held = index == current
		var over = hover == (i+COLS if lower else i)
		slot_tile.bg_color = Paper.SAGE if over else Paper.SHEET.lerp(Paper.TAN,.38)
		if held: slot_tile.bg_color = Paper.SHEET.lerp(Paper.GOLD,.52) if focused else Paper.SAGE
		slot_tile.set_border_width_all((3 if focused else 2) if held else 1)
		slot_tile.border_color = accent if held or over else Paper.TAN
		draw_style_box(slot_tile,cell)
		if index >= count: continue
		if field_world and category and filtered.is_empty():
			if i==0: draw_string(font,p+Vector2(2,39),'暂无物品',HORIZONTAL_ALIGNMENT_CENTER,68,14,Paper.RUST)
			continue
		var id = Icons.build_icon(commands[index]) if lower else slots[i]
		if field_world:
			if not gamepad: draw_string(font,p+Vector2(5,16),Bindings.slot_label(i),HORIZONTAL_ALIGNMENT_LEFT,38,13,Paper.PINE)
			if id>=0:
				Icons.draw(self,p+Vector2(15,14),id)
				var text = field_names[i] if amounts[i] else '已用完'
				draw_string(font,p+Vector2(1,67),text,HORIZONTAL_ALIGNMENT_CENTER,70,13,Paper.RUST if not amounts[i] else Paper.INK)
				draw_string(font,p+Vector2(16,15),'×'+str(amounts[i]),HORIZONTAL_ALIGNMENT_RIGHT,51,13,Paper.INK)
				if qualities[i]: draw_string(font,p+Vector2(4,49),'特' if qualities[i]==2 else '优',HORIZONTAL_ALIGNMENT_LEFT,15,13,Paper.RUST)
			continue
		if not lower and id < 0: continue
		Icons.draw(self,p+Vector2(15,6 if bag.building else 10),id)
		if bag.building:
			var text = tools[commands[index]] if lower else Bag.NAMES[id]
			var removal = lower and commands[index] in [KEY_DELETE,KEY_K]
			draw_string(font,p+Vector2(0,64),text,HORIZONTAL_ALIGNMENT_CENTER,72,13 if text.length() > 4 else 15,Paper.RUST if removal else Paper.INK)
			continue
		if qualities[i]: draw_string(font,p+Vector2(6,65),Bag.QUALITY[qualities[i]],HORIZONTAL_ALIGNMENT_LEFT,30,14,Paper.RUST)
		if id in Bag.TOOLS:
			draw_rect(Rect2(p+Vector2(10,59),Vector2(52,5)),Paper.TAN)
			draw_rect(Rect2(p+Vector2(10,59),Vector2(52.0*amounts[i]/Bag.USES,5)),Paper.PINE if amounts[i]>5 else Paper.RUST)
		else: draw_string(font,p+Vector2(36,65),'×'+str(amounts[i]),HORIZONTAL_ALIGNMENT_RIGHT,31,15,Paper.INK)
