extends RefCounted

# Piccolo's spring key times, tuned for Godot Compatibility lighting.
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
	var sun = town.sun
	sun.rotation_degrees = Vector3(-lerpf(a.elevation,b.elevation,t),lerpf(a.yaw,b.yaw,t),0)
	sun.light_color = Color(direct,1)
	sun.light_energy = direct.a*1.36
	sun.shadow_opacity = .94-.52*night
	var world = town.world
	world.sun_yaw = sun.rotation.y
	for shadow in world.tree_shadows: shadow.rotation.y = world.sun_yaw
	for shadow in town.shadows: shadow.rotation.y = world.sun_yaw
	for shadow in town.troupe.shadows: shadow.rotation.y = world.sun_yaw
	var env = town.camera.environment
	env.ambient_light_color = Color(sky,1)
	env.ambient_light_energy = sky.a*.52
	env.fog_light_color = a.fog.lerp(b.fog,t)
	env.background_color = env.fog_light_color
	env.fog_density = .54+.4*mist
	env.fog_height = .4
	env.fog_height_density = .12*mist
	var distance = town.CAMERA_DISTANCE
	env.fog_depth_begin = distance+2.6-4.6*mist
	env.fog_depth_end = distance+17-7*mist
	town.grade.set_shader_parameter('dusk',night)
	world.sight.set_shader_parameter('dusk',lamps)
	for lamp in world.lamps: lamp.light_energy = .12+3.35*lamps
	if not town.mystery:
		for lamp in town.house_layer.lamps: lamp.light_energy = .12+3.35*lamps
	var tint = Color.WHITE.lerp(Color('8489bb'),night)
	for tree in world.grove: tree.modulate = Color(tint,tree.modulate.a)
