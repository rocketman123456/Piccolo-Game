extends RefCounted

enum Level { ECONOMY, STANDARD, HIGH }
const LABELS = ['流畅','标准','精细']
const MIRRORS = [Vector2i(256,144),Vector2i(512,288),Vector2i(768,432)]
var path := 'user://graphics.cfg'
var level: Level = Level.STANDARD

func load_preferences():
	var config := ConfigFile.new()
	if config.load(path) != OK: return
	var value = config.get_value('graphics','quality',Level.STANDARD)
	if value is int and value in Level.values(): level = value

func apply_view(viewport: SubViewport,env: Environment,sun: DirectionalLight3D):
	var low := level == Level.ECONOMY
	viewport.scaling_3d_scale = .75 if low else 1.0
	viewport.msaa_3d = [Viewport.MSAA_DISABLED,Viewport.MSAA_4X,Viewport.MSAA_8X][level]
	sun.directional_shadow_max_distance = [28.,48.,64.][level]
	if RenderingServer.get_current_rendering_method() == 'forward_plus':
		env.ssao_enabled = not low
		env.glow_enabled = not low
		env.ssil_enabled = level == Level.HIGH
		env.ssr_max_steps = 72 if level == Level.HIGH else 36

func apply(town):
	apply_view(town.viewport,town.camera.environment,town.sun)
	if town.mystery: town.world.shops.mirror.size = MIRRORS[level]
	town.climate.invalidate()

func select(town,value: Level) -> String:
	level = value
	apply(town)
	var config := ConfigFile.new()
	config.set_value('graphics','quality',level)
	if config.save(path) != OK: return '已应用，但无法保存画质设置'
	return '画质 · '+LABELS[level]
