extends Control

const Supplies = preload('res://supplies.gd')
const GOLD = Color('ffda82')
const MINT = Color('75ffdf')
const INK = Color('222432')
const REGIONS = ['北山','商店街']
const STOPS = [Vector2(396,240),Vector2(750,460)]
var town
var world_view = false
var selected = 0
var choices: Array[Button] = []
var labels: Array = []
var switcher = Button.new()
var close_button = Button.new()
var cancel = Button.new()

func button(node: Button,at: Vector2,extent: Vector2,callback: Callable):
	node.position = at
	node.size = extent
	node.focus_mode = FOCUS_NONE
	node.add_theme_font_size_override('font_size',18)
	node.pressed.connect(callback)
	add_child(node)

func _ready():
	size = Vector2(1280,720)
	button(switcher,Vector2(706,76),Vector2(226,44),flip)
	button(close_button,Vector2(948,76),Vector2(160,44),close)
	button(cancel,Vector2(820,563),Vector2(280,42),stop_route)
	cancel.text = '停止导航'
	hide()

func open():
	world_view = false
	town.story.calendar = false
	show()
	town.minimap.reparent(self,false)
	town.minimap.position = Vector2(172,143)
	town.minimap.scale = Vector2.ONE*1.84
	rebuild()

func close():
	town.sounds.play('cancel')
	_dismiss()

func _dismiss():
	var map = town.minimap
	map.reparent(town.hud,false)
	map.position = map.CORNER
	map.scale = Vector2.ONE
	map.show()
	map.queue_redraw()
	hide()

func flip():
	world_view = not world_view
	rebuild()

func rebuild():
	town.sounds.play('page')
	town.minimap.visible = not world_view
	town.minimap.queue_redraw()
	cancel.visible = not world_view and not town.minimap.route.is_empty()
	for node in choices:
		remove_child(node)
		node.queue_free()
	choices.clear()
	var hill = not world_view and not town.mystery
	if hill:
		town.minimap.update_resources()
		labels = ['储物','卖货','农田',town.minimap.home_label]
		labels.append_array(Supplies.LABELS)
	else: labels = REGIONS if world_view else town.minimap.points.keys()
	for i in labels.size():
		var node = Button.new()
		var at = Vector2(820,164+i*46)
		if world_view:
			at = STOPS[i]+Vector2(28,-23)
			node.text = labels[i]+('  ·  所在地' if i == int(town.mystery) else '  ·  前往')
		else:
			node.text = labels[i]
			var kind = Supplies.LABELS.find(labels[i])
			if kind >= 0:
				at.y += 30
				var count = town.supplies.remaining(kind)
				node.disabled = count == 0
				node.text += '    %d / %d' % [count,Supplies.KINDS.count(kind)]
				if node.disabled: node.text += '  ·  采尽'
			if labels[i] == town.minimap.objective: node.text += '  ·  推荐'
		button(node,at,Vector2(220 if world_view else 280,44 if world_view else 40),choose.bind(i))
		choices.append(node)
	selected = 1-int(town.mystery) if world_view else labels.find(town.minimap.objective)
	select(0)

func select(step: int):
	if step: town.sounds.play('tick')
	choices[selected].self_modulate = Color.WHITE
	if step:
		selected = posmod(selected+step,choices.size())
		while choices[selected].disabled: selected = posmod(selected+step,choices.size())
	choices[selected].self_modulate = GOLD
	queue_redraw()

func choose(index: int):
	if world_view:
		if index == int(town.mystery):
			flip()
			return
		_dismiss()
		town.key(KEY_TAB)
	else:
		if choices[index].disabled: return
		var label = labels[index]
		town.minimap.guide(label,town.minimap.points[label])

func stop_route():
	town.minimap.stop()
	close()

func key(code: int):
	match code:
		KEY_M: close()
		KEY_ESCAPE:
			if world_view and town.pad.active: flip()
			else: close()
		KEY_TAB: flip()
		KEY_LEFT,KEY_UP: select(-1)
		KEY_RIGHT,KEY_DOWN: select(1)
		KEY_ENTER,KEY_SPACE,KEY_F: choose(selected)
		KEY_X:
			if cancel.visible: stop_route()

func _gui_input(event):
	if not event is InputEventMouseButton or not event.pressed: return
	if event.button_index == MOUSE_BUTTON_RIGHT: key(KEY_ESCAPE)
	elif world_view and event.button_index == MOUSE_BUTTON_LEFT:
		for i in STOPS.size():
			if event.position.distance_to(STOPS[i]) < 26: choose(i)

func text(at: Vector2,value: String,px: int,color = GOLD):
	draw_string(get_theme_default_font(),at,value,HORIZONTAL_ALIGNMENT_LEFT,-1,px,color)

func _draw():
	var pad = town.pad.active
	switcher.text = ('Y' if pad else 'Tab')+('   返回区域地图' if world_view else '   全局大地图')
	close_button.text = ('L3' if pad else 'Esc')+'   关闭'
	draw_rect(Rect2(Vector2.ZERO,size),Color('101323bd'))
	draw_rect(Rect2(142,54,996,612),INK)
	draw_rect(Rect2(142,54,996,612),Color('cfa469'),false,2)
	text(Vector2(174,108),'鸣坂  /  '+('全局大地图' if world_view else REGIONS[int(town.mystery)]+'区域地图'),26)
	if world_view: draw_regions()
	else:
		text(Vector2(820,154),'选择导航地点',18)
		if not town.mystery: text(Vector2(820,368),'资源  ·  剩余点数  /  每日恢复',17)
		if cancel.visible: cancel.text = ('X' if pad else 'Delete')+'   停止导航至'+town.minimap.target
	var hint = '方向键选目标     '+('A 选择     B 返回' if pad else '空格 / Enter 选择     Tab 切地图     Esc 关闭')
	text(Vector2(174,640),hint,17,Color.WHITE)
	text(Vector2(790,640),'跨区保留各地进度与位置' if world_view else '点击地图任意空地即可寻路',17)

func draw_regions():
	var land = Rect2(172,142,936,462)
	draw_rect(land,Color('516b5e'))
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
	var road = PackedVector2Array([STOPS[0],Vector2(396,311),Vector2(554,311),Vector2(622,460),STOPS[1]])
	draw_polyline(road,INK,15,true)
	draw_polyline(road,Color('d5b689'),9,true)
	for i in STOPS.size():
		var at = STOPS[i]
		draw_circle(at,18,INK)
		draw_circle(at,10,MINT if i == int(town.mystery) else GOLD)
		if selected == i: draw_circle(at,23,GOLD,false,2,true)
		text(at+Vector2(32,48),'宅地  /  农田' if i == 0 else '商店街  /  调查',16,Color.WHITE)
	text(Vector2(1030,179),'↑ 北',18)
