extends Control

const Paper = preload('res://paper.gd')
const Pack = preload('res://foundation/pack.gd')
const Crafting = preload('res://foundation/crafting.gd')
const Icons = preload('res://item_icons.gd')
const Ink = preload('res://bag.gd')
const ART = {'tree_seed':Ink.PLANT,'twig':Ink.WOOD,'stone':Ink.STONE,'bench':Ink.DESK,'stove':Ink.STOVE,
	'hoe':Ink.HOE,'can':Ink.CAN,'axe':Ink.AXE,'pick':Ink.PICK,'hammer':Ink.HAMMER,'board':Ink.BOARD,
	'wall':Ink.WALL,'door':Ink.DOOR,'window':Ink.WINDOW,'stairs':Ink.STAIRS,
	'roof':Ink.ROOF,'table':Ink.TABLE,'chair':Ink.CHAIR,'turnip_seed':Ink.RADISH_SEED,
	'carrot_seed':Ink.CARROT_SEED,'turnip':Ink.RADISH,'carrot':Ink.CARROT,'soup':Ink.SOUP}
const TITLES = {'rest':'休息天数','journal':'山居手帐','pack':'背包','books':'制造书目录','materials':'背包中的成品',
	'travel':'旅行','settings':'系统设置','site':'施工操作','unsaved':'未能保存'}
const JOURNAL = {'pack':'背包','books':'制造书目录','hand':'随身制作','materials':'建造',
	'travel':'旅行','rest':'休息','debug':'调试目录'}
var debug_menu = preload('res://foundation/debug_menu.gd').new()
const SITE = {'materials':'选择成品','remove':'拆除构件','up':'升一层','down':'降一层',
	'undo':'撤销','redo':'重做','center':'回到光标','finish':'结束施工'}
const SETTINGS = {'quality':'画质','volume':'总音量','save':'保存进度','quit':'保存并退出'}
const UNSAVED = {'resume':'继续游戏','retry':'重试保存并退出','discard':'不保存并退出'}
const NOTES = {
	'pack':'第一行可放任何物品。\n选种子播种，选建材摆放，选木锤拆除。',
	'books':'选中书册查看制作物品。\n灰色书册尚未获得，也可以预览。',
	'hand':'用树枝和石头做第一张初级加工台。\n在北山确认摆放后，靠近工作台制作工具和建材。',
	'materials':'可在北山全图选址。\n加工台和灶台占 4×4 格，可直接放在地面。',
	'travel':'前往另一张地图。\n背包、房屋和田地进度会保留。',
	'rest':'每天新增树枝 6–8 堆、碎石 4–6 堆，没捡的会留下，直到空地放满。\n\n树木逐日生长，作物浇水后生长。矿洞补满，醒来后自动保存。',
	'debug':'按分类领取物品、切换天气或调整时间。',
	'remove':'对准构件后按住互动键，敲满 10 格拆除。\n成品会退回背包。原有平台不能拆除。',
	'up':'在上层继续铺地板。\n下方要有完整地板支撑，楼梯上方要留出梯井。',
	'down':'回到下一层查看支撑与通道。','undo':'反向结算上一次施工，保留之后获得的其他物品。',
	'redo':'重新执行撤销的施工。\n仍然需要持有对应成品。','center':'把观察中心移回选中的格子。',
	'finish':'保留已确认的施工，回到人物视角。','quality':'流畅、标准、精细三档。\n即时调整分辨率、抗锯齿与阴影。',
	'volume':'同时调节环境音、动作音和音乐。\n降到 0 即静音。','save':'保存到基础版独立存档。\n不会覆盖旧版手帐。',
	'quit':'成功保存后关闭游戏。','resume':'返回游戏，稍后再保存。','retry':'再次尝试写入基础版存档。',
	'discard':'放弃上次保存之后的全部进度。'}

var game
var page := ''
var from_journal := false
var pad := false
var items := []
var cursor := 0
var source := -1
var columns := 1
var hud := Control.new()
var arrival := Button.new()
var shade := Control.new()
var paper := Control.new()
var tray := Paper.box(Paper.SHEET,Paper.INK,10,2,4)
var tile := Paper.box(Paper.SHEET,Paper.RULE)
var tab := Paper.box(Paper.PINE,Paper.PINE,4,0)
var date: Label
var guide: Label
var hint: Label
var controls: Label
var journal_button: Button
var settings_button: Button
var toolbar: Array[Button] = []
var title: Label
var section: Label
var ordinary: Label
var products := Control.new()
var outputs := []
var detail: Label
var footer: Label
var buttons: Array[Button] = []
var confirm: Button
var cancel: Button
var previous_sheet: Button
var next_sheet: Button
var sheet_number: Label
var notice: Label
var until := 0.0

func _put(parent: Control,node: Control,rect: Rect2):
	parent.add_child(node)
	node.position = rect.position
	node.size = rect.size
	node.mouse_filter = MOUSE_FILTER_IGNORE

func _label(parent: Control,rect: Rect2,variant: String,size_px := 18) -> Label:
	var label := Label.new()
	label.theme_type_variation = variant
	label.add_theme_font_size_override('font_size',size_px)
	label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_put(parent,label,rect)
	return label

func _button(parent: Control,rect: Rect2,pressed: Callable) -> Button:
	var button := Button.new()
	button.theme_type_variation = 'PackButton'
	button.focus_mode = FOCUS_NONE
	button.texture_filter = TEXTURE_FILTER_NEAREST
	button.add_theme_constant_override('h_separation',7)
	_put(parent,button,rect)
	button.mouse_filter = MOUSE_FILTER_STOP
	button.pressed.connect(pressed)
	return button

func _draw_page():
	if not page: return
	var rect := paper.get_rect()
	var at := rect.position
	Paper.page(shade,rect)
	Paper.stamp(shade,at+Vector2(50,22),'物' if page == 'pack' else title.text.left(1))
	for y in [69,522]:
		shade.draw_line(at+Vector2(50,y),at+Vector2(1010,y),Paper.RULE)

func _draw_tray():
	var total: int = game.durability()
	if total:
		var y := 583 if game.house.editing else 467
		hud.draw_rect(Rect2(524,y,232,17),Paper.INK)
		var hits = game.chops()
		var width := 228.0/total
		for i in total:
			hud.draw_rect(Rect2(527+i*width,y+3,width-2,11),Paper.GOLD if i < hits else Paper.SHEET)
	if game.house.editing: return
	hud.draw_style_box(tray,Rect2(403,546,474,108))
	hud.draw_style_box(tab,Rect2(414,552,70,21))
	hud.draw_string(Paper.lettering(),Vector2(414,568),'工具栏',HORIZONTAL_ALIGNMENT_CENTER,70,15,Paper.SHEET)
	var held = game.pack.held()
	hud.draw_string(Paper.lettering(),Vector2(497,568),Pack.NAMES.get(held,'空手'),HORIZONTAL_ALIGNMENT_LEFT,150,15,Paper.INK)
	hud.draw_string(Paper.lettering(),Vector2(648,568),'LB / RB   切换    X   背包' if pad else 'Z / C   切换    B   背包',HORIZONTAL_ALIGNMENT_RIGHT,216,15,Paper.PINE)

func _draw_book(button: Button,i: int):
	var id = items[i]
	var owned: bool = game.crafting.owns(id)
	var cover: Color = [Paper.PINE,Paper.RUST,Paper.BLUE,Paper.INK][i%4] if owned else Color('888987')
	var ink := Paper.INK if owned else Color('616260')
	var sheet := Paper.SHEET if owned else Color('e4e3de')
	var font := Paper.lettering()
	var w := button.size.x
	var x := (w-62)*.5
	button.draw_rect(Rect2(3,3,w-6,button.size.y-6),sheet)
	button.draw_rect(Rect2(x,20,62,80),ink)
	button.draw_rect(Rect2(x+3,22,57,75),sheet)
	button.draw_rect(Rect2(x,14,62,80),cover)
	button.draw_rect(Rect2(x+6,14,2,80),ink)
	button.draw_rect(Rect2(x+16,26,36,38),sheet)
	button.draw_string(font,Vector2(x+16,54),Crafting.BOOKS[id][0].left(1),HORIZONTAL_ALIGNMENT_CENTER,36,23,cover)
	button.draw_rect(Rect2(x+18,77,32,2),Paper.GOLD if owned else sheet)
	button.draw_string(font,Vector2(0,126),Crafting.BOOKS[id][0],HORIZONTAL_ALIGNMENT_CENTER,w,18,ink)
	button.draw_string(font,Vector2(0,150),'已获得' if owned else '未获得',HORIZONTAL_ALIGNMENT_CENTER,w,14,ink)
	if i == cursor or button.is_hovered():
		button.draw_rect(Rect2(2,2,w-4,button.size.y-4),Paper.RUST if i == cursor else Paper.RULE,false,3)

func _draw_products():
	for i in outputs.size():
		var id = outputs[i]
		var at := Vector2(i%3*104,i/3*92)
		products.draw_style_box(tray,Rect2(at,Vector2(98,82)))
		Icons.draw(products,at+Vector2(28,7),ART[id])
		products.draw_string(Paper.lettering(),at+Vector2(0,70),Pack.NAMES[id],HORIZONTAL_ALIGNMENT_CENTER,98,15,Paper.INK)

func _draw_slot(button: Button,i: int,quick: bool):
	if not quick and page == 'books':
		_draw_book(button,i)
		return
	if not quick and page != 'pack': return
	var pack = game.pack
	var chosen: bool = i == (pack.current if quick else cursor)
	var moving := not quick and i == source
	var held: bool = i == pack.current and not pack.slots[i].is_empty()
	var w := button.size.x
	var fill := Paper.SHEET
	if quick: fill = Paper.SHEET.lerp(Paper.TAN,.38)
	elif i < Pack.WIDTH: fill = Paper.SHEET.lerp(Paper.SAGE,.36)
	if button.is_hovered(): fill = Paper.SAGE
	tile.bg_color = Paper.SHEET.lerp(Paper.GOLD,.78) if chosen else fill
	tile.border_color = Paper.RUST if chosen else (Paper.PINE if moving else Paper.RULE)
	tile.set_border_width_all(2 if chosen or moving else 1)
	button.draw_style_box(tile,Rect2(Vector2.ZERO,button.size))
	if chosen: button.draw_rect(Rect2(1,3,4,button.size.y-6),Paper.RUST)
	var id: String = pack.slots[i]
	if not id: return
	Icons.draw(button,Vector2(w*.5-21,4),ART[id])
	var font := Paper.lettering()
	button.draw_string(font,Vector2(0,button.size.y-7),Pack.NAMES[id],HORIZONTAL_ALIGNMENT_CENTER,w,15,Paper.INK)
	if pack.amounts[i] > 1:
		button.draw_string(font,Vector2(w-34,18),'×%d' % pack.amounts[i],HORIZONTAL_ALIGNMENT_RIGHT,29,13,Paper.RUST)
	if not quick and (moving or held):
		button.draw_string(font,Vector2(7,18),'移动' if moving else '手持',HORIZONTAL_ALIGNMENT_LEFT,28,13,Paper.PINE)

func mount(controller):
	game = controller
	theme = preload('res://ui/paper.tres')
	mouse_filter = MOUSE_FILTER_IGNORE
	size = Vector2(1280,720)
	_put(self,hud,Rect2(Vector2.ZERO,size))
	hud.draw.connect(_draw_tray)
	date = _label(hud,Rect2(22,20,224,46),'HeadingLabel',21)
	guide = _label(hud,Rect2(22,74,402,68),'PaperLabel',17)
	guide.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT
	journal_button = _button(hud,Rect2(944,20,154,46),_journal)
	settings_button = _button(hud,Rect2(1106,20,152,46),open.bind('settings'))
	hint = _label(hud,Rect2(418,490,444,46),'HeadingLabel',19)
	for i in Pack.WIDTH:
		var button = _button(hud,Rect2(414+i*76,578,72,68),_quick.bind(i))
		button.draw.connect(_draw_slot.bind(button,i,true))
		toolbar.append(button)
	controls = _label(hud,Rect2(200,666,880,38),'PaperLabel',16)
	_put(self,arrival,Rect2(Vector2.ZERO,size))
	arrival.flat = true
	arrival.focus_mode = FOCUS_NONE
	arrival.mouse_filter = MOUSE_FILTER_STOP
	arrival.self_modulate.a = 0
	arrival.pressed.connect(func(): game.camera.advance_entry(game,game.camera.ENTRY_DURATION))
	_label(arrival,Rect2(980,652,278,46),'HeadingLabel',16).text = 'F / A  或点击画面跳过'
	arrival.hide()
	_put(self,shade,Rect2(Vector2.ZERO,size))
	shade.draw.connect(_draw_page)
	shade.mouse_filter = MOUSE_FILTER_STOP
	_put(shade,paper,Rect2(110,56,1060,608))
	title = _label(paper,Rect2(102,18,870,46),'',26)
	title.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT
	title.add_theme_color_override('font_color',Paper.PINE)
	section = _label(paper,Rect2(50,71,960,34),'',18)
	section.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT
	ordinary = _label(paper,Rect2(50,177,638,32),'',18)
	ordinary.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT
	ordinary.text = '物品栏   /   可收纳工具、材料与成品'
	for i in Pack.SIZE:
		var button := _button(paper,Rect2(),_click.bind(i))
		button.draw.connect(_draw_slot.bind(button,i,false))
		button.set_drag_forwarding(_drag_slot.bind(i),_can_drop_slot.bind(i),_drop_slot.bind(i))
		buttons.append(button)
	_put(paper,products,Rect2(704,242,306,180))
	products.draw.connect(_draw_products)
	detail = _label(paper,Rect2(704,108,306,322),'PaperLabel',18)
	detail.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	detail.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT
	detail.add_theme_constant_override('line_spacing',6)
	confirm = _button(paper,Rect2(704,444,306,62),activate)
	confirm.theme_type_variation = 'UseButton'
	footer = _label(paper,Rect2(50,536,766,50),'',17)
	footer.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT
	cancel = _button(paper,Rect2(836,536,174,50),back)
	previous_sheet = _button(paper,Rect2(50,449,164,56),flip.bind(-1))
	previous_sheet.text = '上一页'
	next_sheet = _button(paper,Rect2(524,449,164,56),flip.bind(1))
	next_sheet.text = '下一页'
	sheet_number = _label(paper,Rect2(220,449,298,56),'',18)
	notice = _label(self,Rect2(256,4,678,44),'HeadingLabel',19)
	notice.hide()
	shade.hide()

func _journal():
	open('site' if game.house.editing else 'journal')

func _quick(i: int):
	if game.pack.slots[i]:
		game.equip_slot(i)
	else: open('pack',i)

func use_pad(value: bool):
	if pad == value: return
	pad = value
	if page: _instructions()
	else: refresh_hud()

func tick(delta: float):
	if not notice.visible: return
	until -= delta
	if until <= 0: notice.hide()

func tell(text: String):
	notice.text = text
	notice.show()
	until = 3.2

func error(text: String):
	game.sounds.play('error')
	tell(text)

func _icon(button: Button,id: String):
	if not ART.has(id):
		button.icon = null
		return
	button.icon = item_texture(id)

func item_texture(id: String) -> Texture2D:
	var key = ART[id]
	if not Icons.textures.has(key): Icons.textures[key] = ImageTexture.create_from_image(Icons.paint(key))
	return Icons.textures[key]

func _highlight(button: Button,selected: bool):
	if selected: button.add_theme_stylebox_override('normal',theme.get_stylebox('selected','Button'))
	else: button.remove_theme_stylebox_override('normal')

func refresh_hud():
	var home = game.house
	var pack = game.pack
	var editing: bool = home.editing
	date.text = '%s   /   第 %d 天' % ['旧矿洞' if game.in_mine else game.REGIONS[game.region],game.garden.day]
	journal_button.text = ('View   ' if pad else 'Tab   ')+('施工操作' if editing else '手帐')
	settings_button.text = ('Menu   ' if pad else 'Esc   ')+'设置'
	for i in toolbar.size():
		var button = toolbar[i]
		button.visible = not editing
		if editing: continue
		button.queue_redraw()
	hud.queue_redraw()
	guide.visible = true
	hint.visible = true
	if editing or home.quick:
		var nameplate: String = Pack.NAMES.hammer if home.quick else '拆除'
		var adjust := ''
		if not home.demolishing:
			var id = home.chosen()
			nameplate = '%s × %d    /    %d°' % [Pack.NAMES[id],pack.count(id),home.turn*90]
			adjust = 'Y 旋转' if pad else 'R 旋转'
			if home.kind in [home.BOARD,home.WALL,home.ROOF,home.WINDOW,home.STAIRS]:
				adjust += '   按右摇杆 调宽' if pad else '   T 调宽'
				if home.kind not in [home.WALL,home.STAIRS]:
					adjust += ('   右摇杆↑ ' if pad else '   G ')+('调高' if home.kind == home.WINDOW else '调长')
		elif home.removal: nameplate += '  ·  '+Pack.NAMES[home.PARTS.find_key(home.removal.kind)]
		guide.text = '%d / %d 层     %s\n%s    ·    每格 0.25 米' % [home.level+1,home.LEVELS,nameplate,home.dimensions() if not home.demolishing else '对准构件拆除']
		hint.position.y = 490 if home.quick else 606
		controls.position.x = 40
		controls.size.x = 1200
		hint.text = home.reason if home.reason else ('A   ' if pad else 'F   ')+('按住拆除 %d / %d  ·  返还成品' % [game.chops(),game.DEMOLITION] if home.demolishing else '确认放置')
		if home.quick:
			controls.text = ('左摇杆 移动    按左摇杆 跑步    LT / RT 转向    A 使用    %s    B 收起' if pad else 'WASD 移动    Shift 跑步    Q / E 转向    F 使用    %s    退格 收起') % adjust
		else:
			controls.text = ('左摇杆 移格    X 平移    LT / RT 转向    %s    LB / RB 选件    View 施工操作    B 结束' if pad else 'WASD 移格    B + WASD 平移    Q / E 转向    %s    Z / C 选件    Tab 施工操作    退格 结束') % adjust
		return
	hint.position.y = 490
	var text = game.interaction()
	if game.region != 0: text = '旅行  ·  选择目的地'
	hint.visible = not text.is_empty()
	hint.text = ('A   ' if pad else 'F   ')+text
	controls.text = '左摇杆 移动      按左摇杆 跑步      A 互动      LT / RT 转向' if pad else 'WASD 移动      Shift 跑步      F 互动      Q / E 转向'
	controls.position.x = 320
	controls.size.x = 640
	if game.region != 0: guide.text = '靠近商店正门会自动开门，直接走进去。\n在手帐中选择旅行，返回北山宅地。'
	elif game.in_mine: guide.text = '浅色碎石可徒手拾取，矿脉需要石镐。\n每日补充矿石，沿铁轨回到出口。'
	elif 'work' not in game.crafting.books:
		if pack.count('bench'): guide.text = '初级加工台在背包中。\n手帐 → 建造，在北山找块空地放下。'
		else: guide.text = '树枝 %d / 4   石头 %d / 2  ·  北山地面或矿洞拾石\n手帐 → 随身制作 → 初级加工台' % [pack.count('twig'),pack.count('stone')]
	elif not pack.count('hoe') or not pack.count('can'):
		guide.text = '靠近初级加工台，制作石锄和洒水壶。\n沿着小路往东是菜地，种子可在手帐领取。'
	elif 'kitchen' not in game.crafting.books: guide.text = '选中种子播种，耕过的空田也能浇水。\n雨天自动浇水，休息后生长。'
	elif 'house' not in game.crafting.books: guide.text = '木作  /  在平台外铺好 3 块地板。\n料理  /  在加工台制作简易灶台。'
	else: guide.hide()

func open(next: String,at := 0):
	if next in ['pack','travel']: from_journal = page == 'journal'
	page = next
	debug_menu.sheet = 0
	cursor = at
	source = -1
	game.repeat_dir = Vector2i.ZERO
	hud.hide()
	shade.show()
	notice.hide()
	game.sounds.play('page')
	refresh_menu()

func close():
	debug_menu.selected.clear()
	page = ''
	source = -1
	shade.hide()
	hud.show()
	notice.hide()
	refresh_hud()

func back():
	game.sounds.play('cancel')
	if source != -1:
		source = -1
		refresh_menu()
	elif page == 'restart': open('start')
	elif page == 'materials' and game.house.editing: open('site')
	elif debug_menu.parent(page):
		var parent = debug_menu.parent(page)
		open(parent,debug_menu.entries(parent).find(page))
	elif page in ['pack','travel'] and not from_journal: close()
	elif JOURNAL.has(page): open('journal',JOURNAL.keys().find(page))
	else: close()

func flip(step: int):
	var count := debug_menu.pages(page)
	if count <= 1: return
	debug_menu.sheet = posmod(debug_menu.sheet+step,count)
	cursor = 0
	game.sounds.play('page')
	refresh_menu()

func refresh_menu():
	match page:
		'start':
			items = ['new','quality','volume','exit']
			if game.saves.has_progress: items.push_front('begin')
		'restart': items = ['cancel','restart']
		'journal': items = JOURNAL.keys()
		'rest': items = [1,3,7]
		'site': items = SITE.keys()
		'pack': items = range(Pack.SIZE)
		'books': items = Crafting.BOOKS.keys()
		'materials': items = game.materials()
		'travel': items = range(game.REGIONS.size())
		'settings': items = SETTINGS.keys()
		'unsaved': items = UNSAVED.keys()
		_: items = debug_menu.entries(page) if page == 'debug' or debug_menu.parent(page) else game.crafting.recipes(page)
	cursor = clampi(cursor,0,items.size()-1)
	var inventory := page == 'pack'
	var supplies: bool = page == 'supplies' or debug_menu.goods.has(page)
	var pages := debug_menu.pages(page)
	previous_sheet.visible = pages > 1
	next_sheet.visible = pages > 1
	sheet_number.visible = pages > 1
	if pages > 1: sheet_number.text = '第 %d / %d 页' % [debug_menu.sheet+1,pages]
	var left := items.size()
	if supplies: left -= 3 if page == 'supplies' else 2
	columns = Pack.WIDTH if inventory else (2 if pages > 1 or left > 6 else 1)
	products.visible = page == 'books'
	if products.visible: columns = 4
	title.text = TITLES.get(page,Crafting.STATIONS.get(page,''))
	if page == 'debug': title.text = JOURNAL.debug
	elif debug_menu.parent(page): title.text = '调试  ·  '+debug_menu.caption(page)
	if page == 'start': title.text = ProjectSettings.get_setting('application/config/name')+'　·　春日手帐'
	if page == 'restart': title.text = '新游戏　·　另开一本手帐'
	cancel.visible = page != 'start'
	shade.queue_redraw()
	# Drop the previous page's wrapped minimum height before resizing the label.
	detail.text = ''
	detail.size.y = 398 if inventory else (120 if products.visible else (166 if supplies else 322))
	cancel.position = Vector2(704,456) if supplies else Vector2(836,536)
	cancel.size = Vector2(306 if supplies else 174,50)
	confirm.visible = not inventory and not supplies
	ordinary.visible = inventory
	var rows := ceili(float(left)/columns)
	var pitch := mini(80,404/maxi(1,rows))
	var width := 646/columns
	for i in buttons.size():
		var button := buttons[i]
		button.visible = i < items.size()
		if not button.visible: continue
		var row := i/columns
		var col := i%columns
		var id = items[i]
		button.theme_type_variation = 'UseButton' if supplies and id == 'claim' else 'PackButton'
		button.text = '' if inventory or products.visible else _caption(i,id)
		_icon(button,id if id is String and (page == 'materials' or Crafting.STATIONS.has(page)) else '')
		_highlight(button,cursor == i)
		if products.visible:
			button.position = Vector2(50+col*162,108+row*202)
			button.size = Vector2(152,166)
			button.queue_redraw()
		elif inventory:
			button.position = Vector2(50+col*108,108+row*76+(28 if row else 0))
			button.size = Vector2(98,68)
			button.queue_redraw()
		else:
			if i >= left:
				button.position = Vector2(704,456-58*(items.size()-i))
				button.size = Vector2(306,50)
				continue
			button.position = Vector2(50+col*width,108+row*pitch)
			button.size = Vector2(width-8,pitch-7)
	_instructions()
	_describe()

func _caption(i: int,id) -> String:
	var pack = game.pack
	if page == 'debug' or debug_menu.parent(page): return debug_menu.caption(id)
	match page:
		'travel': return game.REGIONS[id]+('    ·    当前位置' if id == game.region and not game.in_mine else '')
		'materials': return '拆除构件' if id == 'remove' else '%s  × %d' % [Pack.NAMES[id],pack.count(id)]
		'start','settings':
			if id == 'begin': return '继续游戏'
			if id == 'new': return '新游戏'
			if id == 'exit': return '退出游戏'
			if id == 'quality': return '画质      ‹   %s   ›' % game.quality.LABELS[game.quality.level]
			if id == 'volume': return '总音量      ‹   %d%%   ›' % game.volume
			return SETTINGS[id]
		'restart': return '取消，保留当前进度' if id == 'cancel' else '归档旧存档并开始新游戏'
		'journal': return JOURNAL[id]
		'rest': return '休息 %d 天' % id
		'site': return SITE[id]
		'unsaved': return UNSAVED[id]
	return '%s  × %d' % [Pack.NAMES[id],Crafting.RECIPES[id].get('yield',1)]

func _instructions():
	cancel.text = 'B    返回' if pad else 'Esc    返回'
	footer.text = '左摇杆 / 十字键 选择      A 确认' if pad else 'WASD 选择      F 确认'
	if debug_menu.pages(page) > 1: footer.text += '      LB / RB 翻页' if pad else '      Z / C 翻页'
	if page == 'pack': footer.text += '      X 装备工具栏物品' if pad else '      B 装备工具栏物品'
	if page in ['start','settings']: footer.text += '      左右 调节' if pad else '      A / D 调节'

func _describe():
	var id = items[cursor]
	var pack = game.pack
	section.text = ''
	confirm.text = '确认'
	if page == 'debug' or debug_menu.parent(page):
		debug_menu.describe(self,id)
		return
	match page:
		'pack':
			section.text = '工具栏   /   仅此行可快捷使用' if source < 0 else '移动「%s」   /   确认放入目标格，返回取消' % Pack.NAMES[pack.slots[source]]
			var slot: String = pack.slots[cursor]
			var label := '空格' if not slot else '%s   × %d' % [Pack.NAMES[slot],pack.amounts[cursor]]
			var kind := '工具栏' if cursor < Pack.WIDTH else '物品栏'
			var help := '拖到空格移动，拖到物品上交换。也可依次确认两个格子。' if source < 0 else '确认放入此格，返回可取消移动。'
			if slot == 'tree_seed': help = '放入工具栏，面向北山空地种树。无需浇水，四天长成。'
			detail.text = '%s   ·   第 %d 格\n\n%s\n\n%s\n\n%s' % [kind,cursor+1,label,NOTES.pack,help]
		'books':
			var owned := 0
			for book in items:
				if game.crafting.owns(book): owned += 1
			section.text = '已收藏   %d / %d     ·     灰色书册可预览' % [owned,items.size()]
			outputs.clear()
			for output in Crafting.RECIPES:
				if Crafting.RECIPES[output].book == id: outputs.append(output)
			products.queue_redraw()
			var volume = Crafting.BOOKS[id]
			detail.text = '《%s》  ·  %s\n%s\n制作物品  ·  %s' % [volume[0],'已获得' if game.crafting.owns(id) else '未获得',Crafting.UNLOCKS[volume[1]],Crafting.STATIONS[Crafting.RECIPES[outputs[0]].at]]
			confirm.text = '返回手帐'
		'travel':
			section.text = '出发地   /   '+('旧矿洞' if game.in_mine else game.REGIONS[game.region])
			detail.text = ['沿北山小路向北进旧矿洞。\n可徒手捡碎石，或用石镐采矿。','沿河的旧商店街。过桥可到对岸的步道。','住宅与街心公园。沿街道可以穿行各个街坊。','从车站出发，在本町街道散步。'][id]
			confirm.text = '留在这里' if id == game.region and not game.in_mine else '前往'+game.REGIONS[id]
		'materials':
			section.text = '只使用背包里的成品   /   不自动加工或补料'
			if id == 'remove': detail.text = NOTES.remove if items.size() > 1 else '背包里没有可放置的成品。\n\n先随身制作初级加工台，再到台前加工建材。也可以拆除已放好的构件。'
			elif id == 'stairs': detail.text = '木楼梯   /   宽 4 或 8 格，长 8 格\n\n铺好底层地板，给上层留出梯井。走上楼梯后选中木地板，自动对齐上层出口。\n\n可沿同一梯井同向续建，最多 8 层。'
			else:
				var dims = game.house.SIZES[game.house.PARTS[id]]
				detail.text = '%s    /    %d 件\n\n占地 %d × %d 格\n每格 0.25 米\n确认放置才扣除一件。' % [Pack.NAMES[id],pack.count(id),dims.x,dims.y]
			confirm.text = '开始拆除' if id == 'remove' else '预览摆放'
		'start':
			section.text = '%s　 /　 第 %d 天' % [game.REGIONS[game.region],game.garden.day]
			if id == 'begin': detail.text = '翻开手帐，回到上次停留的地方。'
			elif id == 'new': detail.text = '从北山第 1 天开始，重新收集物资、建造房屋。\n\n画质和音量设置会保留。'
			elif id == 'exit': detail.text = '合上手帐，退出游戏。'
			else: detail.text = NOTES[id]
			confirm.text = '调节' if id in ['quality','volume'] else buttons[cursor].text
		'restart':
			section.text = '确定从北山第 1 天重新开始吗？'
			detail.text = '当前存档和备份将单独归档。\n\n「继续游戏」将读取新进度。旧进度需从归档手动恢复。'
			confirm.text = '取消' if id == 'cancel' else '确认新游戏'
		'rest':
			section.text = '第 %d 天   →   第 %d 天' % [game.garden.day,game.garden.day+id]
			detail.text = NOTES.rest
			confirm.text = '休息 %d 天' % id
		'journal','site','settings','unsaved':
			section.text = {'journal':'第 %d 天   /   %s' % [game.garden.day,game.REGIONS[game.region]],'site':'当前楼层   /   %d 层' % (game.house.level+1),'settings':'显示、声音与存档','unsaved':'写入失败，请选择如何处理'}[page]
			detail.text = NOTES[id]
			confirm.text = '调节' if id in ['quality','volume'] else buttons[cursor].text
		_:
			var recipe = Crafting.RECIPES[id]
			section.text = '按已获得的制造书制作   /   材料为持有数与所需数'
			var text = '%s   ·   背包 %d\n《%s》\n' % [Pack.NAMES[id],pack.count(id),Crafting.BOOKS[recipe.book][0]]
			for cost in recipe.cost: text += '\n%s     %d / %d' % [Pack.NAMES[cost],pack.count(cost),recipe.cost[cost]]
			var issue = game.crafting.craft(pack,page,id,true)
			detail.text = text+'\n\n'+(issue if issue else '材料齐全')
			confirm.text = '烹饪' if page == 'stove' else '制作'

func select_start_settings():
	cursor = items.find('quality')
	refresh_menu()

func navigate(d: Vector2i):
	if page in ['start','settings'] and d.x and items[cursor] in ['volume','quality']:
		game.adjust(items[cursor],d.x)
		refresh_menu()
		return
	var next := cursor
	if page == 'supplies' or debug_menu.goods.has(page):
		var left := items.size()-(3 if page == 'supplies' else 2)
		if cursor >= left:
			next = left-1 if d.x < 0 else (0 if d.x > 0 else posmod(cursor+d.y,items.size()))
		elif d.x:
			if d.x > 0 and (cursor%columns == columns-1 or cursor == left-1): next = left
			elif d.x < 0 and cursor%columns == 0: next = items.size()-1
			else: next = cursor+d.x
		else:
			next = cursor+columns*d.y
			if next < 0: next = items.size()-1
			elif next >= left: next = left
	elif columns == 1: next = posmod(cursor+d.x+d.y,items.size())
	elif d.x:
		var first := cursor/columns*columns
		next = first+posmod(cursor-first+d.x,mini(columns,items.size()-first))
	else:
		next += columns*d.y
		if next >= items.size(): next = cursor%columns
		elif next < 0: next = cursor+(items.size()-1-cursor)/columns*columns
	if next == cursor: return
	_highlight(buttons[cursor],false)
	cursor = next
	_highlight(buttons[cursor],true)
	game.sounds.play('tick')
	_describe()

func _drag_slot(_at: Vector2,i: int):
	if page != 'pack' or not game.pack.slots[i]: return null
	if source != -1:
		source = -1
		refresh_menu()
	var preview := Control.new()
	var slot := Button.new()
	_put(preview,slot,Rect2(-buttons[i].size*.5,buttons[i].size))
	slot.flat = true
	slot.texture_filter = TEXTURE_FILTER_NEAREST
	slot.draw.connect(_draw_slot.bind(slot,i,false))
	preview.modulate.a = .86
	buttons[i].set_drag_preview(preview)
	return Vector2i(i,game.pack.revision)

func _can_drop_slot(_at: Vector2,data,i: int) -> bool:
	return page == 'pack' and data is Vector2i and data.y == game.pack.revision and data.x != i

func _drop_slot(_at: Vector2,data,i: int):
	_move_stack(data.x,i)
	cursor = i
	refresh_menu()
	game.sounds.play('select')

func _click(i: int):
	_highlight(buttons[cursor],false)
	cursor = i
	_highlight(buttons[cursor],true)
	_describe()
	if page != 'books': activate()

func equip():
	if cursor >= Pack.WIDTH or not game.pack.slots[cursor]:
		error('请选中第一行的物品')
		return
	game.equip_slot(cursor)
	close()

func _move_stack(from: int,to: int):
	game.pack.swap(from,to)
	notice.hide()
	if game.pack.current == from or game.pack.current == to: game.equip_slot(game.pack.current)

func _swap():
	if source == -1:
		if not game.pack.slots[cursor]:
			error('请先选中要移动的物品')
			return
		source = cursor
	else:
		_move_stack(source,cursor)
		source = -1
	refresh_menu()

func activate():
	var id = items[cursor]
	game.sounds.play('select')
	notice.hide()
	match page:
		_ when page == 'debug' or debug_menu.parent(page): debug_menu.activate(self,id)
		'pack': _swap()
		'journal':
			match id:
				'materials':
					if not game.on_mountain: error('请回北山建造')
					else: open(id)
				_: open(id,game.region if id == 'travel' else 0)
		'rest': game.rest(id)
		'books': back()
		'travel': game.travel(id)
		'materials': game.begin_build(id)
		'site':
			match id:
				'materials': open(id)
				'finish': game.end_build()
				'center':
					close()
					game.camera.build_focus = game.house.focus_bounds().get_center()
					game.camera.aim(game)
				_:
					close()
					game.build_action(id)
		'start','settings':
			if id == 'begin':
				close()
				game.camera.start_entry(game)
			elif id == 'new':
				if game.saves.has_progress or game.saves.blocked: open('restart')
				else: game.new_game()
			elif id == 'exit': get_tree().quit()
			elif id in ['quality','volume']:
				game.adjust(id,-10 if id == 'volume' and game.volume == 100 else 1)
				refresh_menu()
			else: game.save_game(id == 'quit')
		'restart':
			if id == 'cancel': back()
			else: game.new_game()
		'unsaved':
			if id == 'discard': get_tree().quit()
			elif id == 'retry': game.save_game(true)
			else: close()
		_: game.craft(page,id)
