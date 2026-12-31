extends Camera3D

const Mountain = preload('res://mountain.gd')
const Street = preload('res://street.gd')
const Cabin = preload('res://cabin.gd')
const Bag = preload('res://bag.gd')
const Icons = preload('res://item_icons.gd')

@export_group('Follow')
@export_range(1.0,40.0) var span := 10.4
@export_range(1.0,82.0) var pitch_degrees := 31.0
@export_range(1.0,40.0) var follow_rate := 12.0
@export_range(1.0,2.0) var editing_zoom := 1.4
@export var headroom := .83
@export_group('Framing')
@export var closeup_distance := 8.8
@export var shop_distance := 16.0
@export_range(1.0,82.0) var closeup_pitch := 10.0
@export var scenic_angle := .36
@export var closeup_angle := .17
@export_group('Occlusion')
@export_range(1.0,30.0) var fade_rate := 6.0
@export_range(0.0,1.0) var npc_opacity := .32
@export_range(0.0,1.0) var foliage_opacity := .12
@export_range(0.0,1.0) var cover_opacity := .06
@export var veil_radius := 7.5

var focus: Vector3
var angle := 0.0
var _focus_lag: Vector3
var _turn_lag := 0.0
var _focused := false
@onready var lens := .5/tan(deg_to_rad(fov)*.5)
@onready var base_distance := span*lens
@onready var camera_distance := base_distance
@onready var _pitch := deg_to_rad(pitch_degrees)

func reset_focus():
	_focused = false

func _clearance_pitch() -> float:
	var pitch := deg_to_rad(pitch_degrees)
	var axis := Vector2(sin(angle),cos(angle))
	var origin := Vector2(focus.x,focus.z)
	# Stop once the sample lies beyond the tilted camera's horizontal reach.
	var d := .5
	while d <= camera_distance*cos(pitch)+.5:
		var p := origin+axis*d
		var h := Mountain.height(p.x,p.y)+.42-focus.y
		pitch = maxf(pitch,atan2(h,d))
		d += .5
	return minf(pitch,deg_to_rad(82))

var entry_level := 0

func update_camera(town,delta: float):
	var editing: bool = not town.mystery and town.cabin.editing
	var closeup: bool = town.mystery and not town.hud.visible and town.street_closeup
	var indoors: bool = town.indoors
	var trail: bool = town.precinct.active and not indoors
	var target: Vector3 = town.feet[0]
	target.y += 1.08 if closeup else headroom
	var framing := scenic_angle if not town.hud.visible and not (town.precinct.active and town.indoors) else 0.0
	if closeup: framing = closeup_angle
	var yaw: float = town.quarter*PI/2+framing
	var follow := 1-exp(-minf(delta,.05)*follow_rate)
	var entering: bool = town.entry_time >= 0
	var snap := not _focused or entering or editing
	if snap:
		focus = target
		_focus_lag = target
		_turn_lag = yaw
		angle = yaw
		_focused = true
	else:
		_focus_lag = _focus_lag.lerp(target,follow)
		focus = focus.lerp(_focus_lag,follow)
		_turn_lag = lerp_angle(_turn_lag,yaw,follow)
		angle = lerp_angle(angle,_turn_lag,follow)
	if editing:
		# Start at the character, even when stairs or removal select another floor.
		focus.y += (town.cabin.level-entry_level)*Cabin.RISE
	elif trail:
		focus.y = (town.wild.camera_height(Vector2(focus.x,focus.z)) if town.wild else Mountain.height(focus.x,focus.z))+headroom
	# Lift the reverse view over the roofs instead of putting the lens inside a shop.
	var near_weight := smoothstep(-.75,-.2,cos(angle)) if closeup else 0.0
	var distance := base_distance
	if closeup: distance = lerpf(base_distance,closeup_distance,near_weight)
	if indoors: distance = minf(distance,shop_distance)
	if editing: distance *= editing_zoom
	var lift := 0.0
	if entering:
		# Keep the player centred, especially on mountain ridges and upper floors.
		var sweep := 1.0-smoothstep(0.0,town.ENTRY_DURATION,town.entry_time)
		var pull := 1.0-smoothstep(2.3,town.ENTRY_DURATION,town.entry_time)
		angle += (.045 if indoors else .18)*sweep
		distance *= 1.0+(.08 if indoors else .4)*pull
		lift = deg_to_rad(2.0 if indoors else 7.0)*sweep
	if camera_distance != distance:
		var previous := camera_distance
		camera_distance = distance if snap else lerpf(camera_distance,distance,follow)
		if absf(camera_distance-distance) < .001: camera_distance = distance
		# Fog depths are relative to the focus. Moving the lens doesn't change daylight.
		environment.fog_depth_begin += camera_distance-previous
		environment.fog_depth_end += camera_distance-previous
	var pitch := _clearance_pitch() if trail else deg_to_rad(lerpf(pitch_degrees,closeup_pitch,near_weight))
	_pitch = pitch if snap else lerpf(_pitch,pitch,follow*(.5 if trail else 1.0))
	if trail: _pitch = maxf(_pitch,pitch)
	rotation = Vector3(-minf(_pitch+lift,deg_to_rad(82)),angle,0)
	position = focus+basis.z*camera_distance
	_pose(town,indoors)
	town.grade.set_shader_parameter('editing',editing)
	town.world.occluders.update(town,self,delta,editing)

func _pose(town,shopping: bool):
	# Compensate for foreshortening without tipping heads through nearby geometry.
	var upright := Basis(Vector3.UP,angle)
	upright.y /= basis.y.y
	for actor in town.actors: actor.basis = upright
	for animal in town.troupe.sprites: animal.basis = upright
	var session = town.session
	var player = town.actors[0]
	var gaze_direction: Vector2 = session.toward if session.mobile and session.motion else town.heading
	town.facing = player.orient(gaze_direction.rotated(angle))
	if session.motion:
		player.pose(town.artists[0].frame(town.facing,session.frame(),session.motion))
	else:
		var inspect = session.inspection() if not town.gait else 0
		var tool := -1
		if town.wild and not town.bag.building:
			tool = Icons.tool_ids.get(town.wild.held,-1)
		elif not town.mystery:
			var id = Bag.build_tool(town.hotbar.tool) if town.bag.building else town.bag.held
			if id in Bag.TOOLS and town.bag.items[id]: tool = id
		player.pose(town.artists[0].frame(town.facing,inspect if inspect else int(town.stride*8),'inspect' if inspect else town.gait,tool))
	if not town.mystery: return
	for i in 3:
		var point: Vector2 = town.story.point(Street.NAMES[i])
		var gaze: Vector2 = -session.toward if session.partner == i+1 else Vector2.DOWN
		var npc = town.actors[i+1]
		npc.pose(town.artists[i+1].frame(npc.orient(gaze.rotated(angle)),0,''))
		npc.position = Vector3(point.x,.07,point.y)
		var label = town.hud.names[i]
		label.visible = not shopping
		var head: Vector3 = npc.position+npc.basis.y*(npc.texture.get_height()*npc.pixel_size)
		label.position = unproject_position(head)-Vector2(34,38)
