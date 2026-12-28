extends Control

const Street = preload('res://street.gd')
const Cabin = preload('res://cabin.gd')
const Fields = preload('res://fields.gd')
const Supplies = preload('res://supplies.gd')
const CORNER = Vector2(972,140)
const SCALE = 16.0
const CENTER = Vector2(140,122)
const GOLD = Color('ffda82')
const INK = Color('222432')
const MINT = Color('75ffdf')
var town
var points = {}
var objective = ''
var target = ''
var route = PackedVector2Array()
var status = ''
var last_player = Vector2.INF
var last_level = -1
var last_angle = INF
var last_pad = false

func _ready():
	position = CORNER
	size = Vector2(280,250)
	mouse_default_cursor_shape = CURSOR_POINTING_HAND

func refresh():
	stop()
	if town.mystery:
		points = {'奈绪':town.story.nao(),'钢琴':Street.PIANO,'源叔':Street.GEN,'秋':Street.AKI}
		objective = {'search':'钢琴','lamp':'源叔','runner':'秋'}.get(town.story.state,'奈绪')
	else:
		points = {'储物':Fields.CHESTS[1],'卖货':Fields.CHESTS[0],'农田':Vector2(3.5,.5),'木材':Supplies.POINTS[0],'石材':Supplies.POINTS[1],'玻璃':Supplies.POINTS[2]}
		objective = '宅地'
		var home = Cabin.SITE_BOUNDS.get_center()
		for item in town.cabin.parts:
			if item.level or item.kind not in [Cabin.DOOR,Cabin.BOARD]: continue
			if objective == '宅地' or item.kind == Cabin.DOOR:
				home = item.bounds().get_center()
				objective = '家门' if item.kind == Cabin.DOOR else '新家'
			if item.kind == Cabin.DOOR: break
		points[objective] = home
	queue_redraw()

func sync(modal: bool):
	if town.atlas.visible:
		if last_pad != town.pad.active: town.atlas.queue_redraw()
	else: visible = not modal and not (town.mystery and town.story.calendar)
	var level = town.cabin.level if town.cabin.editing else town.cabin.visible_level
	if last_player != town.player or last_angle != town.angle or last_level != level or last_pad != town.pad.active:
		last_player = town.player
		last_angle = town.angle
		last_level = level
		last_pad = town.pad.active
		queue_redraw()

func pixel(p: Vector2) -> Vector2:
	return CENTER + (p - (Vector2(0,.9) if town.mystery else Vector2.ZERO))*SCALE

func area(bounds: Rect2,color: Color):
	draw_rect(Rect2(pixel(bounds.position),bounds.size*SCALE),color)

func caption(at: Vector2,text: String,color: Color,width: float):
	draw_string(get_theme_default_font(),at,text,HORIZONTAL_ALIGNMENT_CENTER,width,14,color)

func _draw():
	draw_rect(Rect2(Vector2.ZERO,size),Color('222432f2'))
	draw_rect(Rect2(Vector2.ZERO,size),Color('cfa469'),false,2)
	var title = '商店街' if town.mystery else '北山  ·  %d 层' % (last_level+1)
	caption(Vector2(10,22),title+'                         ↑ 北',GOLD,260)
	if town.mystery:
		area(town.STREET_BOUNDS,Color('76645c'))
		area(Rect2(-7.5,-.8,15,2),Color('a58a6b'))
		area(Rect2(-4,3.025,8,1.3),Color('ae7451'))
		area(town.PIANO_BOUNDS,INK)
	else:
		area(town.FARM_BOUNDS,Color('476653'))
		area(Cabin.SITE_BOUNDS,Color('6e795b'))
		area(Rect2(-1,-5.5,2,10.65),Color('aa9068'))
		area(Fields.BEDS,Color('885e44'))
		for part in town.cabin.parts:
			if part.level == last_level and part.kind == Cabin.BOARD: area(part.bounds(),Color('d5ad76'))
		for part in town.cabin.parts:
			if part.level != last_level or part.kind in [Cabin.BOARD,Cabin.ROOF,Cabin.WINDOW]: continue
			area(part.bounds(),MINT if part.opened or part.kind == Cabin.STAIRS else INK)
	var prev = pixel(town.player)
	for i in range(route.size()-1,-1,-1):
		var next = pixel(route[i])
		draw_line(prev,next,GOLD,3)
		prev = next
	for label in points:
		var at = pixel(points[label])
		var color = GOLD if label == (target if target else objective) else Color.WHITE
		draw_circle(at,5,INK)
		draw_circle(at,3,color)
		var y = 8 if at.y < 52 else -23
		draw_rect(Rect2(at+Vector2(-16,y),Vector2(32,18)),INK)
		caption(at+Vector2(-16,y+14),label,color,32)
	var here = pixel(town.player)
	draw_circle(here,7,INK)
	draw_circle(here,5,MINT)
	draw_line(here,here+Vector2.UP.rotated(-town.angle)*12,MINT,3)
	var key_name = 'L3' if town.pad.active else 'M'
	var hint = key_name+' 地图  ·  点击选点'
	if town.cabin.editing: hint = '施工预览  ·  确认后自动导航'
	elif route: hint = '前往'+target+'  ·  '+key_name+' 地图'
	elif status: hint = status+'  ·  '+key_name+' 地图'
	if town.atlas.visible: hint = '青点 当前位置  ·  金线 路线'
	caption(Vector2(6,238),hint,GOLD,268)

func _gui_input(event):
	if not event is InputEventMouseButton or not event.pressed: return
	if town.cabin.editing or town.pending.is_valid() or (town.mystery and town.story.text): return
	if event.button_index == MOUSE_BUTTON_RIGHT:
		if town.atlas.visible:
			town.atlas.close()
			return
		if route or status: town.sounds.play('cancel')
		stop()
	elif event.button_index == MOUSE_BUTTON_LEFT:
		if not town.atlas.visible and (event.position.y < 30 or event.position.y > 214):
			town.key(KEY_M)
			return
		var p = (event.position-pixel(Vector2.ZERO))/SCALE
		for label in points:
			var at = pixel(points[label])
			var offset = event.position-at
			if offset.length() < 10 or Rect2(-16,8 if at.y < 52 else -23,32,18).has_point(offset):
				guide(label,points[label])
				return
		var bounds = town.STREET_BOUNDS if town.mystery else town.FARM_BOUNDS
		if bounds.has_point(p): guide('标记点',p)

func stop(message = ''):
	route.clear()
	target = ''
	status = message
	queue_redraw()

func guide(label: String,goal: Vector2):
	if town.atlas.visible: town.atlas._dismiss()
	stop()
	target = label
	var radius = .23 if label == '标记点' else .85
	if label == '新家': radius = .56
	if not find_path(goal,radius):
		town.sounds.play('error')
		stop('没有可通行路线')
	else:
		town.sounds.play('select')
		if not route: stop('已到达'+target)

func reached(p: Vector2,goal: Vector2,radius: float) -> bool:
	if p.distance_squared_to(goal) > radius*radius: return false
	if target in ['储物','卖货']:
		return town.farm.action(p) == 'chest' and town.farm.target_point(p) == goal
	return true

# Probe the shared geometry without moving the player. Stair exits can
# reach the same map coordinates on a different floor.
func find_path(goal: Vector2,radius: float) -> bool:
	var probe = Cabin.new()
	probe.parts = town.cabin.parts
	var start = Vector3i(0,0,0 if town.mystery else town.cabin.storey)
	var frontier: Array[Vector3i] = [start]
	var parent = {start:start}
	var ramps = {start:null if town.mystery else town.cabin.ramp}
	var head = 0
	while head < frontier.size():
		var cell = frontier[head]
		head += 1
		var p = town.player+Vector2(cell.x,cell.y)*Cabin.CELL
		if cell.z == 0 and not ramps[cell] and reached(p,goal,radius):
			while cell != start:
				route.append(town.player+Vector2(cell.x,cell.y)*Cabin.CELL)
				cell = parent[cell]
			return true
		for dir in [Vector3i.LEFT,Vector3i.RIGHT,Vector3i.UP,Vector3i.DOWN]:
			var next = cell+dir
			if not ramps[cell] and parent.has(next): continue
			var q = town.player+Vector2(next.x,next.y)*Cabin.CELL
			probe.storey = cell.z
			probe.ramp = ramps[cell]
			probe.last_position = p
			if not town.passable(q,p,probe): continue
			if not town.mystery:
				probe.step_to(q)
				next.z = probe.storey
			if parent.has(next): continue
			parent[next] = cell
			ramps[next] = probe.ramp
			frontier.append(next)
	return false

func advance(delta: float):
	var left = delta*town.WALK_SPEED
	while route and left > .00001:
		var point = route[-1]
		var offset = point-town.player
		var length = minf(left,offset.length())
		town.walk(offset.rotated(town.quarter*PI/2),length/town.WALK_SPEED)
		left -= length
		if town.player.is_equal_approx(point) or town.player.distance_squared_to(point) < .00000001:
			route.remove_at(route.size()-1)
			if not route:
				town.sounds.play('select')
				stop('已到达'+target)
		elif length >= offset.length():
			town.sounds.play('error')
			stop('路线受阻')
