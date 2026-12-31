extends 'res://art.gd'

const Daylight = preload('res://daylight.gd')
var petals: Array[Sprite3D] = []
var shower := preload('res://rendering/environment/shower.gd').new()
var climate_day := -1
var light_minute := -1
var rain := false
# Natural variants retain the calendar's wet/dry and seasonal simulation rules.
const CLOUD = {'晴':0.0,'多云':.28,'阴':.56,'雾':.68,'小雨':.61,'雨':.79,'大雨':.96,'雷雨':1.0,'雪':.65,'大雪':.86}
const RAIN = {'小雨':.43,'雨':1.0,'大雨':1.55,'雷雨':1.85}
var preview := ''
var sky := '晴'
var cloud := 0.0
var snow := false
var sheltered := false
var storm_sun: DirectionalLight3D
var base_energy := 0.0
var elapsed := 0.0

func _ready():
	add_child(shower)
	var img = Image.create(3,2,false,Image.FORMAT_RGBA8)
	img.fill(Color('ffcfce'))
	img.set_pixel(0,0,Color.TRANSPARENT)
	var texture = ImageTexture.create_from_image(img)
	var material = ShaderMaterial.new()
	material.shader = preload('res://field_sprite.gdshader')
	material.set_shader_parameter('pigment',texture)
	for i in 76:
		var petal = sprite(texture,Vector3.ZERO,.028)
		petal.material_override = material
		petals.append(petal)

func invalidate():
	climate_day = -1
	light_minute = -1

func menu(town):
	var options = {'恢复自动天气':_choose.bind(town,'')}
	for kind in CLOUD: options[kind] = _choose.bind(town,kind)
	town.menu('天气调试　·　'+(preview if preview else '自动天气')+'　/　预览画面与配乐',options,menu.bind(town))

func _choose(town,kind: String):
	town.night_rain = false
	preview = kind
	invalidate()
	return '天气调试 · '+kind if kind else '已恢复自动天气'

func _natural(town,day: int) -> String:
	if day == -2: return '晴'
	var kind = town.weather(day)
	if day == 0: return kind
	var roll = posmod(hash(day+731),10)
	match kind:
		'雨': return '小雨' if roll < 3 else ('雷雨' if roll == 9 else ('大雨' if roll >= 7 else '雨'))
		'阴': return '雾' if roll < 2 else ('多云' if roll < 6 else '阴')
		'雪': return '大雪' if roll < 3 else '雪'
	return kind

func refresh(town):
	var day = -2 if town.static_street() else town.today()
	var inside = town.indoors or (not town.mystery and not town.precinct.active and town.cabin.inside)
	if town.wild and town.precinct.active and not inside:
		inside = town.wild.key(town.player) in town.wild.build.data.roofs
	if climate_day == day and sheltered == inside: return
	sheltered = inside
	climate_day = day
	light_minute = -1
	sky = preview if preview else ('雨' if town.night_rain else _natural(town,day))
	cloud = CLOUD[sky]
	var time = '春' if town.static_street() else town.season(day)
	rain = sky in RAIN
	snow = sky in ['雪','大雪']
	var wet = rain and not sheltered
	var amount: float = RAIN.get(sky,0.0) if wet else 0.0
	var frost = (1.0 if sky == '大雪' else .56) if snow and not sheltered else 0.0
	shower.visible = wet or frost > 0.0
	if shower.visible: shower.configure(amount,frost)
	_surface_weather(town.world.sight,amount,frost)
	if town.mystery:
		town.world.shops.glazing.set_shader_parameter('raining',rain)
		_surface_weather(town.world.shops.road,amount,frost)
		town.world.shops.road.set_shader_parameter('actor_count',town.actors.size())
	town.grade.set_shader_parameter('wetness',minf(1.0,amount*.78))
	if RenderingServer.get_current_rendering_method() == 'forward_plus':
		var quality = town.quality
		town.camera.environment.ssr_enabled = quality.level == quality.Level.HIGH or (quality.level == quality.Level.STANDARD and wet and not town.mystery)
	var tint = Color('ff8740') if time == '秋' else Color.WHITE
	for flake in petals:
		flake.visible = not shower.visible and not sheltered and time in ['春','秋']
		flake.modulate = tint

func _surface_weather(material: ShaderMaterial,amount: float,frost: float):
	material.set_shader_parameter('raining',amount > 0.0)
	material.set_shader_parameter('rain_rate',amount)
	material.set_shader_parameter('snow_cover',frost)

func light_at(town,now: int):
	if light_minute == now: return
	light_minute = now
	var minute := 1230 if town.precinct.other else now
	town.music.select(town.travel.current(),minute,sky)
	Daylight.apply(town,minute)
	storm_sun = town.sun if sky == '雷雨' and not sheltered else null
	base_energy = town.sun.light_energy
	if town.mystery:
		town.world.shops.road.set_shader_parameter('dusk',town.world.sight.get_shader_parameter('dusk'))
		town.world.shops.road.set_shader_parameter('dapple',town.world.sight.get_shader_parameter('dapple'))
		if town.night_rain:
			town.camera.environment.fog_light_color = Color('121d3a')
			town.camera.environment.background_color = town.camera.environment.fog_light_color
		if rain and not sheltered: town.world.shops.reflect_light(town.camera.environment)
	if town.precinct.other:
		town.camera.environment.fog_light_color = Color('161527')
		town.camera.environment.background_color = town.camera.environment.fog_light_color
		town.camera.environment.ambient_light_color = Color('8295d4')
		town.camera.environment.ambient_light_energy = .43
	else:
		town.grade.set_shader_parameter('veil',Vector4.ZERO)

func present(delta: float,focus: Vector3,ground: float):
	elapsed += delta
	if storm_sun:
		# A distant sheet of lightning, not a full-screen strobe.
		var phase = fposmod(elapsed,11.7)
		storm_sun.light_energy = base_energy+.78*maxf(0.0,1.0-absf(phase-4.5)*3.4)
	if shower.visible: shower.position = focus
	elif petals[0].visible:
		for i in petals.size():
			var t = elapsed + 2.731*i
			# Wrap the particle field around the camera without dragging flakes with the player.
			var x = focus.x+fposmod(t*.86+i*31-focus.x,20)-10
			var z = focus.z+fposmod(i*3.782-focus.z,16)-8
			petals[i].position = Vector3(x,ground+5-fposmod(t*.53,5),z+sin(t*1.5)*.46)
			petals[i].rotation.z = t*2
