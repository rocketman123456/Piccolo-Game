extends RefCounted

const Blueprint = preload('res://blueprints.gd')
const Art = preload('res://art.gd')
const Plan = preload('res://estate_plan.gd')
const ORDER = Plan.ORDER
const CELL = 8.0
var parcels = {}
var world
var neighborhood = Vector2i.MAX
var nearby = []
const SlidingDoor = preload('res://sliding_door.gd')
var doors = []

func animate_doors(p: Vector2,delta: float,sounds):
	var feet = Vector3(p.x,ground,p.y)
	for door in doors:
		if door.amount or door.opening or door.position.distance_squared_to(feet)<6:
			door.advance(feet,delta,sounds)

var homes = []
var glazing = ShaderMaterial.new()
var road: ShaderMaterial
var active
var layers = {}
var wires: Node3D
var current_flight
var ground = .07

# A camera below the asphalt sees only shop geometry, never the road sampling it.
const REFLECTION_LAYER = 2
var mirror = SubViewport.new()
var lens = Camera3D.new()

func reflect_light(source: Environment):
	# The road adds the reflection over its own sky response. A black clear
	# color contributes nothing where the lens sees no storefront.
	var reflected: Environment = lens.environment
	reflected.sky = source.sky
	reflected.ambient_light_color = source.ambient_light_color
	reflected.ambient_light_energy = source.ambient_light_energy
	reflected.fog_light_color = source.fog_light_color
	reflected.fog_density = source.fog_density
	reflected.tonemap_mode = source.tonemap_mode
	reflected.tonemap_exposure = source.tonemap_exposure
	reflected.tonemap_white = source.tonemap_white

func reflect_street(camera: Camera3D,wet: bool):
	if not wet:
		mirror.render_target_update_mode = SubViewport.UPDATE_DISABLED
		return
	if mirror.render_target_update_mode == SubViewport.UPDATE_DISABLED:
		mirror.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	if lens.fov != camera.fov or lens.near != camera.near or lens.far != camera.far:
		lens.set_perspective(camera.fov,camera.near,camera.far)
	lens.environment.fog_depth_begin = camera.environment.fog_depth_begin
	lens.environment.fog_depth_end = camera.environment.fog_depth_end
	lens.rotation = Vector3(-camera.rotation.x,camera.rotation.y,0)
	var eye = camera.position
	eye.y = 2*.025-eye.y
	lens.position = eye

func _init(scene,bounds: Rect2):
	world = scene
	mirror.size = Vector2i(512,288)
	mirror.render_target_update_mode = SubViewport.UPDATE_DISABLED
	world.add_child(mirror)
	lens.cull_mask = REFLECTION_LAYER
	var reflected := Environment.new()
	reflected.background_mode = Environment.BG_COLOR
	reflected.background_color = Color.BLACK
	reflected.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	reflected.ambient_light_sky_contribution = 0.0
	reflected.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	reflected.fog_enabled = true
	reflected.fog_mode = Environment.FOG_MODE_DEPTH
	reflected.fog_sky_affect = 0.0
	lens.environment = reflected
	mirror.add_child(lens)
	road = world._surface().duplicate()
	road.set_shader_parameter('mirror_image',mirror.get_texture())
	road.set_shader_parameter('road_surface',true)
	glazing.shader = preload('res://shop_windows.gdshader')
	for lot in Plan.lots():
		if not bounds.has_point(lot.center): continue
		var home = Blueprint.new()
		home.address = lot
		home.shop(lot.id,lot.center-lot.footprint*.5,glazing)
		homes.append(home)
		var first = (lot.bounds.position/CELL).floor()
		var end = (lot.bounds.end/CELL).ceil()
		for x in range(first.x,end.x):
			for y in range(first.y,end.y):
				var key = Vector2i(x,y)
				if not parcels.has(key): parcels[key] = []
				parcels[key].append(home)

func _layer():
	var art = Art.new()
	art.cube = world.cube
	art.sight = world.sight
	world.add_child(art)
	return art

func _build(home,interior := false):
	var batches = {}
	var lot = home.address
	var pivot = Vector3(lot.center.x,0,lot.center.y)
	var axes = Basis(Vector3(lot.facing.y,0,-lot.facing.x),Vector3.UP,Vector3(lot.facing.x,0,lot.facing.y))
	var pose = Transform3D(axes,pivot-axes*pivot)
	if lot.kind in ['flat','villa'] and not interior:
		batches[-1] = _layer()
		home.renderer.art = batches[-1]
		Blueprint.Residential.shell(home.renderer,home)
	else:
		for part in home.parts:
			var front = part.rect.position.y == home.lot.size.y-2 and part.kind in [home.WALL,home.WINDOW,home.DOOR]
			var key = -1 if front or part.kind == home.ROOF else part.level
			if interior and key == -1: continue
			if part.kind == home.STAIRS: key = -2-part.level
			if not batches.has(key): batches[key] = _layer()
			home.renderer.art = batches[key]
			home.draw_shop_part(home.renderer,part)
	for art in batches.values():
		art.finish()
		for node in art.get_children():
			node.transform = pose*node.transform
			if node is SlidingDoor: doors.append(node)
			if node is GeometryInstance3D: node.layers |= REFLECTION_LAYER
		world.lamps.append_array(art.lamps)
		world.halos.append_array(art.halos)
	world.occluders.invalidate_grove()
	if interior: layers[home].merge(batches)
	else: layers[home] = batches

func _unload(home):
	for art in layers[home].values():
		for lamp in art.lamps: world.lamps.erase(lamp)
		for halo in art.halos: world.halos.erase(halo)
		for node in art.get_children():
			if node is SlidingDoor: doors.erase(node)
		art.free()
	layers.erase(home)
	home.renderer.art = null
	world.occluders.invalidate_grove()
	if home.address.kind in ['flat','villa'] and home.parts:
		home.parts.clear()
		home.index.cells.clear()
		home.index.roofs.clear()
		home.dirty.clear()
		home.level = 0

func at(p: Vector2):
	var home = parcel_at(p)
	if home and home.parts.is_empty(): Blueprint.Residential.layout(home)
	return home

func parcel_at(p: Vector2):
	var key = Vector2i((p/CELL).floor())
	if parcels.has(key):
		for home in parcels[key]:
			if home.address.bounds.has_point(p): return home
	return null

func stall_at(p: Vector2) -> Dictionary:
	var home = parcel_at(p)
	if home and home.address.stall and home.local_point(p).y < home.lot_bounds.end.y-.5:
		return home.address.stall
	return {}

static func storefront_blocked(p: Vector2) -> bool:
	return Rect2(8.63,-3.5,1.24,.84).has_point(p) or Rect2(5.1,-3.5,1.3,.74).has_point(p)

func blocked(p: Vector2,probe) -> bool:
	var home = at(p)
	if not home: return storefront_blocked(p)
	var q = home.local_point(p)
	if not probe: return home.blocked(q)
	if probe.index != home.index:
		probe.configure_lot(home.lot_origin,home.lot.size)
		probe.index = home.index
	probe.last_position = home.local_point(probe.last_position)
	return probe.blocked(q)

func step_to(p: Vector2):
	var home = at(p)
	if home: home.step_to(home.local_point(p))

func restore(p: Vector2,level: int):
	var home = at(p)
	if not home: return
	home.storey = clampi(level,0,home.address.floors-1)
	home.ramp = home.index.find_kind(home.cell_at(home.local_point(p)),home.storey,home.STAIRS)
	update(p)

func update(p: Vector2) -> bool:
	var home = at(p)
	var q = home.local_point(p) if home else p
	var changed = home and home.update_view(q)
	ground = home.ground if home else .07
	if home and q.y >= home.lot_bounds.end.y-.375: home = null
	var flight = home.ramp if home else null
	if not _stream(p) and home == active and flight == current_flight and not (home and changed): return false
	if home and not layers[home].has(0): _build(home,true)
	current_flight = flight
	active = home
	if wires: wires.visible = not active
	for lot in nearby:
		var batches = layers[lot]
		for level in batches:
			# Flights share a shaft. Hide the overhead flight until the landing.
			if not active: batches[level].visible = level == -1 or lot.address.kind in ['shop','civic']
			elif lot != active or level == -1: batches[level].hide()
			elif level <= -2: batches[level].visible = -2-level <= active.storey
			else: batches[level].visible = level <= active.visible_level
	return true

func _stream(p: Vector2) -> bool:
	var cell = Vector2i((p/CELL).floor())
	if cell == neighborhood: return false
	neighborhood = cell
	var center = (Vector2(cell)+Vector2.ONE*.5)*CELL
	for old in nearby:
		for art in layers[old].values(): art.hide()
	nearby.clear()
	# Hysteresis keeps adjacent blocks resident when crossing a cell boundary.
	for lot in layers.keys():
		if lot.address.center.distance_squared_to(center) > 56*56: _unload(lot)
	for lot in homes:
		if lot.address.center.distance_squared_to(center) > 40*40: continue
		if not layers.has(lot): _build(lot)
		nearby.append(lot)
	return true
