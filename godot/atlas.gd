extends Control

const Supplies = preload('res://supplies.gd')
const Bindings = preload('res://core/input/bindings.gd')
const Minimap = preload('res://minimap.gd')
const Paper = preload('res://paper.gd')
const GOLD = Paper.GOLD
const Panorama = preload('res://region_panorama.gd')
var panorama: ImageTexture
const INK = Paper.INK
@onready var mark = get_theme_stylebox('selected','Button')
const STOPS = [Vector2(338,235),Vector2(540,370),Vector2(788,510),Vector2(252,496)]
const LANDMARKS = ['神社 / 御神道 / 御神镜','沿街商铺 / 川岸木廊','朝日 / 青叶 / 水岸 / 樱庭','鸣坂站 / 高中 / 河堤公园']
@onready var global_map: Button = $GlobalMap
@onready var return_title: Button = $ReturnTitle
@onready var quick_travel: Button = $QuickTravel
var town
var world_view = false
var opened_world := false
var local_selection := -1
var local_overview := false
var world_selection := -1
const PAGE_SIZE = 14
var overview := false
var summaries: Array[String] = []
var selected = 0
var choices: Array[Button] = []
var labels: Array = []
var tabs: Array[Button] = []
var corner: Vector2
@onready var close_button: Button = $Close
@onready var cancel: Button = $Cancel

func _ready():
	global_map.pressed.connect(toggle_world)
	quick_travel.pressed.connect(open_travel)
	return_title.pressed.connect(town._switch_scene.bind('res://town.tscn'))
	close_button.pressed.connect(close)
	cancel.pressed.connect(stop_route)
	$Overview.pressed.connect(toggle_overview)
	$Previous.pressed.connect(turn_page.bind(-1))
	$Next.pressed.connect(turn_page.bind(1))
	for node in $Categories.get_children():
		var kind = String(node.name)
		node.pressed.connect(jump_to.bind(kind))
		node.add_theme_color_override('font_color',Minimap.LOT_COLORS.get(kind,Minimap.GATE))
	for i in range(1,Minimap.Plan.CENTERS.size()):
		var tab = Button.new()
		tab.text = Minimap.ZONES[i]
		tab.focus_mode = FOCUS_NONE
		tab.mouse_default_cursor_shape = CURSOR_POINTING_HAND
		tab.add_theme_font_size_override('font_size',14)
		tab.custom_minimum_size.x = 64
		tab.pressed.connect(section.bind(i))
		$Districts.add_child(tab)
		tabs.append(tab)
	for node in get_children()+$Categories.get_children():
		if node is Button: node.mouse_default_cursor_shape = CURSOR_POINTING_HAND

func open(show_world = false):
	town.commands.suspend()
	opened_world = show_world
	world_view = show_world
	local_selection = -1
	local_overview = false
	world_selection = -1
	overview = false
	town.story.calendar = false
	show()
	corner = town.minimap.position
	town.minimap.reparent($Region,false)
	town.minimap.position = Vector2.ZERO
	if town.mystery:
		town.minimap.destinations(Minimap.zone(town.player))
		if summaries.is_empty():
			for i in range(1,Minimap.Plan.CENTERS.size()):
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
	_dismiss()

func back():
	if overview: toggle_overview()
	elif world_view != opened_world: toggle_world()
	else:
		town.sounds.play('cancel')
		_put_away()
		town.commands.resume()

func _dismiss():
	_put_away()
	town.commands.dismiss()

func _put_away():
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

func open_travel():
	_put_away()
	var menu = town.commands
	menu.suspended = false
	menu.parents.append({build=_restore_local.bind(selected,opened_world,world_selection),row=-1})
	town.precinct.travel(town)

func _restore_local(selection: int,from_world: bool,region: int):
	open()
	opened_world = from_world
	world_selection = region
	select(selection-selected)

func toggle_world():
	if world_view:
		world_selection = selected
	else:
		local_selection = selected
		local_overview = overview
	world_view = not world_view
	overview = local_overview and not world_view
	if town.mystery and not world_view: town.minimap.frame_street()
	rebuild(world_selection if world_view else local_selection)

func toggle_overview():
	if not $Overview.visible: return
	overview = not overview
	town.minimap.frame_street()
	town.sounds.play('page')
	show_page()

func section(i: int):
	overview = false
	town.minimap.destinations(i)
	rebuild()

func rebuild(selection = -1):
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
	quick_travel.visible = shrine and not world_view
	return_title.visible = world_view and town.street_visit
	$Districts.visible = street and Minimap.Plan.ESTATE.has_point(town.player)
	$Overview.visible = $Districts.visible
	$Categories.visible = street and not overview and town.minimap.district != 0
	$Categories/civic.visible = town.minimap.district == Minimap.Plan.HONMACHI
	$Previous.hide()
	$Next.hide()
	cancel.position.x = 704 if street or shrine else 820
	cancel.size.x = 423 if street or shrine else 280
	var hill = not world_view and not town.mystery and not shrine
	var shrine_stride = 44
	if hill:
		town.minimap.update_resources()
		labels = ['储物','卖货','农田',town.minimap.home_label]
		labels.append_array(town.OUTDOORS.keys())
		labels.append('工作台')
		labels.append_array(Supplies.LABELS)
	else: labels = town.travel.REGIONS if world_view else town.minimap.points.keys()
	if shrine and not world_view: shrine_stride = mini(44,370/ceili(labels.size()*.5))
	for i in labels.size():
		var node = Button.new()
		var at = Vector2(820,164+i*46)
		if world_view:
			at = STOPS[i]+Vector2(28,-23)
			var here = i == town.travel.current()
			node.disabled = town.precinct.other and not here
			node.text = labels[i]+('  ·  所在地' if here else ('  ·  未开放' if node.disabled else '  ·  传送'))
		else:
			node.text = labels[i]
			var kind = Supplies.LABELS.find(labels[i])
			if street:
				at = Vector2(704+(i%2)*215,190+((i%PAGE_SIZE)/2)*39)
				node.add_theme_font_size_override('font_size',17)
				if labels[i] in town.minimap.addresses:
					var lot = town.minimap.addresses[labels[i]]
					node.add_theme_color_override('font_color',Minimap.LOT_COLORS[lot.kind])
					if lot.stall:
						node.text += ' · '+['售','收','制',''][lot.stall.kind]+lot.stall.item
						node.add_theme_font_size_override('font_size',15)
				elif labels[i] in town.minimap.gates:
					node.add_theme_color_override('font_color',Minimap.GATE)
			elif shrine:
				at = Vector2(704+(i%2)*215,190+(i/2)*shrine_stride)
				node.add_theme_font_size_override('font_size',17)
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
		var height = 32 if hill else 42
		if street or (shrine and not world_view):
			width = 208
			height = 35 if street else shrine_stride-4
			node.clip_text = true
			node.tooltip_text = node.text
		if street: node.hide()
		if not node.disabled:
			node.mouse_default_cursor_shape = CURSOR_POINTING_HAND
			node.mouse_entered.connect(point_to.bind(i))
		node.position = at
		node.size = Vector2(width,height)
		node.focus_mode = FOCUS_NONE
		node.pressed.connect(choose.bind(i))
		add_child(node)
		choices.append(node)
	if world_view:
		selected = 1 if town.travel.current() == 0 and not town.precinct.other else 0
	else: selected = maxi(0,labels.find(town.minimap.objective))
	if selection >= 0 and not choices[selection].disabled: selected = selection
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
	for i in tabs.size(): tabs[i].disabled = i+1 == town.minimap.district and not overview
	queue_redraw()

func turn_page(step: int):
	var page = posmod(selected / PAGE_SIZE+step,ceili(float(labels.size())/PAGE_SIZE))
	select(page*PAGE_SIZE-selected)

func point_to(i: int):
	if selected != i: select(i-selected)

func select(step: int):
	if step: town.sounds.play('tick')
	choices[selected].remove_theme_stylebox_override('normal')
	choices[selected].remove_theme_stylebox_override('hover')
	if step:
		selected = posmod(selected+step,choices.size())
		while choices[selected].disabled: selected = posmod(selected+signi(step),choices.size())
	choices[selected].add_theme_stylebox_override('normal',mark)
	choices[selected].add_theme_stylebox_override('hover',mark)
	if town.mystery and not world_view: show_page()
	if not world_view: town.minimap.redraw_markers()
	queue_redraw()

func choose(index: int):
	if choices[index].disabled: return
	if world_view:
		if index == town.travel.current():
			toggle_world()
			return
		_dismiss()
		town.travel.go(index)
	else:
		var label = labels[index]
		town.minimap.guide(label,town.minimap.points[label])

func stop_route():
	town.minimap.stop()
	town.sounds.play('cancel')
	_dismiss()

func key(code: int):
	match code:
		KEY_M:
			close()
			return
		KEY_ESCAPE:
			back()
			return
		KEY_TAB,KEY_Q,KEY_E:
			toggle_world()
			return
		KEY_R:
			if quick_travel.visible: open_travel()
			elif $Overview.visible: toggle_overview()
			return
	if town.mystery and not world_view:
		if code in [KEY_BRACKETLEFT,KEY_BRACKETRIGHT] or (overview and code in [KEY_LEFT,KEY_RIGHT,KEY_UP,KEY_DOWN]):
			var step = -1 if code in [KEY_BRACKETLEFT,KEY_LEFT,KEY_UP] else 1
			if not $Districts.visible: return
			town.minimap.destinations(1+posmod(town.minimap.district-1+step,tabs.size()))
			rebuild()
			return
		if overview and code in [KEY_ENTER,KEY_SPACE,KEY_F]:
			toggle_overview()
			return
	match code:
		KEY_LEFT: select(-1)
		KEY_RIGHT: select(1)
		KEY_UP,KEY_DOWN:
			var step = -1 if code == KEY_UP else 1
			if not world_view and (town.mystery or town.precinct.active):
				var column = selected%2
				var rows = (labels.size()+1-column)/2
				var next = posmod(selected/2+step,rows)*2+column
				select(next-selected)
				return
			var grid = labels.size()-Supplies.LABELS.size()
			if not world_view and not town.mystery and not town.precinct.active and selected < grid:
				var next = selected+step*2
				if next >= 0 and next < grid:
					select(step*2)
					return
				select((-1 if step < 0 else grid)-selected)
				return
			select(step)
		KEY_ENTER,KEY_SPACE,KEY_F: choose(selected)
		KEY_X:
			if cancel.visible: stop_route()

# Buttons consume GUI mouse events, including a right click over their label.
func _input(event):
	if visible and event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_RIGHT:
		get_viewport().set_input_as_handled()
		back()

func _gui_input(event):
	if not event is InputEventMouseButton or not event.pressed: return
	if event.button_index == MOUSE_BUTTON_RIGHT: back()
	elif overview and event.button_index == MOUSE_BUTTON_LEFT and Rect2(704,246,423,tabs.size()*35).has_point(event.position):
		section(1+floori((event.position.y-246)/35))
	elif world_view and event.button_index == MOUSE_BUTTON_LEFT:
		for i in STOPS.size():
			if event.position.distance_to(STOPS[i]) < 26: choose(i)

func text(at: Vector2,value: String,px: int,color = Paper.PINE):
	draw_string(get_theme_default_font(),at,value,HORIZONTAL_ALIGNMENT_LEFT,-1,px,color)

func _draw():
	var pad = town.pad.active
	var switch_key = Bindings.pair(&'inventory',&'switch_area',true) if pad else Bindings.label(&'notebook',false)+' / '+Bindings.pair(&'rotate_left',&'rotate_right',false)
	var action_key = Bindings.label(&'adjust_width' if pad else &'rotate_piece',pad)
	global_map.text = '%s   %s' % [switch_key,'本地地图' if world_view else '全局地图']
	quick_travel.text = action_key+'   快速路引'
	$Overview.text = action_key+('   片区详图' if overview else '   住宅区总览')
	close_button.text = Bindings.label(&'map',pad)+'   关闭地图'
	Paper.page(self,Rect2(120,54,1040,612))
	var title = '北山地图'
	var scope = '本地 · 北山'
	if world_view:
		title = '全局大地图'
		scope = '鸣坂 · 区域索引'
	elif town.precinct.active:
		title = '正殿' if town.precinct.inside else ('里世界' if town.precinct.other else '御神道')
	elif town.mystery:
		title = '住宅区总览' if overview else Minimap.ZONES[town.minimap.district]
		scope = '本地 · '+town.travel.REGIONS[town.travel.current()]
	text(Vector2(172,82),scope,14,Paper.RUST)
	text(Vector2(172,113),title,30)
	draw_line(Vector2(172,129),Vector2(1127,129),Paper.RULE)
	if world_view: draw_regions()
	else:
		draw_line(Vector2(693,143),Vector2(693,604),Paper.RULE)
		if town.mystery: draw_directory()
		elif town.precinct.active:
			text(Vector2(704,170),'步行导航',20)
			var label = labels[selected]
			var distance = roundi(town.player.distance_to(town.minimap.points[label]))
			text(Vector2(923,170),'直线距离  ·  %d 米' % distance,17,Paper.RUST)
		else:
			text(Vector2(791,151),'导航目的地',18)
			text(Vector2(820,383),'资源  ·  可采点数 / 总数',17,Paper.RUST)
		if cancel.visible: cancel.text = Bindings.label(&'build' if pad else &'delete_marker',pad)+'   停止导航至'+town.minimap.target
	draw_line(Vector2(172,615),Vector2(1127,615),Paper.RULE)
	var accept = Bindings.label(&'interact' if pad else &'confirm',pad)
	var cancel_key = Bindings.label(&'cancel',pad)
	var hint = '方向键选择    '+accept+' 确认    '+cancel_key+(' 返回' if pad else ' / 右键返回')
	text(Vector2(172,642),hint,17,INK)
	var tip = ''
	if world_view:
		if town.precinct.other: tip = '回到表世界后可切换地区'
		elif town.street_visit: tip = '试玩模式 · 不存档'
		else: tip = '选择所在地区查看本地地图'
	elif $Districts.visible:
		var keys = Bindings.pair(&'previous_item',&'next_item',true) if pad else Bindings.pair(&'lower_sill',&'raise_sill',false,' / ')
		tip = keys+'   切换片区　·　跨区请用全局地图'
	elif town.mystery:
		tip = '本地步行导航　·　跨区请用全局地图传送'
	else:
		tip = '选择目的地或点击地图标记，开始步行导航'
	text(Vector2(704,642),tip,17)

func draw_directory():
	var map = town.minimap
	if overview:
		text(Vector2(706,226),'片区索引　 /　点击地图查看详图',19)
		for i in tabs.size():
			var at = Vector2(704,246+i*35)
			if map.district == i+1: draw_rect(Rect2(at,Vector2(423,34)),Paper.TAN)
			draw_rect(Rect2(at+Vector2(9,10),Vector2(18,18)),Minimap.QUARTERS[i+1])
			text(at+Vector2(40,26),Minimap.ZONES[i+1],18,INK)
			text(at+Vector2(152,26),summaries[i],17)
		text(Vector2(715,492),'所在片区　/　'+Minimap.ZONES[Minimap.zone(town.player)],18,Paper.RUST)
	else:
		text(Vector2(835,494),'%d / %d 页　·　%d 处' % [selected/PAGE_SIZE+1,ceili(float(labels.size())/PAGE_SIZE),labels.size()],17,INK)
		if map.district: text(Vector2(708,537),'快速定位',16,INK)
	if overview or not map.district:
		var i = 0
		for kind in Minimap.LOT_COLORS:
			var at = Vector2(708+62*i,523)
			draw_rect(Rect2(at,Vector2(14,14)),Minimap.Art.TILE[kind])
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
	if not panorama:
		panorama = ImageTexture.create_from_image(Panorama.paint())
		texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
	draw_rect(land.grow(3),Minimap.Art.INK)
	draw_texture_rect(panorama,land,false)
	for i in STOPS.size():
		var at = STOPS[i]
		var tint = Minimap.MINT if i == town.travel.current() else GOLD
		draw_circle(at,17,Minimap.Art.INK)
		draw_circle(at,14,tint,false,2)
		draw_colored_polygon(PackedVector2Array([at+Vector2.UP*9,at+Vector2.RIGHT*7,at+Vector2.DOWN*9,at+Vector2.LEFT*7]),tint)
		if selected == i:
			draw_circle(at,22,Minimap.Art.INK,false,6)
			draw_circle(at,22,GOLD,false,3)
		var caption = at+Vector2(28,22)
		draw_rect(Rect2(caption,Vector2(220,28)),Color('202e39ed'))
		draw_rect(Rect2(caption,Vector2(3,28)),tint)
		text(caption+Vector2(8,20),LANDMARKS[i],16,Paper.SHEET)
	draw_rect(Rect2(1033,154,60,30),Minimap.Art.INK)
	text(Vector2(1042,176),'↑ 北',18,GOLD)
