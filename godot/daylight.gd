extends RefCounted

# Interpolate the key light, atmospheric colors and practical lights together.
class SkyKey:
	var minute: int
	var name: String
	var elevation: float
	var yaw: float
	var sunlight: Color
	var sky: Color
	var fog: Color
	var mist: float
	var night: float
	var lamps: float

	func _init(time, title, altitude, azimuth, direct, ambient, haze, density, blend, lights):
		minute = time
		name = title
		elevation = altitude
		yaw = azimuth
		sunlight = Color(direct)
		sky = Color(ambient)
		fog = Color(haze)
		mist = density
		night = blend
		lamps = lights

# RGB is the tint; alpha stores light energy as a fraction of full intensity.
static var keys: Array[SkyKey] = [
	SkyKey.new(270,'拂晓',22,54,'87aaff36','8295d29a','53618b',.32,1,1),
	SkyKey.new(339,'日出',15,75,'ffad895e','ccaac6c0','e6a498',1,.76,.7),
	SkyKey.new(420,'清晨',28,62,'ffd49cda','b6d5ffed','ffe4c9',.76,.12,0),
	SkyKey.new(720,'正午',63,0,'fff7e6cc','afe2ffff','bfe8ff',0,0,0),
	SkyKey.new(1010,'午后',36,-48,'ffdbaceb','b4cff4ed','ffdeb0',.08,0,0),
	SkyKey.new(1053,'斜阳',25,-65,'ffad6bff','ecb6c1dc','ffb77c',.16,.16,0),
	SkyKey.new(1080,'日落',16,-76,'ff8346ec','deb0c9cd','ff8966',.27,.49,.28),
	SkyKey.new(1128,'暮色',12,-80,'ff90664c','b6a1dfb5','a377a4',.31,.86,.92),
	SkyKey.new(1155,'入夜',54,12,'91a9ff20','909de0ac','615883',.2,.99,1),
	SkyKey.new(1200,'夜晚',31,55,'89acff35','829cda9f','3e517e',.13,1,1),
	SkyKey.new(1410,'深夜',42,18,'779eff20','7589ce88','262e57',.37,1,.32),
]

static func apply(town, minute: int):
	var a = keys.back()
	var b = keys.front()
	for key in keys:
		if key.minute > minute:
			b = key
			break
		a = key
	var t = float(posmod(minute-a.minute,1440))/posmod(b.minute-a.minute,1440)
	var direct = a.sunlight.lerp(b.sunlight,t)
	var sky = a.sky.lerp(b.sky,t)
	var mist = lerpf(a.mist,b.mist,t)
	var night = lerpf(a.night,b.night,t)
	var lamps = lerpf(a.lamps,b.lamps,t)
	# The mirror has its own moonlight, fog and limited sight radius in Town.
	var forest: bool = town.precinct.active and not town.precinct.other and not town.sacred_art.active
	var autumn: bool = forest and not town.precinct.inside
	var haze: Color = a.fog.lerp(b.fog,t)
	if forest:
		# Keep the peach sunrise and red sunset between the gold and indigo keys.
		var noon := 1.0-smoothstep(0.0,.45,night)
		var moon := smoothstep(.72,1.0,night)
		direct = direct.lerp(Color('ffdfa1' if autumn else 'ffe1a9',direct.a),.62*noon)
		direct = direct.lerp(Color('82b8ff',.26),moon)
		sky = sky.lerp(Color('90b9df',.76) if autumn else Color('94c8df',.83),.84*noon)
		sky = sky.lerp(Color('738bdc',.59),moon)
		haze = haze.lerp(Color('a3c4c6' if autumn else 'afd0c2'),.58*noon).lerp(Color('293768'),moon)
		lamps = maxf(lamps,moon*.91)
	var overcast: float = town.climate.cloud
	var inside: bool = town.climate.sheltered
	var snow: bool = town.climate.snow
	var fill := Color('d2e6ff' if snow else 'b5c9ec').lerp(Color('748ccc'),night)
	sky = sky.lerp(Color(fill,sky.a),overcast*.76)
	haze = haze.lerp(fill,overcast*(.62-.4*night))
	direct = direct.lerp(Color(fill,direct.a),overcast*.64)
	lamps = maxf(lamps, .38 if inside else .21*overcast)
	if inside: sky = sky.lerp(Color('ffdfb9',sky.a),.57)
	var sun = town.sun
	var elevation := lerpf(a.elevation,b.elevation,t)
	if autumn: elevation -= 12.0*smoothstep(36.0,63.0,elevation)
	sun.rotation_degrees = Vector3(-elevation,lerpf(a.yaw,b.yaw,t),0)
	sun.light_color = Color(direct,1)
	sun.light_energy = direct.a*1.4*(1.0-.72*overcast)*(.38 if inside else 1.0)
	sun.shadow_opacity = (.95-.48*night)*(1.0-.65*overcast)
	var fine: bool = town.quality.level == town.quality.Level.HIGH
	sun.shadow_blur = .98+1.14*overcast+.26*night
	sun.light_angular_distance = (.52+.86*overcast) if fine else 0.0
	sun.light_volumetric_fog_energy = .54 if inside else .78
	var world = town.world
	world.sun_yaw = sun.rotation.y
	for shadow in world.tree_shadows: shadow.rotation.y = world.sun_yaw
	for shadow in town.shadows: shadow.rotation.y = world.sun_yaw
	for shadow in town.troupe.shadows: shadow.rotation.y = world.sun_yaw
	var env = town.camera.environment
	env.ambient_light_color = Color(sky,1)
	env.ambient_light_energy = sky.a*(.48+.085*night+overcast*(.29 if snow else .15))+(.21 if inside else 0.0)
	# Keep the reflection horizon bright enough for metal silhouettes without
	# lifting the camera background or flattening the shadows under the eaves.
	var dome: ProceduralSkyMaterial = env.sky.sky_material
	var horizon := Color(haze,1).lerp(Color(sky,1),.32).lerp(Color('8099e6'),.24*night)
	if town.precinct.other: horizon = Color('7361ab')
	dome.sky_horizon_color = horizon
	dome.ground_horizon_color = horizon
	dome.sky_top_color = Color(sky,1).lerp(Color('386fc0').lerp(Color('142454'),night),.63-.35*overcast)
	dome.ground_bottom_color = Color('766958').lerp(Color('192040'),night)
	dome.energy_multiplier = .53 if inside else 1.08
	env.fog_sun_scatter = 0.0 if inside else .15*(1.0-night)*(1.0-overcast)
	if RenderingServer.get_current_rendering_method() == 'forward_plus':
		env.glow_intensity = .32+.19*lamps+.06*overcast
		env.volumetric_fog_enabled = fine and not inside and (overcast > .5 or mist > .5 or night > .5)
		env.volumetric_fog_density = .009 if town.climate.sky == '雾' else .0013+.0014*overcast+.001*mist
		env.volumetric_fog_albedo = Color('f5eddf').lerp(Color('a5c1ff'),night)
	env.fog_light_color = haze
	env.background_color = env.fog_light_color
	env.fog_density = .54+.4*mist
	env.fog_height = .4
	env.fog_height_density = 0 if town.precinct.active else .12*mist
	var distance = town.camera.camera_distance
	env.fog_depth_begin = distance+2.6-4.6*mist
	env.fog_depth_end = distance+17-7*mist
	if forest:
		# Leave the near steps clear; separate successive ridges with depth haze.
		env.fog_depth_begin = distance+1.6-2.6*mist
		env.fog_depth_end = distance+14.0-4.0*mist
		env.fog_density = .65+.18*mist
	if autumn:
		# Sun-facing projection onto the ground plane, limited at low sun angles.
		var ray: Vector3 = sun.basis.z
		world.sight.set_shader_parameter('sun_slope',Vector2(ray.x,ray.z)/maxf(ray.y,.5))
		env.fog_depth_begin = distance+.85-1.7*mist
		env.fog_depth_end = distance+16.5-6.0*mist
		env.fog_density = .78+.09*mist
	if inside:
		env.fog_density *= .18
	elif town.climate.sky == '雾':
		env.fog_depth_begin = distance-2.3
		env.fog_depth_end = distance+7.8
		env.fog_density = .96
	else:
		env.fog_density = minf(.96,env.fog_density+.16*overcast)
	world.sight.set_shader_parameter('dapple',0.0 if inside else (1.0-overcast)*(1.0-night*.82))
	world.sight.set_shader_parameter('autumn',autumn)
	town.grade.set_shader_parameter('autumn',autumn)
	world.sight.set_shader_parameter('shrine',forest)
	town.grade.set_shader_parameter('dusk',night)
	world.sight.set_shader_parameter('dusk',lamps)
	var energy: float = .12+(4.15 if forest else 3.68)*lamps
	_lights(world,energy,forest)
	if not town.mystery:
		_lights(town.house_layer,energy,false)
		if not town.precinct.active: _lights(town.shrine_layer,energy,false)
		if town.wild:
			for cell in town.wild.patches:
				var patch = town.wild.patches[cell]
				if patch.lamps: _lights(patch,maxf(1.2,energy),false)

static func _lights(layer,energy: float,forest: bool):
	var halo_scale = lerpf(.26,1.0,smoothstep(.1,3.4,energy))/(1.8*32.0)
	for i in layer.lamps.size():
		var lamp = layer.lamps[i]
		lamp.light_energy = energy
		if forest: lamp.omni_range = maxf(lamp.omni_range,3.2)
		# Camera occlusion owns alpha; the estate entrance animates scale.
		layer.halos[i].pixel_size = lamp.omni_range*halo_scale
