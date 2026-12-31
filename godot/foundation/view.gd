extends Camera3D

signal thunder

const VIEW = Vector2i(1280,720)
const foliage_opacity = .22
const cover_opacity = .04
# Older saves can contain an arbitrary yaw. Use the same snapped angle for movement and picking.
var angle := 0.0:
	set(value):
		angle = snappedf(wrapf(value,-PI,PI),PI*.5)
		if angle == PI: angle = -PI
const TURN_DURATION := .38
const ENTRY_DURATION := 7.5
var turn_from := 0.0
var turn_time := TURN_DURATION
var entry_time := -1.0
var yaw := 0.0

var build_focus := Vector2.ZERO
var build_zoom := 0.0
var quick_zoom := 0.0
var build_height := 0.0
var last_zoom := -1.0
var lens: float
var grade := ShaderMaterial.new()
var sun := DirectionalLight3D.new()
var viewport := SubViewport.new()
var feet := PackedVector3Array([Vector3.ZERO,Vector3.ZERO,Vector3.ZERO,Vector3.ZERO])
var last_center := Vector3.INF
var last_angle := INF
var last_layer
var last_target := Vector3.INF
var last_radius := -1.0

func mount(root):
	thunder.connect(root.sounds.play_thunder)
	viewport.size = VIEW
	viewport.own_world_3d = true
	viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	root.add_child(viewport)
	var display := TextureRect.new()
	display.size = VIEW
	display.texture = viewport.get_texture()
	display.texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
	grade.shader = preload('res://spring.gdshader')
	display.material = grade
	display.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.add_child(display)
	fov = 36
	lens = .5/tan(deg_to_rad(fov)*.5)
	far = 85
	environment = Environment.new()
	environment.background_mode = Environment.BG_COLOR
	environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	environment.fog_enabled = true
	environment.fog_mode = Environment.FOG_MODE_DEPTH
	environment.fog_density = 1.0
	if RenderingServer.get_current_rendering_method() == 'forward_plus':
		environment.ssao_radius = .71
		environment.ssao_intensity = 1.48
		environment.glow_hdr_threshold = 1.12
	sun.rotation_degrees = Vector3(-51,-32,0)
	sun.shadow_enabled = true
	sun.shadow_bias = .035
	sun.shadow_normal_bias = .42
	viewport.add_child(sun)
	viewport.add_child(self)

const CLOUD = {'晴':0.0,'多云':.45,'阴':.85,'雾':1.0,'小雨':.71,'雨':.84,'大雨':.96,'雷雨':1.0,'雪':.65,'大雪':.9}
const RAIN = {'小雨':.38,'雨':1.0,'大雨':1.65,'雷雨':1.9}
const SNOW = {'雪':.48,'大雪':1.0}
var mist := false
var fog_pull := 0.0
var rain_rate := 0.0
var snow_cover := 0.0
var precipitation: MultiMeshInstance3D
var shelter_map: ImageTexture
var shelter_bounds := Vector4.ZERO
var shelter_revision := -1
var shelter_floor := -1.0
var storm := false
var flash := 0.0
var next_flash := 0.0
var rumble_delay := 0.0
var daylight_energy := 0.0
var ambient_energy := 0.0
var weather_rng := RandomNumberGenerator.new()
var scene

func set_daylight(hour: int,weather: String):
	var daylight := clampf(1.0-absf(hour-12.0)/6.0,0.0,1.0)
	var night := hour < 6 or hour >= 18
	var cloud: float = CLOUD[weather]
	rain_rate = RAIN.get(weather,0.0)
	snow_cover = SNOW.get(weather,0.0)
	if storm != (weather == '雷雨'):
		storm = weather == '雷雨'
		next_flash = 2.0 if storm else 0.0
		rumble_delay = 0.0
		flash = 0.0
	var tint := Color('7893ce') if night else Color('ffad79').lerp(Color.WHITE,daylight)
	tint = tint.lerp(Color('b2c9dc'),cloud*.45)
	sun.light_color = Color('ffedcd')*tint
	daylight_energy = (.21 if night else .64+.54*daylight)*(1.0-cloud*.78)
	environment.ambient_light_color = Color('ffefd7')*tint
	ambient_energy = .34 if night else .55+.16*daylight
	_apply_flash()
	var haze := tint*(.26 if night else .72+.28*daylight)
	environment.background_color = Color('ccdfdd')*haze
	environment.fog_light_color = Color('c4dcd8')*haze
	mist = weather == '雾'
	_update_fog()
	grade.set_shader_parameter('wetness',minf(1.0,rain_rate))
	_update_precipitation()
	_weather_surface(scene.sight)
	if not scene.shops: _weather_surface(scene.wood_sight)
	if last_layer and last_layer.sight != scene.sight: _weather_surface(last_layer.sight)
	if scene.shops:
		_weather_surface(scene.shops.road)
		scene.shops.glazing.set_shader_parameter('raining',rain_rate > 0)
		scene.shops.reflect_light(environment)
		scene.shops.reflect_street(self,rain_rate > 0)

func _bind_shelter(material: ShaderMaterial):
	material.set_shader_parameter('shelter_bounds',shelter_bounds)
	material.set_shader_parameter('shelter_map',shelter_map)

func _sync_shelter(game):
	var home = game.house
	var layer = game.house_layer
	var floor_y := -1.0
	if layer and (home.editing or home.inside):
		floor_y = home.DECK+(home.level if home.editing else home.visible_level)*home.RISE
	if floor_y != shelter_floor:
		shelter_floor = floor_y
		if precipitation: precipitation.material_override.set_shader_parameter('cut_floor',floor_y)
	if not layer and not shelter_map: return
	if layer and layer == last_layer and shelter_revision == home.revision: return
	if layer:
		var area: Rect2 = home.lot_bounds
		shelter_bounds = Vector4(area.position.x,area.position.y,1.0/area.size.x,1.0/area.size.y)
		if not last_layer or shelter_revision != home.revision:
			var image: Image = home.shelter_image()
			if shelter_map: shelter_map.update(image)
			else: shelter_map = ImageTexture.create_from_image(image)
			shelter_revision = home.revision
		_bind_shelter(game.world.sight)
		_bind_shelter(game.world.wood_sight)
		_bind_shelter(layer.sight)
	else:
		shelter_bounds = Vector4.ZERO
		shelter_map = null
	if precipitation: _bind_shelter(precipitation.material_override)

func _weather_surface(material: ShaderMaterial):
	material.set_shader_parameter('raining',rain_rate > 0)
	material.set_shader_parameter('rain_rate',rain_rate)
	material.set_shader_parameter('snow_cover',snow_cover)

func _apply_flash():
	sun.light_energy = daylight_energy+flash*2.4
	environment.ambient_light_energy = ambient_energy+flash*.9

func tick_weather(dt: float):
	if not storm: return
	if rumble_delay > 0:
		rumble_delay -= dt
		if rumble_delay <= 0: thunder.emit()
	next_flash -= dt
	if next_flash <= 0:
		flash = 1.0
		next_flash = weather_rng.randf_range(6.0,13.0)
		rumble_delay = weather_rng.randf_range(.35,.95)
	elif flash > 0:
		flash = move_toward(flash,0.0,dt*3.8)
	else: return
	_apply_flash()
	if scene.shops: scene.shops.reflect_light(environment)

# One depth-tested batch. Wrap a world-space field around the view target so
# walking and turning reveal new drops instead of dragging the field along.
func _update_precipitation():
	if rain_rate == 0 and snow_cover == 0:
		if precipitation: precipitation.hide()
		return
	if not precipitation:
		var shader := Shader.new()
		shader.code = """
shader_type spatial;
render_mode unshaded, depth_draw_never, cull_disabled, fog_disabled;
uniform float rain;
uniform float snow;
#include "res://weather_shelter.gdshaderinc"
uniform float cut_floor = -1.0;
varying float opacity;
void vertex() {
	vec3 center = MODEL_MATRIX[3].xyz;
	vec3 span = vec3(24.0,11.0,24.0);
	vec3 seed = fract(float(INSTANCE_ID+1)*vec3(0.1031,0.11369,0.13787));
	seed += dot(seed,seed.yzx+19.19);
	seed = fract((seed.xxy+seed.yzz)*seed.zyx);
	float speed = (rain>0.0 ? 8.0+rain*3.0 : 1.05+snow*0.55)*(0.8+seed.z*0.4);
	float wind = (rain>0.0 ? rain*0.12 : snow*0.75);
	vec3 p = seed*span + vec3(wind,-1.0,0.0)*speed*TIME;
	if (snow>0.0) p.xz += 0.32*sin(vec2(1.7,1.2)*TIME+seed.xy*31.0);
	p = center + mod(p-center+vec3(12.0,2.0,12.0),span)-vec3(12.0,2.0,12.0);
	vec4 eye = VIEW_MATRIX*vec4(p,1.0);
	float size = (0.7+seed.y*0.6)*smoothstep(1.5,5.0,-eye.z);
	if (rain>0.0) {
		vec2 slope = (VIEW_MATRIX*vec4(-wind,1.0,0.0,0.0)).xy;
		eye.xy += size*(slope*VERTEX.y*(0.14+0.1*rain)+vec2(0.015*VERTEX.x,0.0));
	} else {
		eye.xy += VERTEX.xy*size*(0.038+0.026*snow);
	}
	float roof = shelter_height(p.xz);
	bool sheltered = roof > 0.0 && p.y < roof + 0.14;
	// A hidden upper storey no longer depth-tests drops above it. Mask their
	// projection onto the exposed floor as well as drops physically indoors.
	if (cut_floor >= 0.0 && p.y > cut_floor && CAMERA_POSITION_WORLD.y > p.y + 0.001) {
		vec3 ray = p - CAMERA_POSITION_WORLD;
		vec2 floor_point = p.xz + ray.xz * ((cut_floor - p.y) / ray.y);
		sheltered = sheltered || shelter_height(floor_point) > cut_floor + 0.05;
	}
	opacity = sheltered ? 0.0 : size*(rain>0.0 ? 0.34 : 0.72);
	POSITION = PROJECTION_MATRIX*eye;
}
void fragment() {
	ALBEDO = rain>0.0 ? vec3(0.62,0.79,1.0) : vec3(0.93,0.97,1.0);
	ALPHA = opacity*(rain>0.0 ? 0.4+0.6*UV.y : 1.0-smoothstep(0.28,0.5,length(UV-0.5)));
}
"""
		var material := ShaderMaterial.new()
		material.shader = shader
		_bind_shelter(material)
		material.set_shader_parameter('cut_floor',shelter_floor)
		var batch := MultiMesh.new()
		batch.transform_format = MultiMesh.TRANSFORM_3D
		batch.mesh = QuadMesh.new()
		batch.instance_count = 4800
		batch.custom_aabb = AABB(Vector3(-13,-3,-13),Vector3(26,13,26))
		for i in batch.instance_count: batch.set_instance_transform(i,Transform3D.IDENTITY)
		precipitation = MultiMeshInstance3D.new()
		precipitation.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		precipitation.multimesh = batch
		precipitation.material_override = material
		precipitation.position = last_center
		viewport.add_child(precipitation)
	var field := precipitation.multimesh
	var surface := precipitation.material_override as ShaderMaterial
	surface.set_shader_parameter('rain',rain_rate)
	surface.set_shader_parameter('snow',snow_cover)
	field.visible_instance_count = roundi(field.instance_count*maxf(rain_rate/1.9,snow_cover*.65))
	precipitation.show()

func _update_fog():
	environment.fog_depth_begin = (8 if mist else 17)+fog_pull
	environment.fog_depth_end = (23 if mist else 51)+fog_pull

func turn(step: int):
	# Keep the outstanding arc signed across ±PI, including rapid consecutive taps.
	turn_from = (1.0-smoothstep(0.0,TURN_DURATION,turn_time))*turn_from-step*PI*.5
	angle += step*PI*.5
	turn_time = 0.0

func advance_turn(delta: float):
	turn_time = minf(TURN_DURATION,turn_time+delta)
	yaw = angle+turn_from*(1.0-smoothstep(0.0,TURN_DURATION,turn_time))

func start_entry(game):
	turn_time = TURN_DURATION
	entry_time = 0.0
	for material in [game.world.sight,game.world.shops.glazing if game.world.shops else game.world.wood_sight]:
		material.set_shader_parameter('entry_origin',game.player)
		material.set_shader_parameter('entry_floor',game.actor.position.y)
	game.ui.arrival.show()
	advance_entry(game,0.0)

func advance_entry(game,delta: float):
	var previous := entry_time
	entry_time += delta
	if entry_time >= ENTRY_DURATION:
		entry_time = -1.0
		game.ui.arrival.hide()
	game.world.sight.set_shader_parameter('entry_time',entry_time)
	if game.world.shops: game.world.shops.glazing.set_shader_parameter('entry_time',entry_time)
	else: game.world.wood_sight.set_shader_parameter('entry_time',entry_time)
	if previous == 0 or entry_time < 0 or (previous < 5.6 and entry_time > 4.8):
		var scale_factor := 1.0 if entry_time < 0 else maxf(.001,smoothstep(4.8,5.6,entry_time))
		for halo in game.world.halos: halo.scale = Vector3.ONE*scale_factor
		if game.house_layer:
			for halo in game.house_layer.halos: halo.scale = Vector3.ONE*scale_factor
	game.ui.hud.modulate.a = 1.0 if entry_time < 0 else smoothstep(6.7,ENTRY_DURATION,entry_time)
	yaw = angle if entry_time < 0 else angle+.18*(1.0-smoothstep(0.0,ENTRY_DURATION,entry_time))
	aim(game)

func pan(direction: Vector2,delta: float,lot: Rect2):
	build_focus = (build_focus+direction.rotated(-angle)*delta*5.0).clamp(lot.position,lot.end)

func track(house):
	var center: Vector2 = house.focus_bounds().get_center()
	build_focus = center+(build_focus-center).limit_length(2.7)

func cell_under(pixel: Vector2,house):
	var plane := Plane(Vector3.UP,house.DECK+house.level*house.RISE)
	var hit = plane.intersects_ray(project_ray_origin(pixel),project_ray_normal(pixel))
	if hit == null: return null
	var cell = house.cell_at(Vector2(hit.x,hit.z))
	return cell if house.lot.has_point(cell) else null

func aim(game):
	_sync_shelter(game)
	var editing: bool = game.house.editing
	var foot: Vector3 = game.actor.position
	var center := foot+Vector3.UP*.82
	var target := center
	var zoom := smoothstep(0.0,1.0,build_zoom)
	var radius := .79
	if editing:
		var bounds: Rect2 = game.house.focus_bounds()
		var mid := bounds.get_center()
		foot = Vector3(mid.x,game.house.DECK+game.house.level*game.house.RISE,mid.y)
		build_height = foot.y+.82
		target = foot+Vector3.UP*.28
		radius = maxf(1.12,bounds.size.length()*.66)
	center = center.lerp(Vector3(build_focus.x,build_height,build_focus.y),zoom)
	# Toolbar placement follows the player; only full construction pans to the cursor.
	var pullback := lens*lerpf(smoothstep(0.0,1.0,quick_zoom),2.8,zoom)
	if pullback == last_zoom and center == last_center and yaw == last_angle and target == last_target and radius == last_radius and game.house_layer == last_layer: return
	last_zoom = pullback
	last_center = center
	last_angle = yaw
	scene = game.world
	if editing and last_layer != game.house_layer: _weather_surface(game.house_layer.sight)
	last_layer = game.house_layer
	last_target = target
	last_radius = radius
	var pull := 0.0 if entry_time < 0 else 7.2*lens*.4*(1.0-smoothstep(2.3,ENTRY_DURATION,entry_time))
	var lift := 0.0 if entry_time < 0 else 7.0*(1.0-smoothstep(0.0,ENTRY_DURATION,entry_time))
	fog_pull = pull+pullback
	_update_fog()
	rotation = Vector3(deg_to_rad(-34-lift),yaw,0)
	position = center+basis.z*(lens*7.2+fog_pull)
	if precipitation: precipitation.position = center
	if rain_rate > 0 and scene.shops: scene.shops.reflect_street(self,true)
	var upright := Basis(Vector3.UP,yaw)
	upright.y /= basis.y.y
	game.actor.basis = upright
	var cut = game.world.occluders.focus_on(game.world,self,target,radius)
	feet[0] = foot
	if not game.world.shops: _cutout(game.world.wood_sight,cut)
	if not editing: cut = Vector4.ZERO
	_cutout(game.world.sight,cut)
	if editing: _cutout(game.house_layer.sight,cut)
	if game.world.shops: game.world.shops.glazing.set_shader_parameter('player_screen',cut)
	grade.set_shader_parameter('player_screen',cut)
	grade.set_shader_parameter('editing',editing)

func _cutout(material: ShaderMaterial,cut: Vector4):
	material.set_shader_parameter('feet',feet)
	material.set_shader_parameter('actor_count',1)
	material.set_shader_parameter('player_screen',cut)
