extends Control

const Supplies = preload('res://supplies.gd')
const Minimap = preload('res://minimap.gd')
const Paper = preload('res://paper.gd')
const GOLD = Paper.GOLD
const MINT = Paper.SAGE
const INK = Paper.INK
@onready var mark = get_theme_stylebox('selected','Button')
const STOPS = [Vector2(338,235),Vector2(540,370),Vector2(788,510),Vector2(252,496)]
const LANDMARKS = ['神社 / 御神道 / 御神镜','沿街商铺 / 川岸木廊','朝日 / 青叶 / 水岸 / 樱庭','鸣坂站 / 高中 / 河堤公园']
var global_map = Button.new()
var return_title = Button.new()
var town
var world_view = false
const PAGE_SIZE = 14
var overview := false
var summaries: Array[String] = []
var selected = 0
var choices: Array[Button] = []
var labels: Array = []
var tabs: Array[Button] = []
var corner: Vector2
@onready var switcher: Button = $Switcher
@onready var close_button: Button = $Close
@onready var cancel: Button = $Cancel

func button(node: Button,at: Vector2,extent: Vector2,callback: Callable):
	node.position = at
	node.size = extent
	node.focus_mode = FOCUS_NONE
	node.pressed.connect(callback)
	add_child(node)

func _ready():
	switcher.pressed.connect(flip)
	button(global_map,Vector2(374,76),Vector2(143,44),toggle_world)
	global_map.add_theme_font_size_override('font_size',17)
	button(return_title,Vector2(500,76),Vector2(186,44),town._switch_scene.bind('res://town.tscn'))
	return_title.text = '返回春日手帐'
	close_button.pressed.connect(close)
	cancel.pressed.connect(stop_route)
	$Overview.pressed.connect(toggle_overview)
	$Previous.pressed.connect(turn_page.bind(-1))
	$Next.pressed.connect(turn_page.bind(1))
	for node in $Categories.get_children():
		var kind = String(node.name)
		node.pressed.connect(jump_to.bind(kind))
		node.add_theme_color_override('font_color',Minimap.LOT_COLORS.get(kind,Minimap.GATE))
	for i in Minimap.ZONES.size():
		var tab = Button.new()
		tab.text = Minimap.ZONES[i]
		tab.focus_mode = FOCUS_NONE
		tab.add_theme_font_size_override('font_size',14)
		tab.custom_minimum_size.x = 64
		tab.pressed.connect(section.bind(i))
		$Districts.add_child(tab)
		tabs.append(tab)

func open(show_world = false):
	town.commands.suspend()
	world_view = show_world
	overview = false
	town.story.calendar = false
	show()
	corner = town.minimap.position
	town.minimap.reparent($Region,false)
	town.minimap.position = Vector2.ZERO
	if town.mystery:
		town.minimap.destinations(Minimap.zone(town.player))
		if summaries.is_empty():
			summaries.append('旧商店街　/　川岸木廊')
			for i in range(1,tabs.size()):
				if i == Minimap.Plan.HONMACHI:
					summaries.append('鸣坂站 · 高中 · 河堤公园')
					continue
				var blocks = {}
				var households = 0
				var shops = 0
				var villas = 0
				for lot in Minimap.Plan.lots():
					if lot.section != i: continue
					match lot.kind:
						'flat':
							blocks[lot.title.get_slice('栋',0)] = true
							households += lot.floors*2
						'shop': shops += 1
						'villa': villas += 1
				summaries.append('%d栋 %d户 · %d别墅 · %d店' % [blocks.size(),households,villas,shops])
	else: town.minimap.refresh(false)
	rebuild()

func close():
	town.sounds.play('cancel')
	_dismiss(true)

func _dismiss(resume_menu = false):
	var map = town.minimap
	map.reparent(town.hud,false)
	map.position = corner
	hide()
	world_view = false
	overview = false
	if town.mystery: map.destinations(Minimap.zone(town.player))
	else: map.refresh(false)
	map.sync(false)
	map.redraw_markers()
	if resume_menu: town.commands.resume()
	else: town.commands.dismiss()

func flip():
	if world_view:
		toggle_world()
		return
	if town.mystery and (town.street_visit or town.wild):
		section((town.minimap.district+1)%tabs.size())
		return
	if town.precinct.active:
		_dismiss()
		town.precinct.travel(town)
		return
	toggle_world()

func toggle_world():
	world_view = not world_view
	overview = false
	if town.mystery: town.minimap.frame_street()
	rebuild()

func toggle_overview():
	overview = not overview
	town.minimap.frame_street()
	town.sounds.play('page')
	show_page()

func section(i: int):
	overview = false
	town.minimap.destinations(i)
	rebuild()

func rebuild():
	town.sounds.play('page')
	town.minimap.visible = not world_view
	town.minimap.redraw_markers()
	cancel.visible = not world_view and not town.minimap.route.is_empty()
	for node in choices:
		remove_child(node)
		node.queue_free()
	choices.clear()
	var shrine = town.precinct.active
	var street = town.mystery and not world_view
	global_map.visible = not world_view and not town.precinct.other and (town.wild != null or town.street_visit)
	return_title.visible = world_view and town.street_visit
	$Districts.visible = street
	$Overview.visible = street
	$Categories.visible = street and not overview and town.minimap.district != 0
	$Categories/civic.visible = town.minimap.district == Minimap.Plan.HONMACHI
	$Previous.hide()
	$Next.hide()
	cancel.position.x = 704 if street else 820
	cancel.size.x = 423 if street else 280
	var hill = not world_view and not town.mystery and not shrine
	if hill:
		town.minimap.update_resources()
		labels = ['储物','卖货','农田',town.minimap.home_label]
		labels.append_array(town.OUTDOORS.keys())
		labels.append('工作台')
		labels.append_array(Supplies.LABELS)
	else: labels = town.travel.REGIONS if world_view else town.minimap.points.keys()
	for i in labels.size():
		var node = Button.new()
		var at = Vector2(820,164+i*46)
		if world_view:
			at = STOPS[i]+Vector2(28,-23)
			node.text = labels[i]+('  ·  所在地' if i == town.travel.current() else '  ·  前往')
		else:
			node.text = labels[i]
			var kind = Supplies.LABELS.find(labels[i])
			if street:
				at = Vector2(704+(i%2)*215,190+((i%PAGE_SIZE)/2)*39)
				node.add_theme_font_size_override('font_size',17)
				if labels[i] in town.minimap.addresses:
					var lot = town.minimap.addresses[labels[i]]
					node.add_theme_color_override('font_color',Minimap.LOT_COLORS[lot.kind])
				elif labels[i] in town.minimap.gates:
					node.add_theme_color_override('font_color',Minimap.GATE)
			elif shrine:
				at.y = 154+i*31
				if labels[i] in town.precinct.seals: node.text += '  ·  已得印'
				if labels[i] == '松风坪': node.text += '  ·  野餐'
				if labels[i] == '月见台': node.text += '  ·  眺望'
			elif hill and kind < 0:
				at = Vector2(784+(i%2)*164,158+(i/2)*35)
			elif kind >= 0:
				at.y = 392+kind*40
				node.add_theme_color_override('font_color',town.minimap.RESOURCE_COLORS[kind])
				var count = town.supplies.remaining(kind)
				node.disabled = count == 0
				node.text += '    %d / %d' % [count,town.supplies.total(kind)]
				if node.disabled: node.text += '  ·  暂无成树' if kind == Supplies.TREE else '  ·  采尽'
			if labels[i] == town.minimap.objective: node.text += '  ·  推荐'
		var width = 220 if world_view else (156 if hill and labels[i] not in Supplies.LABELS else 280)
		if street:
			width = 208
			node.hide()
			node.mouse_entered.connect(point_to.bind(i))
		button(node,at,Vector2(width,35 if street else (31 if shrine and not world_view else (32 if hill else 42))),choose.bind(i))
		choices.append(node)
	selected = (1 if town.travel.current() == 0 else 0) if world_view else maxi(0,labels.find(town.minimap.objective))
	select(0)

func jump_to(kind: String):
	for i in labels.size():
		var lot = town.minimap.addresses.get(labels[i])
		if (lot and lot.kind == kind) or (not lot and kind == 'sites'):
			select(i-selected)
			return

func show_page():
	var page = selected / PAGE_SIZE
	$Categories.visible = not overview and town.minimap.district != 0
	for i in choices.size(): choices[i].visible = not overview and i / PAGE_SIZE == page
	$Previous.visible = not overview and labels.size() > PAGE_SIZE
	$Next.visible = $Previous.visible
	$Overview.text = '片区详图' if overview else '街区总览'
	for i in tabs.size(): tabs[i].disabled = i == town.minimap.district and not overview
	queue_redraw()

func turn_page(step: int):
	var page = posmod(selected / PAGE_SIZE+step,ceili(float(labels.size())/PAGE_SIZE))
	select(page*PAGE_SIZE-selected)

func point_to(i: int):
	if selected != i: select(i-selected)

func select(step: int):
	if step: town.sounds.play('tick')
	choices[selected].remove_theme_stylebox_override('normal')
	if step:
		selected = posmod(selected+step,choices.size())
		while choices[selected].disabled: selected = posmod(selected+step,choices.size())
	choices[selected].add_theme_stylebox_override('normal',mark)
	if town.mystery and not world_view:
		show_page()
		town.minimap.redraw_markers()
	if world_view or not step: queue_redraw()

func choose(index: int):
	if world_view:
		if index == town.travel.current():
			flip()
			return
		_dismiss()
		town.travel.go(index)
	else:
		if choices[index].disabled: return
		var label = labels[index]
		town.minimap.guide(label,town.minimap.points[label])

func stop_route():
	town.minimap.stop()
	town.sounds.play('cancel')
	_dismiss()

func key(code: int):
	if code in [KEY_Q,KEY_E] and (global_map.visible or world_view):
		toggle_world()
		return
	if town.mystery and not world_view:
		if overview:
			match code:
				KEY_LEFT,KEY_RIGHT,KEY_UP,KEY_DOWN:
					var step = -1 if code in [KEY_LEFT,KEY_UP] else 1
					town.minimap.destinations(posmod(town.minimap.district+step,tabs.size()))
					rebuild()
					return
				KEY_ENTER,KEY_SPACE,KEY_F,KEY_ESCAPE:
					toggle_overview()
					return
		elif code == KEY_UP and selected < 2:
			toggle_overview()
			return
	match code:
		KEY_M: close()
		KEY_ESCAPE:
			if world_view and town.pad.active: flip()
			else: close()
		KEY_TAB: flip()
		KEY_LEFT: select(-1)
		KEY_RIGHT: select(1)
		KEY_UP,KEY_DOWN:
			var step = -1 if code == KEY_UP else 1
			if town.mystery and not world_view:
				select(step*2)
				return
			var grid = labels.size()-Supplies.LABELS.size()
			if not world_view and not town.mystery and not town.precinct.active and selected < grid:
				var next = selected+step*2
				if next >= 0 and next < grid:
					select(step*2)
					return
				choices[selected].remove_theme_stylebox_override('normal')
				selected = 0 if step < 0 else grid-1
			select(step)
		KEY_ENTER,KEY_SPACE,KEY_F: choose(selected)
		KEY_X:
			if cancel.visible: stop_route()

func _gui_input(event):
	if not event is InputEventMouseButton or not event.pressed: return
	if event.button_index == MOUSE_BUTTON_RIGHT: key(KEY_ESCAPE)
	elif overview and event.button_index == MOUSE_BUTTON_LEFT and Rect2(704,246,423,210).has_point(event.position):
		section(floori((event.position.y-246)/35))
	elif world_view and event.button_index == MOUSE_BUTTON_LEFT:
		for i in STOPS.size():
			if event.position.distance_to(STOPS[i]) < 26: choose(i)

func text(at: Vector2,value: String,px: int,color = Paper.PINE):
	draw_string(get_theme_default_font(),at,value,HORIZONTAL_ALIGNMENT_LEFT,-1,px,color)

func _draw():
	var pad = town.pad.active
	switcher.text = ('Y' if pad else 'Tab')+('   返回区域地图' if world_view else '   全局大地图')
	global_map.text = ('Back' if pad else town.controls.label(&'rotate_left',false))+'  全局地图'
	if not world_view:
		if town.precinct.active: switcher.text = ('Y' if pad else 'Tab')+'   快速路引'
		if town.mystery and (town.street_visit or town.wild): switcher.text = ('Y' if pad else 'Tab')+'   下一片区'
	close_button.text = ('L3' if pad else 'Esc')+'   关闭'
	Paper.page(self,Rect2(120,54,1040,612))
	var title = '北山区域地图'
	if world_view: title = '全局大地图'
	elif town.precinct.active: title = '里界路引' if town.precinct.other else '御神道'
	elif town.mystery: title = '街区路引'
	text(Vector2(174,108),title if global_map.visible else '鸣坂  /  '+title,26)
	if world_view: draw_regions()
	else:
		if town.mystery: draw_directory()
		else: text(Vector2(820,154),'选择导航地点',18)
		if not town.mystery and not town.precinct.active: text(Vector2(820,383),'资源  ·  可采点数 / 总数',17,Paper.RUST)
		if cancel.visible: cancel.text = ('X' if pad else 'Delete')+'   停止导航至'+town.minimap.target
	var hint = '方向键选目标     '+('A 选择     B 返回' if pad else '空格 / Enter 选择     Tab 切地图     Esc 关闭')
	if not world_view and town.precinct.active: hint = hint.replace('切地图','快速路引')
	if not world_view and town.mystery and (town.street_visit or town.wild):
		hint = '方向键选目标     '+('A 选择     Y 换区     B 返回' if pad else 'Enter 选择     Tab 换区     Esc 返回')
	text(Vector2(174,640),hint,17,INK)
	var tip = '点击地图任意空地即可寻路'
	if world_view: tip = '试玩模式  ·  不存档' if town.street_visit else '共用手帐  ·  选择所在地查看路引'
	elif town.precinct.active: tip = '点击地标步行前往  ·  绕开陡壁与深水'
	if town.mystery and not world_view:
		tip = '首行 ↑ 看总览　·　左右键连续翻页' if not overview else '方向键换区　·　确认查看片区详图'
	text(Vector2(790,640),tip,17)

func draw_directory():
	var map = town.minimap
	if overview:
		text(Vector2(706,226),'片区索引　 /　点击地图查看详图',19)
		for i in tabs.size():
			var at = Vector2(704,246+i*35)
			if map.district == i: draw_rect(Rect2(at,Vector2(423,34)),Paper.TAN)
			draw_rect(Rect2(at+Vector2(9,10),Vector2(18,18)),Minimap.QUARTERS[i])
			text(at+Vector2(40,26),Minimap.ZONES[i],18,INK)
			text(at+Vector2(152,26),summaries[i],17)
		text(Vector2(715,492),'所在片区　/　'+Minimap.ZONES[Minimap.zone(town.player)],18,Paper.RUST)
	else:
		text(Vector2(835,494),'%d / %d 页　·　%d 处' % [selected/PAGE_SIZE+1,ceili(float(labels.size())/PAGE_SIZE),labels.size()],17,INK)
		if map.district: text(Vector2(708,537),'金点入口' if map.district == Minimap.Plan.HONMACHI else '金点入口 · 方框区门',16,INK)
	if overview or not map.district:
		var i = 0
		for kind in Minimap.LOT_COLORS:
			var at = Vector2(708+62*i,523)
			draw_rect(Rect2(at,Vector2(14,14)),Minimap.LOT_COLORS[kind])
			text(at+Vector2(20,13),['店铺','别墅','单元','公共'][i],16,INK)
			i += 1
		text(Vector2(958,536),'金点入口　·　方框区门',16,INK)
	if not cancel.visible and not overview:
		var label = labels[selected]
		var note = label
		if label in map.addresses:
			var lot = map.addresses[label]
			note += ' · %d层' % lot.floors
			if lot.kind == 'flat': note += ' · 一梯两户'
		note += '     直线 %d 米' % roundi(town.player.distance_to(map.points[label]))
		text(Vector2(708,584),note,17)

func draw_regions():
	var land = Rect2(172,142,936,462)
	draw_rect(land,Paper.SAGE)
	for i in 13:
		var x = 204+i*68
		var y = 184+(i*31)%65
		if i in [3,4,5,6]: continue
		draw_colored_polygon(PackedVector2Array([Vector2(x-31,y+28),Vector2(x,y-30),Vector2(x+31,y+28)]),Color('385449'))
	var river = PackedVector2Array([Vector2(172,439),Vector2(351,411),Vector2(506,428),Vector2(706,343),Vector2(924,367),Vector2(1108,305)])
	draw_polyline(river,Color('87b3ac'),38,true)
	draw_polyline(river,Color('487c86'),31,true)
	for row in 3:
		for col in 7:
			draw_rect(Rect2(596+col*66,406+row*60,54,44),Color('83765f'))
	for road in [PackedVector2Array([STOPS[0],Vector2(338,311),Vector2(466,311),STOPS[1],Vector2(622,510),STOPS[2]]),PackedVector2Array([STOPS[1],Vector2(345,370),STOPS[3]])]:
		draw_polyline(road,INK,15,true)
		draw_polyline(road,Color('d5b689'),9,true)
	for i in STOPS.size():
		var at = STOPS[i]
		draw_circle(at,18,INK)
		draw_circle(at,10,MINT if i == town.travel.current() else GOLD)
		if selected == i: draw_circle(at,23,GOLD,false,2,true)
		var caption = at+Vector2(28,26)
		draw_rect(Rect2(caption,Vector2(220,28)),Paper.TAN)
		text(caption+Vector2(8,20),LANDMARKS[i],16,INK)
	text(Vector2(1030,179),'↑ 北',18)
