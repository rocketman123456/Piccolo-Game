extends Control

const Street = preload('res://street.gd')
const Cabin = preload('res://cabin.gd')
const Supplies = preload('res://supplies.gd')
const Scenery = preload('res://scenery.gd')
const Paper = preload('res://paper.gd')
const Mountain = preload('res://mountain.gd')
static var relief: ImageTexture
const RESOURCE_COLORS = [Color('994522'),Color('554f76'),Color('106078'),Color('376126')]
var captions = {}
const Plan = preload('res://estate_plan.gd')
const ZONES = Plan.ZONES
const LOT_COLORS = {'shop':Paper.RUST,'villa':Color('506b95'),'flat':Paper.PINE,'civic':Color('815673')}
const QUARTERS = [Color('dfcaa8'),Color('b5c9a5'),Color('c5cba1'),Color('a7c7bc'),Color('d9beac'),Color('bed0b2')]
const GATE = Color('176964')
var overview := false
var street_frame: Rect2
var gates := {}
var gate_target := false
var addresses := {}
var district := 0
var doors := {}

static func zone(p: Vector2) -> int:
	return Plan.zone(p)

func destinations(section: int):
	district = section
	points = {}
	gates = Plan.gates(section) if section else {}
	points.merge(gates)
	if section == Plan.HONMACHI: points.merge(Street.Honmachi.SIGHTS)
	if section == 0:
		points.merge({'奈绪':town.story.nao(),'钢琴':Street.PIANO,'源叔':town.story.point('源叔'),'秋':town.story.point('秋')})
		points.merge(Street.SIGHTS)
	for sites in [Street.Yard.SIGHTS,Street.Parks.SIGHTS]:
		for label in sites:
			if zone(sites[label]) == section: points[label] = sites[label]
	for lot in Plan.lots():
		if lot.section == section: points[lot.title] = lot.door
	frame_street()

func frame_street():
	overview = town.atlas.visible and town.atlas.overview
	if not town.atlas.visible:
		_follow(town.player)
		redraw_markers()
		queue_redraw()
		return
	street_frame = Plan.DISTRICT if overview else (_span(district) if district else Street.WEST)
	map_scale = minf(266.0/street_frame.size.x,196.0/street_frame.size.y)
	origin = Vector2(140,124)-street_frame.get_center()*map_scale
	player_pin.visible = street_frame.has_point(town.player)
	player_pin.position = pixel(town.player)
	redraw_markers()
	queue_redraw()
const CENTER = Vector2(140,124)
const GOLD = Paper.GOLD
const INK = Paper.INK
const MINT = Color('54e1c7')
var town
var points = {}
var map_scale = 1.0
var origin = Vector2.ZERO
var objective = ''
var home_label = ''
var resource_goal := -1
var target = ''
var route = PackedVector2Array()
var destination := Vector2.ZERO
var reroutes := 0
var status = ''
var last_player = Vector2.INF
var last_level = -1
var last_pad = false
@onready var window: Control = $Window
@onready var terrain: Node2D = $Window/Terrain
@onready var markers: Node2D = $Window/Markers
@onready var hint_line: Node2D = $Hint
var terrain_origin := Vector2.ZERO
var marker_origin := Vector2.ZERO
@onready var player_pin: Node2D = $Player

func _ready():
	terrain.draw.connect(_draw_terrain)
	hint_line.draw.connect(_draw_hint)
	markers.draw.connect(_draw_markers)
	player_pin.draw.connect(_draw_player)
	if town: town.supplies.changed.connect(resources_changed)

func _draw_player():
	if not town: return
	player_pin.draw_circle(Vector2.ZERO,7,INK)
	player_pin.draw_circle(Vector2.ZERO,5,MINT)
	player_pin.draw_line(Vector2.ZERO,Vector2.UP*12,MINT,3)

func redraw_markers():
	markers.queue_redraw()
	hint_line.queue_redraw()

# Pan retained draw lists inside the paper frame, not the title, pin or controls.
func _follow(center: Vector2):
	map_scale = 5.0 if town.mystery or (town.precinct.active and not town.precinct.inside) else 10.0
	origin = CENTER-center*map_scale
	street_frame = Rect2((window.position-origin)/map_scale,window.size/map_scale)
	terrain.position = origin-terrain_origin-window.position
	markers.position = origin-marker_origin-window.position
	player_pin.show()
	player_pin.position = CENTER

func refresh(cancel_route = true):
	if cancel_route: stop()
	var bounds = town.STREET_BOUNDS
	player_pin.show()
	if town.precinct.active: bounds = town.cabin.lot_bounds if town.precinct.inside or town.cabin.editing else town.precinct.bounds()
	elif not town.mystery: bounds = town.world.CAMP
	map_scale = minf(260.0/bounds.size.x,180.0/bounds.size.y)
	origin = CENTER-bounds.get_center()*map_scale
	if town.precinct.active:
		points = town.precinct.HALL if town.cabin.editing else town.precinct.points()
		objective = '正门' if town.precinct.inside else '御神镜'
	elif town.mystery:
		if doors.is_empty():
			for lot in Plan.lots():
				doors[lot.title] = lot.door
				addresses[lot.title] = lot
		destinations(zone(town.player))
		objective = town.story.objective_target()
	else:
		town.configure_map(self)
	if not town.atlas.visible: _follow(town.player)
	layout_labels()
	player_pin.position = pixel(town.player)
	redraw_markers()
	queue_redraw()

func update_resources():
	if town.mystery or town.precinct.active: return
	objective = home_label
	var distance := INF
	for kind in Supplies.LABELS.size():
		var label = Supplies.LABELS[kind]
		var i: int = resource_goal if target == label else town.supplies.nearest_available(kind,town.player)
		if i < 0:
			points.erase(label)
			continue
		var p: Vector2 = town.supplies.points[i]
		points[label] = p
		var d := p.distance_squared_to(town.player)
		if d < distance:
			distance = d
			objective = label

func resources_changed():
	if town.mystery or town.precinct.active: return
	if resource_goal >= 0 and not town.supplies.available(resource_goal): stop()
	update_resources()
	if town.atlas.visible and not town.atlas.world_view: town.atlas.rebuild()
	redraw_markers()

func sync(modal: bool):
	if town.atlas.visible:
		if last_pad != town.pad.active: town.atlas.queue_redraw()
	else: visible = not modal and not (town.mystery and town.story.calendar)
	if not is_visible_in_tree():
		last_pad = town.pad.active
		return
	if last_pad != town.pad.active:
		last_pad = town.pad.active
		redraw_markers()
	var level = town.cabin.level if town.cabin.editing else town.cabin.visible_level
	if town.mystery:
		level = town.world.shops.active.visible_level if town.world.shops.active else 0
		if not town.atlas.visible and district != zone(town.player): destinations(zone(town.player))
	if last_level != level:
		last_level = level
		queue_redraw()
	if player_pin.rotation != -town.camera.angle: player_pin.rotation = -town.camera.angle
	if not town.atlas.visible:
		var foot: Vector3 = town.feet[0]
		var center = Vector2(foot.x,foot.z) if town.gait else town.player
		if center != street_frame.get_center(): _follow(center)
	if last_player == town.player: return
	last_player = town.player
	if town.atlas.visible: player_pin.position = pixel(last_player)
	if route: redraw_markers()
	if town.mystery or town.precinct.active: return
	var previous = points.get(objective)
	update_resources()
	if not target and previous != points.get(objective): redraw_markers()

func pixel(p: Vector2) -> Vector2:
	return origin+p*map_scale

func area(bounds: Rect2,color: Color):
	terrain.draw_rect(Rect2(pixel(bounds.position),bounds.size*map_scale),color)

func caption(at: Vector2,text: String,color: Color,width: float):
	draw_string(get_theme_default_font(),at,text,HORIZONTAL_ALIGNMENT_CENTER,width,14,color)

func layout_labels():
	captions.clear()
	if town.mystery: return
	if not town.atlas.visible:
		for label in points:
			if label not in Supplies.LABELS:
				var width = label.length()*12+6
				captions[label] = Rect2(-width*.5,-23,width,16)
		return
	var dots = []
	for name in points: dots.append(pixel(points[name]))
	if not town.mystery and not town.precinct.active:
		for i in town.supplies.points.size():
			if town.supplies.available(i): dots.append(pixel(town.supplies.points[i]))
	for label in points:
		if label in Supplies.LABELS: continue
		var at = pixel(points[label])
		var extent = Vector2(label.length()*14+6,18)
		var best = INF
		for y in range(31,199,5):
			for x in range(4,277-int(extent.x),6):
				var rect = Rect2(Vector2(x,y),extent)
				var score = at.distance_squared_to(rect.get_center())
				if score >= best: continue
				var padded = rect.grow(1)
				for other in captions:
					if padded.intersects(captions[other]): score = INF; break
				if score >= best: continue
				var margin = rect.grow(4)
				for dot in dots:
					if margin.has_point(dot): score += 1750
				if score < best:
					best = score
					captions[label] = rect

# A cached ink wash in 4 m bands follows the actual mountain, including
# the side ridges. Reuse it in both worlds, tinting only the paper below.
func draw_mountain():
	var bounds: Rect2 = town.precinct.bounds()
	if not relief:
		var image = Image.create(150,150,false,Image.FORMAT_RGBA8)
		for j in image.get_height():
			for i in image.get_width():
				var p = bounds.position+Vector2(i,j)
				if Mountain.pool(int(p.x),int(p.y)):
					image.set_pixel(i,j,Color('548fa6'))
					continue
				var band = floorf((Mountain.height(p.x,p.y)+16)/4)
				var tint = Paper.PINE if Mountain.walkable(p) else Paper.INK
				image.set_pixel(i,j,Color(tint,clampf(.48-.035*band,.08,.6)))
		relief = ImageTexture.create_from_image(image)
	terrain.draw_texture_rect(relief,Rect2(pixel(bounds.position),bounds.size*map_scale),false)
	if town.wild:
		var river = PackedVector2Array()
		for z in range(-69,75): river.append(pixel(Vector2(Mountain.river_x(z),z)))
		terrain.draw_polyline(river,Color('548fa6'),4*map_scale,true)
		for site in ['西山旧矿洞','东山采石场']:
			var at = pixel(town.wild.mines.STOPS[site])
			terrain.draw_colored_polygon(PackedVector2Array([at+Vector2(-4,2),at+Vector2(0,-5),at+Vector2(4,2)]),Paper.INK)
	for path in Mountain.BRANCHES.values():
		var end = path.back()
		terrain.draw_circle(pixel(Vector2(end.x,end.z)),5.8,Paper.TAN)
		_draw_path(path,1.5,Paper.TAN)
	for path in Mountain.RIMS: _draw_path(path,1.5,Paper.TAN)
	_draw_path(Mountain.MAIN,3.5,Paper.SHEET)
	terrain.draw_rect(Rect2(pixel(Vector2(-10,-13)),Vector2(20,13)*map_scale),Paper.PINE,false,1)

func _draw_path(path: Array,width: float,color: Color):
	var line = PackedVector2Array()
	for v in path: line.append(pixel(Vector2(v.x,v.z)))
	terrain.draw_polyline(line,Paper.PINE,width+1,true)
	terrain.draw_polyline(line,color,width,true)

func _draw():
	draw_rect(Rect2(Vector2.ZERO,size),Paper.SHEET)
	draw_rect(Rect2(Vector2.ZERO,size),Paper.RULE,false,2)
	if not town: return
	var title = ZONES[district] if town.mystery else '北山  ·  %d 层' % (last_level+1)
	if town.mystery and overview: title = '街区总览'
	if town.precinct.active: title = '殿内' if town.precinct.inside else ('神域 · 150 × 150 米' if town.atlas.visible else '神域 · 周边')
	caption(Vector2(10,22),title+'                         ↑ 北',Paper.PINE,260)
	terrain.queue_redraw()

func _draw_terrain():
	if not town: return
	terrain_origin = origin
	terrain.position = -window.position
	if town.precinct.active:
		var local = town.precinct.inside or town.cabin.editing
		area(town.cabin.lot_bounds if local else town.precinct.bounds(),Color('b2aec9') if town.precinct.other else Paper.SAGE)
		if not local: draw_mountain()
	elif town.mystery:
		_draw_street()
	if not town.mystery and (not town.precinct.active or town.precinct.inside or town.cabin.editing):
		for part in town.cabin.parts:
			if part.level == last_level and part.kind == Cabin.BOARD: area(part.bounds(),Color('d5ad76'))
		for part in town.cabin.parts:
			if part.level != last_level or part.kind in [Cabin.BOARD,Cabin.ROOF,Cabin.WINDOW]: continue
			area(part.bounds(),MINT if part.opened or part.kind == Cabin.STAIRS else INK)

func _draw_street():
	var nearby = not town.atlas.visible
	if nearby or overview or district == 0:
		area(Street.WEST,QUARTERS[0])
		area(Rect2(-16,-3.5,32,8.5),Paper.SHEET)
		area(Street.CANAL,Paper.BLUE)
		area(Street.BRIDGE,Paper.RUST)
		area(Scenery.BOARDWALK,Color('ae7451'))
		area(town.PIANO_BOUNDS,INK)
	if nearby or overview or district == Plan.HONMACHI:
		area(Plan.TOWN,QUARTERS[Plan.HONMACHI])
		area(Street.Honmachi.TRACKS,INK)
		for road in Street.Honmachi.STREETS: area(road,Paper.SHEET)
		area(Street.Honmachi.FIELD,Paper.TAN)
		area(Rect2(-144,12,128,16),Paper.SHEET)
		for water in Street.Honmachi.River.REACHES: area(water,Paper.BLUE)
		for field in Street.Honmachi.River.PADDIES: area(field,Color('769d83'))
	for section in range(1,Plan.CENTERS.size()):
		if nearby or overview or section == district: _compound(section)
	for lot in Plan.lots():
		if not nearby and not overview and lot.section != district: continue
		var rect = Rect2(pixel(lot.bounds.position),lot.bounds.size*map_scale)
		terrain.draw_rect(rect.grow(-.35),LOT_COLORS[lot.kind])
		if overview: continue
		var front: Vector2 = lot.door+lot.facing*1.5
		terrain.draw_circle(pixel(front),1.7,INK)
		terrain.draw_circle(pixel(front),1.25,GOLD)
		var center = pixel(lot.center)
		if lot.section and lot.kind == 'shop': continue
		var code = lot.title.get_slice('栋',0).substr(2) if lot.kind == 'flat' else ('别' if lot.section else lot.title)
		if lot.kind == 'civic': code = lot.title.right(2)
		var px = 8 if lot.section else mini(11,int(rect.size.x/lot.title.length()))
		if px >= 7: terrain.draw_string(get_theme_default_font(),center+Vector2(-rect.size.x*.5,px*.35),code,HORIZONTAL_ALIGNMENT_CENTER,rect.size.x,px,Paper.SHEET)
	if overview:
		for i in ZONES.size():
			var pos = pixel(Plan.TOWN.get_center() if i == Plan.HONMACHI else Plan.CENTERS[i])+Vector2(0,-25 if i == 0 else -6)
			var box = Rect2(pos-Vector2(24,7),Vector2(48,14))
			terrain.draw_rect(box,Paper.RUST if i == district else INK)
			terrain.draw_string(get_theme_default_font(),box.position+Vector2(0,10),ZONES[i],HORIZONTAL_ALIGNMENT_CENTER,48,10,Paper.SHEET)

func _span(section: int) -> Rect2:
	if section == Plan.HONMACHI: return Plan.TOWN
	var extent = Vector2.ONE*Plan.PITCH
	return Rect2(Plan.CENTERS[section]-extent*.5,extent)

func _compound(section: int):
	var c: Vector2 = Plan.CENTERS[section]
	var span = _span(section)
	area(span,Paper.TAN)
	for axis in 2:
		var along = Vector2.RIGHT if axis == 0 else Vector2.DOWN
		var across = along.orthogonal().abs()
		for i in 3:
			var mid = along*c.dot(along)+across*(Plan.ESTATE.get_center().dot(across)+(Plan.PITCH-2)*(i-1))
			var strip = along*Plan.PITCH+across*(6 if i == 1 else 4)
			area(Rect2(mid-strip*.5,strip).intersection(span),Paper.SHEET)
	area(Rect2(c-Vector2.ONE*Plan.HALF,Vector2.ONE*Plan.HALF*2),QUARTERS[section])
	for side in Street.Paths.SIGNS:
		for x in Street.Paths.SPINES:
			area(Rect2(c+Vector2(side*x-1.5,-64),Vector2(3,128)),Paper.SHEET)
		for z in Street.Paths.WALKS:
			var right = 46 if side > 0 and z == 62.5 else 61
			area(Rect2(c+Vector2(-61,side*z-1.5),Vector2(right+61,3)),Paper.SHEET)
	for i in Street.Paths.SIDES.size():
		var axis: Vector2 = Street.Paths.SIDES[i]
		var along = axis.orthogonal().abs()
		var wall = c+axis*Plan.HALF
		var ends: Array = Street.Paths.walls[i]
		for j in range(0,ends.size(),2):
			terrain.draw_line(pixel(wall+along*ends[j]),pixel(wall+along*ends[j+1]),INK,1 if overview else 1.4)
		for j in range(1,ends.size()-1,2):
			var mid = (ends[j]+ends[j+1])*.5
			var length = Plan.HALF if mid == 0 else 7
			var strip = axis.abs()*length+along*(ends[j+1]-ends[j])
			area(Rect2(wall+along*mid-axis*length*.5-strip*.5,strip),Paper.SHEET)
	if overview: return
	for blocks in [Street.Yard.BLOCKS,Street.Parks.BLOCKS]:
		for block in blocks:
			if span.has_point(block.get_center()): area(block,Color('829367'))
	if span.has_point(Street.Parks.POND.get_center()):
		area(Street.Parks.POND,Paper.BLUE)
		area(Street.Parks.BRIDGE,Paper.TAN)
	if section != district: return
	for label in gates:
		var at = pixel(gates[label])
		var small = label.contains('小')
		var w = 2 if small else 3.2
		terrain.draw_rect(Rect2(at-Vector2.ONE*w,Vector2.ONE*w*2),GATE)
		terrain.draw_circle(at,w*.55,Paper.SHEET)
		if not small:
			var box = gate_label_rect(label)
			terrain.draw_string(get_theme_default_font(),box.position+Vector2(0,8),label,HORIZONTAL_ALIGNMENT_CENTER,box.size.x,9,GATE)

func gate_label_rect(label: String) -> Rect2:
	var d = (gates[label]-Plan.CENTERS[district]).normalized()
	return Rect2(pixel(gates[label])+d*12-Vector2(10,5),Vector2(20,10))

func _draw_markers():
	if not town: return
	marker_origin = origin
	markers.position = -window.position
	var prev = pixel(town.player)
	var in_frame = not town.mystery or street_frame.has_point(town.player)
	for i in range(route.size()-1,-1,-1):
		var next = pixel(route[i])
		var on_map = not town.mystery or street_frame.has_point(route[i])
		if not town.atlas.visible or (in_frame and on_map): markers.draw_line(prev,next,GOLD,3)
		prev = next
		in_frame = on_map
	var highlight = target if target else objective
	if not town.mystery and not town.precinct.active:
		var marked = points.get(highlight,Vector2.INF)
		for i in town.supplies.points.size():
			if not town.supplies.available(i): continue
			var p = town.supplies.points[i]
			var at = pixel(p)
			if marked == p: markers.draw_circle(at,6,GOLD)
			markers.draw_circle(at,4.5,INK)
			markers.draw_circle(at,3,RESOURCE_COLORS[town.supplies.type_at(i)])
	if town.mystery:
		if town.atlas.visible and town.atlas.labels: highlight = town.atlas.labels[town.atlas.selected]
		if overview:
			if route: markers.draw_circle(pixel(destination),5,GOLD,false,2)
		else:
			for label in points:
				if label in doors or label in gates: continue
				markers.draw_circle(pixel(points[label]),2.45,Paper.SHEET)
				markers.draw_circle(pixel(points[label]),1.75,Paper.RUST)
		if not overview and highlight in points and (not route or town.atlas.visible or destination == points[highlight]):
			var pin = pixel(points[highlight])
			markers.draw_circle(pin,7,INK,false,3)
			markers.draw_circle(pin,7,GOLD,false,2)
			if town.atlas.visible:
				var width = highlight.length()*11+10
				var tag = Rect2(clampf(pin.x-width*.5,4,276-width),pin.y-27 if pin.y > 58 else pin.y+10,width,16)
				markers.draw_rect(tag,Paper.PINE)
				markers.draw_string(get_theme_default_font(),tag.position+Vector2(0,12),highlight,HORIZONTAL_ALIGNMENT_CENTER,width,11,GOLD)
	for label in captions:
		if label in Supplies.LABELS: continue
		var at = pixel(points[label])
		var color = GOLD if label == highlight else Paper.SHEET
		var box = _caption_box(label)
		markers.draw_line(at,box.get_center(),INK,1)
		markers.draw_circle(at,5,INK)
		markers.draw_circle(at,3,color)
		markers.draw_rect(box,Paper.PINE)
		markers.draw_string(get_theme_default_font(),box.position+Vector2(0,13),label,HORIZONTAL_ALIGNMENT_CENTER,box.size.x,14 if town.atlas.visible else 12,color)

func _caption_box(label: String) -> Rect2:
	var box: Rect2 = captions[label]
	if not town.atlas.visible: box.position += pixel(points[label])
	return box

func _draw_hint():
	if not town: return
	var key_name = 'L3 地图' if town.pad.active else 'Tab → 地图'
	var hint = key_name+'  ·  点击选点'
	if town.cabin.editing: hint = '施工预览  ·  确认后自动导航'
	elif route: hint = '前往'+target+'  ·  '+key_name
	elif status: hint = status+'  ·  '+key_name
	if town.mystery:
		if route: hint = '前往 '+ZONES[zone(destination)]+' · '+target
		elif not status: hint = ('L3' if town.pad.active else 'M')+' 街区地图　·　点击展开'
	if town.atlas.visible: hint = '青点 当前位置  ·  金线 路线'
	if town.mystery and town.atlas.visible:
		hint = '所在  ·  '+ZONES[zone(town.player)]+'     青点定位  /  金线路线'
	if town.precinct.active:
		if town.precinct.inside and not route and not status: hint = '青点 当前位置　·　金色 正门'
		elif town.atlas.visible: hint = '白色 御神道　·　浅棕 山间小径'
		elif not route and not status: hint = '点击展开御神道大地图'
	hint_line.draw_string(get_theme_default_font(),Vector2(6,238),hint,HORIZONTAL_ALIGNMENT_CENTER,268,14,Paper.RUST)

func _gui_input(event):
	if not event is InputEventMouseButton or not event.pressed: return
	if not town or town.cabin.editing or town.session.pending.is_valid() or town.session.preparing or (town.mystery and town.story.text): return
	if event.button_index == MOUSE_BUTTON_RIGHT:
		if town.atlas.visible:
			town.atlas.close()
			return
		if route or status: town.sounds.play('cancel')
		stop()
	elif event.button_index == MOUSE_BUTTON_LEFT:
		if (town.mystery or (town.precinct.active and not town.precinct.inside)) and not town.atlas.visible:
			town.atlas.open()
			return
		if not town.atlas.visible and not window.get_rect().has_point(event.position):
			town.key(KEY_M)
			return
		var p = (event.position-origin)/map_scale
		if town.mystery:
			if overview:
				var section = zone(p)
				if Rect2(pixel(Vector2.ZERO)-Vector2(24,32),Vector2(48,14)).has_point(event.position): section = 0
				elif not Street.WEST.has_point(p) and not Plan.ESTATE.has_point(p) and not Plan.TOWN.has_point(p): return
				if not town.atlas.visible: town.key(KEY_M)
				if town.atlas.visible: town.atlas.section(section)
				return
			if not street_frame.has_point(p): return
			for label in gates:
				var center = pixel(gates[label])
				if event.position.distance_to(center) <= 4 or (not label.contains('小') and gate_label_rect(label).has_point(event.position)):
					guide(label,gates[label])
					return
			var home = town.world.shops.parcel_at(p)
			if home:
				var label = home.address.title
				guide(label,doors[label])
				return
			var nearest = ''
			var distance = 1.65 if district else .9
			for label in points:
				if label in doors: continue
				var gap = p.distance_to(points[label])
				if gap < distance:
					nearest = label
					distance = gap
			if nearest:
				guide(nearest,points[nearest])
				return
		if not town.mystery and not town.precinct.active:
			var i = town.supplies.nearby(p)
			if i >= 0 and event.position.distance_squared_to(pixel(town.supplies.points[i])) < 36:
				guide(Supplies.LABELS[town.supplies.type_at(i)],town.supplies.points[i])
				return
		for label in captions:
			if event.position.distance_squared_to(pixel(points[label])) < 25 or _caption_box(label).has_point(event.position):
				guide(label,points[label])
				return
		if town.precinct.active and not town.precinct.inside: return
		var bounds = town.cabin.lot_bounds if town.precinct.active else (town.STREET_BOUNDS if town.mystery else town.world.CAMP)
		if bounds.has_point(p): guide('标记点',p)

func stop(message = ''):
	route.clear()
	reroutes = 0
	resource_goal = -1
	gate_target = false
	target = ''
	status = message
	redraw_markers()

func guide(label: String,goal: Vector2):
	if town.atlas.visible: town.atlas._dismiss()
	stop()
	target = label
	destination = goal
	if town.mystery and zone(goal) and label.ends_with('门'):
		gate_target = Plan.gates(zone(goal)).get(label) == goal
	if not town.wild and label in Supplies.LABELS:
		resource_goal = town.supplies.points.find(goal)
		if not town.supplies.available(resource_goal):
			stop('松树尚未长成' if label == Supplies.LABELS[Supplies.TREE] else '今天已采尽，明日恢复')
			return
		points[label] = goal
		town.farm.clear_selection()
	if not plan():
		town.sounds.play('error')
		stop('没有可通行路线')
	else:
		town.sounds.play('select')
		if not route: stop('已到达'+target)
		elif town.mystery: redraw_markers()

func plan() -> bool:
	if town.precinct.active and not town.precinct.inside and (town.wild or town.precinct.points().get(target)==destination):
		return mountain_path(destination)
	var radius = .23 if target == '标记点' else .85
	if target == '神社': radius = .35
	if target == '新家': radius = .56
	if gate_target: radius = .45
	if town.mystery and target == '标记点' and not town.world.shops.at(destination):
		# Test the candidate cells before exploring streets for a pin on water or a wall.
		var near = town.player+((destination-town.player)/Cabin.CELL).floor()*Cabin.CELL
		var possible = false
		for offset in [Vector2.ZERO,Vector2.RIGHT,Vector2.DOWN,Vector2.ONE]:
			var q = near+offset*Cabin.CELL
			if q.distance_to(destination) <= radius and (q == town.player or town.passable(q,town.player,town.cabin)):
				possible = true
				break
		if not possible: return false
	return find_path(destination,radius)

func mountain_path(goal: Vector2,follow_road = true) -> bool:
	destination = goal
	return preload('res://mountain_route.gd').new().search(town,goal,route,follow_road,.23 if target=='标记点' else .89)

func reached(p: Vector2,goal: Vector2,radius: float) -> bool:
	if p.distance_squared_to(goal) > radius*radius: return false
	if resource_goal >= 0: return town.supplies.nearby(p) == resource_goal
	if town.mystery and target != '标记点' and target not in doors and not gate_target: return town.story.target(p) == target
	if target in ['储物','卖货']:
		return town.farm.action(p) == 'chest' and town.farm.target_point(p) == goal
	return true

# The city graph contains only outdoor metres. Its edges never enter a lot,
# so a long walk doesn't instantiate interiors along the way. The first and
# last metres still use the real quarter-cell walker, including stair flights.
var streets: AStarGrid2D

func _build_streets():
	streets = AStarGrid2D.new()
	streets.region = Rect2i(Plan.DISTRICT)
	streets.diagonal_mode = AStarGrid2D.DIAGONAL_MODE_NEVER
	streets.default_estimate_heuristic = AStarGrid2D.HEURISTIC_MANHATTAN
	streets.jumping_enabled = true
	streets.update()
	for lot in Plan.lots(): _obstacle(lot.bounds)
	for section in range(1,Plan.CENTERS.size()):
		var c: Vector2 = Plan.CENTERS[section]
		for i in Street.Paths.SIDES.size():
			var axis: Vector2 = Street.Paths.SIDES[i]
			var along = axis.orthogonal().abs()
			var ends: Array = Street.Paths.walls[i]
			for j in range(0,ends.size(),2):
				var a = c+axis*Plan.HALF+along*ends[j]
				_obstacle(Rect2(a,along*(ends[j+1]-ends[j])).grow(.55))
		for bed in Street.Paths.TREE_BEDS:
			for x in Street.Paths.SIGNS:
				for y in Street.Paths.SIGNS:
					_obstacle(Rect2(c+bed*Vector2(x,y),Vector2.ZERO).grow(2.1 if bed.x > 20 else .72))
	for blocks in [Street.Yard.BLOCKS,Street.Parks.BLOCKS]:
		for block in blocks: _obstacle(block)
	# The centre of the old shopping lane stays clear at every timetable slot.
	streets.fill_solid_region(Rect2i(-16,-82,32,82))
	streets.fill_solid_region(Rect2i(-16,1,32,245))
	streets.fill_solid_region(Rect2i(-144,-82,128,22))
	streets.fill_solid_region(Rect2i(-144,60,128,186))
	for block in Street.Honmachi.BLOCKS: _obstacle(block)
	# Rounding adjacent fixtures can strand a walkable metre between them.
	# Only attach local paths to the connected street network.
	var pending: Array[Vector2i] = [Vector2i(Plan.START)]
	var connected = {pending[0]:true}
	while pending:
		var p: Vector2i = pending.pop_back()
		for direction in [Vector2i.LEFT,Vector2i.RIGHT,Vector2i.UP,Vector2i.DOWN]:
			var q = p+direction
			if not connected.has(q) and streets.is_in_boundsv(q) and not streets.is_point_solid(q):
				connected[q] = true
				pending.append(q)
	for blocks in [Street.Yard.BLOCKS,Street.Parks.BLOCKS,Street.Honmachi.BLOCKS]:
		for block in blocks:
			for y in range(floori(block.position.y)-2,ceili(block.end.y)+3):
				for x in range(floori(block.position.x)-2,ceili(block.end.x)+3):
					if streets.is_in_bounds(x,y) and not connected.has(Vector2i(x,y)): streets.set_point_solid(Vector2i(x,y))

func _obstacle(bounds: Rect2):
	var first = (bounds.position-Vector2.ONE*.5).ceil()
	var last = (bounds.end+Vector2.ONE*.5).floor()
	streets.fill_solid_region(Rect2i(Vector2i(first),Vector2i(last-first)+Vector2i.ONE).intersection(streets.region))

func _junction(p: Vector2) -> Vector2:
	if Street.WEST.has_point(p): return Vector2(roundf(p.x),0)
	var center = Vector2i(p.round())
	var best = Vector2.INF
	for y in range(center.y-3,center.y+4):
		for x in range(center.x-3,center.x+4):
			var id = Vector2i(x,y)
			if not streets.is_in_boundsv(id) or streets.is_point_solid(id): continue
			if p.distance_squared_to(Vector2(id)) < p.distance_squared_to(best): best = Vector2(id)
	return best

func find_path(goal: Vector2,radius: float) -> bool:
	var home = town.world.shops.at(town.player) if town.mystery else town.cabin
	if not town.mystery or (home and home.address.bounds.has_point(goal)):
		return _local_path(town.player,home,goal,radius,route)
	var entry = town.world.shops.parcel_at(goal)
	var departure: Vector2 = home.address.door+home.address.facing*2.5 if home else town.player
	var approach: Vector2 = entry.address.door+entry.address.facing*2.5 if entry else goal
	if (departure.distance_squared_to(approach) < 36 or (Street.WEST.has_point(departure) and Street.WEST.has_point(approach))) and _local_path(town.player,home,goal,radius,route): return true
	if not streets: _build_streets()
	var a = _junction(departure)
	var b = _junction(approach)
	if not a.is_finite() or not b.is_finite(): return false
	var path = streets.get_point_path(Vector2i(a),Vector2i(b))
	if path.is_empty(): return false
	var prefix = PackedVector2Array()
	if not _local_path(town.player,home,a,.18,prefix,true): return false
	if not _local_path(b,null,goal,radius,route): return false
	for i in range(path.size()-1,-1,-1):
		if i == 0 or i == path.size()-1 or (path[i]-path[i-1]).sign() != (path[i+1]-path[i]).sign(): route.append(path[i])
	var end: Vector2 = prefix[0] if prefix else town.player
	if end == a: route.remove_at(route.size()-1)
	else:
		var join = Vector2(a.x,end.y)
		if join != a and join != end: route.append(join)
	route.append_array(prefix)
	return true

# Probe the shared geometry without moving the player. Stair exits can
# reach the same map coordinates on a different floor.
func _local_path(base: Vector2,home,goal: Vector2,radius: float,result: PackedVector2Array,joining := false) -> bool:
	var probe = Cabin.new()
	if home:
		probe.configure_lot(home.lot_origin,home.lot.size)
		probe.index = home.index
	var start = Vector3i(0,0,home.storey if home else 0)
	var goal_level = home.visible_level if town.mystery and target not in doors and home and home.address.bounds.has_point(goal) else 0
	# Approach a building from its street, not the solid back of the unit.
	var entry = town.world.shops.parcel_at(goal) if town.mystery else null
	var approach: Vector2 = entry.address.door+entry.address.facing*2.5 if entry else goal
	var region = Rect2(base,Vector2.ZERO).expand(approach).grow(5)
	if town.mystery:
		if home: region = region.merge(home.address.bounds.grow(1))
		if entry: region = region.merge(entry.address.bounds.grow(1))
		if Street.WEST.has_point(base) or Street.WEST.has_point(goal): region = region.merge(Street.WEST)
	var frontier: Array[Vector3i] = [start]
	var parent = {start:start}
	var ramps = {start:home.ramp if home else null}
	# Distance buckets prioritize streets leading toward the destination. Keep
	# alternate approaches available for dead ends, courtyard fences and stairs.
	var buckets = {0:frontier}
	var priority = 0
	var pending = 1
	var head = 0
	while pending:
		while not buckets.has(priority) or buckets[priority].is_empty(): priority += 1
		var cell: Vector3i = buckets[priority].pop_back() if town.mystery else frontier[head]
		head += 1
		pending -= 1
		var p = base+Vector2(cell.x,cell.y)*Cabin.CELL
		if cell.z == goal_level and not ramps[cell] and (p.distance_to(goal) <= radius if joining else reached(p,goal,radius)):
			while cell != start:
				result.append(base+Vector2(cell.x,cell.y)*Cabin.CELL)
				cell = parent[cell]
			return true
		for dir in [Vector3i.LEFT,Vector3i.RIGHT,Vector3i.UP,Vector3i.DOWN]:
			var next = cell+dir
			# A visited upper flight can share this cell with an unvisited descent.
			if not ramps[cell] and parent.has(next) and not ramps[next]: continue
			var q = base+Vector2(next.x,next.y)*Cabin.CELL
			if town.mystery:
				if not region.has_point(q): continue
				var parcel = town.world.shops.parcel_at(q)
				if parcel and parcel != home and parcel != entry: continue
			if town.precinct.active and not town.cabin.lot_bounds.grow(2).has_point(q): continue
			probe.storey = cell.z
			probe.ramp = ramps[cell]
			probe.last_position = p
			if not town.passable(q,p,probe): continue
			if town.mystery:
				var inside = town.world.shops.at(q)
				if inside:
					probe.step_to(inside.local_point(q))
					# A walk between ground-floor doors never needs an ascent.
					if not goal_level and not cell.z and not ramps[cell] and probe.ramp: continue
					next.z = probe.storey
			else:
				probe.step_to(q)
				next.z = probe.storey
			if parent.has(next): continue
			parent[next] = cell
			ramps[next] = probe.ramp
			pending += 1
			if town.mystery:
				var aim = goal if entry and entry.address.bounds.has_point(q) else approach
				var score = roundi((absf(q.x-aim.x)+absf(q.y-aim.y))/Cabin.CELL)
				if not buckets.has(score): buckets[score] = []
				buckets[score].append(next)
				priority = mini(priority,score)
			else: frontier.append(next)
	return false

func advance(delta: float):
	while route and delta > .000001:
		var speed = town.move_speed()
		var point = route[-1]
		var before: Vector2 = town.player
		var offset = point-before
		var length = minf(delta*speed,offset.length())
		town.walk(offset.rotated(town.quarter*PI/2),length/speed)
		delta -= length/speed
		if town.player.distance_squared_to(point) < .00000001:
			route.remove_at(route.size()-1)
		elif town.player == before or town.player.distance_to(point) > offset.length()-length+.0001:
			# Even a short frame can hit a newly closed gate before reaching the waypoint.
			route.clear()
			reroutes += 1
			if reroutes > 3 or not plan():
				town.sounds.play('error')
				stop('路线受阻，无法绕行')
				return
		if not route:
			town.sounds.play('select')
			stop('已到达'+target)
