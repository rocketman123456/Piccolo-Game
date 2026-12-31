extends Node

const Art = preload('res://art.gd')
const Pixels = preload('res://pixels.gd')
const Street = preload('res://street.gd')
const Fields = preload('res://fields.gd')
const Cabin = preload('res://cabin.gd')
const Scenery = preload('res://scenery.gd')
const Hud = preload('res://ui/hud.tscn')
const VIEW = Vector2i(1280,720)
const COMPASS = ['北','西','南','东']
const Router = preload('res://core/input/input_router.gd')
const Session = preload('res://gameplay/interaction/interaction_session.gd')
var session = Session.new()
var heading := Vector2.DOWN
var story = Street.new()
const Bag = preload('res://bag.gd')
const Supplies = preload('res://supplies.gd')
var residence = Cabin.new()
var cabin = residence
var bag = cabin.bag
var farm = Fields.new(bag)
var pack = preload('res://ui/pack.tscn').instantiate()
var supplies = Supplies.new()
var life = preload('res://life.gd').new()
var life_layer
var shrine = preload('res://shrine.gd').new()
var shrine_layer
var precinct = preload('res://precinct.gd').new()
var sacred_art = preload('res://sacred_art.gd').new()
const Mountain = preload('res://mountain.gd')
const MountainWorld = preload('res://world/mountain/mountain.gd')
var mountain = Mountain.new()
enum SessionMode { NORMAL, STREET, ESTATE, HONMACHI }
enum InteractionMode { EXPLORE, MENU, BUILD, INVENTORY, DIALOGUE }
@export var mode: SessionMode = SessionMode.NORMAL
var street_visit: bool:
	get: return mode != SessionMode.NORMAL
var travel = preload('res://travel.gd').new(self)
var notebook = preload('res://ui/notebook.gd').new(self)
var clock := preload('res://core/time/calendar.gd').new()
var climate := preload('res://rendering/environment/climate.gd').new()
var quality := preload('res://core/settings/quality.gd').new()
var saves := preload('res://core/save/coordinator.gd').new(self)
var speed: float:
	get: return clock.speed
	set(value): clock.speed = value
var night_rain = false
var persistence = true
var journal
var wild
var first_day: Dictionary
var autosave_due = false
var save_in = 90.0
var retry_in = 0.0
var supply_layer
var mystery := false
var minutes: float:
	get: return clock.minutes
	set(value): clock.minutes = value
var quarter = 0
var positions = [Vector2(.55,1.5), Vector2(-3.1,-.65)]
var street_floor = 0
var indoors: bool:
	get: return world.shops.active != null if mystery else precinct.active and (precinct.inside or sacred_art.active != null or mountain_house and mountain_house.inside)
var player: Vector2
var viewport = SubViewport.new()
var camera = preload('res://rendering/camera/camera_rig.tscn').instantiate()
var sun = DirectionalLight3D.new()
var hud = Hud.instantiate()
const ENTRY_DURATION := 7.5
var entry_time := -1.0
var minimap = preload('res://ui/minimap.tscn').instantiate()
var atlas = preload('res://ui/atlas.tscn').instantiate()
var grade = ShaderMaterial.new()
const Development = preload('res://main/development.gd')
var development: Development
var world
var house_layer
var mountain_house_layer
var mountain_house
var ghost_layer
var pack_button = Button.new()
var field_layer
const Actor = preload('res://actors/player/player.gd')
const PlayerScene = preload('res://actors/player/player.tscn')
var actors: Array[Actor] = []
var shadows: Array[MeshInstance3D] = []
const Looks = preload('res://looks.gd')
const Animals = preload('res://animals.gd')
var recipes: Array = []
var animals: Array = []
var troupe
var artists = []
var dresser
var styling: bool:
	get: return dresser != null and dresser.visible
var hotbar = preload('res://hotbar.gd').new()
var commands = preload('res://actions.gd').new()
const Interaction = preload('res://interaction.gd')
var controls = Interaction.new()
var controls_dirty = true
var pad = preload('res://core/input/controller.gd').new()
var sounds = preload('res://sounds.gd').new()
var music = preload('res://music.gd').new()
var feet = PackedVector3Array()
var street_closeup = false
var shower: MultiMeshInstance3D:
	get: return climate.shower
var facing = 0
var gait = ''
var stride = 0.0
const WALK_SPEED = 3.7
const RUN_SPEED = 6.1
var notice = ''
var remaining = 0.0
var date_origin: int:
	get: return clock.date_origin

func _ready():
	add_child(sounds)
	add_child(music)
	pack.sounds = sounds
	pack.cabin = cabin
	commands.sounds = sounds
	if Development.enabled():
		development = Development.new()
		recipes = Looks.load_recipes(Looks.PATH,Looks)
		animals = Looks.load_recipes(Animals.PATH,Animals)
	else:
		for i in Looks.DEFAULTS.size(): recipes.append(Looks.preset(i))
		for i in Animals.DEFAULTS.size(): animals.append(Animals.preset(i))
	feet.resize(4)
	for recipe in recipes: artists.append(Pixels.new(recipe))
	viewport.size = VIEW
	viewport.own_world_3d = true
	viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	add_child(viewport)
	var display = TextureRect.new()
	display.size = Vector2(VIEW)
	display.texture = viewport.get_texture()
	display.texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
	grade.shader = preload('res://spring.gdshader')
	display.material = grade
	display.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(display)
	add_child(hud)
	minimap.town = self
	hud.add_child(minimap)
	pack_button.text = '随身背包'
	pack_button.position = Vector2(1088,83)
	pack_button.size = Vector2(164,46)
	pack_button.focus_mode = Control.FOCUS_NONE
	pack_button.add_theme_font_size_override('font_size',19)
	pack_button.pressed.connect(key.bind(KEY_I))
	hud.add_child(pack_button)
	hud.setup_actions(self)
	update_controls()
	hotbar.bag = bag
	hotbar.picked.connect(_pick_slot)
	hotbar.tools = {0:'单件放置',KEY_DELETE:'单件拆除',KEY_L:'直线',KEY_U:'矩形',KEY_O:'绘制房间',KEY_J:'自动铺顶',Cabin.HOUSE:'整屋落成',Cabin.FURNISH:'摆家具',
		KEY_K:'区域拆除',KEY_P:'区域涂装',KEY_EQUAL:'替换材质',KEY_C:'吸管取样',KEY_HOME:'框选移动',KEY_INSERT:'框选复制',KEY_T:'房间模板',KEY_M:'移动',KEY_9:'复制'}
	hud.add_child(hotbar)
	hud.more.pressed.connect(key.bind(KEY_V))
	pack.size = Vector2(1280,720)
	pack.equipped.connect(selection_changed)
	pack.changed.connect(func(): controls_dirty = true)
	pack.more_requested.connect(key.bind(KEY_V))
	hud.add_child(pack)
	pack.hide()
	hud.add_child(commands)
	atlas.town = self
	hud.add_child(atlas)
	add_child(pad)
	var env := Environment.new()
	camera.environment = env
	env.background_mode = Environment.BG_COLOR
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_sky_contribution = 0.0
	env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	env.sky = Sky.new()
	env.sky.radiance_size = Sky.RADIANCE_SIZE_128
	env.sky.process_mode = Sky.PROCESS_MODE_INCREMENTAL
	var horizon := ProceduralSkyMaterial.new()
	horizon.sky_curve = .34
	horizon.ground_curve = .29
	horizon.sun_angle_max = 4.0
	env.sky.sky_material = horizon
	env.fog_enabled = true
	env.fog_mode = Environment.FOG_MODE_DEPTH
	if RenderingServer.get_current_rendering_method() == 'forward_plus':
		env.ssao_radius = .71
		env.ssao_intensity = 1.48
		env.ssao_detail = .58
		env.ssao_light_affect = .12
		env.ssil_radius = 2.3
		env.ssil_intensity = .86
		env.ssr_depth_tolerance = .16
		env.volumetric_fog_length = 49.0
		env.volumetric_fog_ambient_inject = .24
		env.volumetric_fog_anisotropy = .34
		env.volumetric_fog_temporal_reprojection_amount = .78
		env.glow_hdr_threshold = 1.02
		env.glow_hdr_scale = 1.18
		env.glow_hdr_luminance_cap = 7.5
		env.set_glow_level(0,.23)
		env.set_glow_level(1,.53)
		env.set_glow_level(2,.37)
		env.set_glow_level(3,.19)
		env.set_glow_level(4,.09)
		env.tonemap_mode = Environment.TONE_MAPPER_FILMIC
		env.tonemap_exposure = 1.08
		env.tonemap_white = 5.0
	viewport.add_child(camera)
	sun.shadow_bias = .035
	sun.shadow_normal_bias = .42
	sun.light_specular = .68
	sun.directional_shadow_blend_splits = true
	sun.shadow_enabled = true
	viewport.add_child(sun)
	viewport.add_child(climate)
	clock.day_changed.connect(climate.invalidate.unbind(1))
	quality.load_preferences()
	saves.start(development)

func quality_menu():
	var options := {}
	for i in quality.LABELS.size():
		options[quality.LABELS[i]+('　·　当前' if quality.level == i else '')] = quality.select.bind(self,i)
	menu('画质设置',options,quality_menu)

func visit_street(destination := Vector2(-3.1,-.65)):
	if precinct.other: return
	if wild:
		wild.build.leave_upper(wild)
		wild.beasts.stay_on_mountain(wild)
	precinct.inside = false
	precinct.lodging_floor = 0
	precinct.active = false
	positions[1] = destination
	street_floor = 0
	load_area(true)
	tell('M 地图　·　Tab 手帐')

func return_mountain():
	story.calendar = false
	precinct.active = true
	precinct.pos = precinct.SPAWN
	night_rain = false
	load_area(false)
	sounds.play('page')

func tell(message: String):
	notice = message
	remaining = 3.5

func menu(title: String,options: Dictionary,refresh = Callable(),stay = true):
	var actions = {}
	for label in options:
		var callback = options[label]
		actions[label] = run_option.bind(callback) if callback.is_valid() else Callable()
	commands.populate(title,actions,pad.active,null,refresh,stay)

func run_option(callback: Callable):
	var message = callback.call()
	if message is String and message: tell(message)
	controls_dirty = true
	if wild: save_in = minf(save_in,5)
	else: hotbar.sync()
	return message

func today() -> int:
	return clock.today()

func season(day: int) -> String:
	return clock.season(day)

func weather(day: int) -> String:
	return clock.weather(day)

func advance(amount: float):
	clock.advance(self,amount)

func sleep_night() -> String:
	advance((today()+1)*1440+360-minutes)
	if wild:
		wild.energy = 100
		if precinct.active and wild.build.sheltered(wild):
			wild.effect('勤作',360)
			wild.effect('保暖',360)
			return '屋内安睡　·　体力恢复，勤作和保暖持续至正午'
		return '早上六点 · '+weather(today())+' · 体力恢复'
	return '早上六点 · '+weather(today())+' · '+life.planner.brief(self)

func wait_hours(n: int) -> String:
	advance(n*60)
	return '已等待 %d 小时' % n

func wait_until(hour: int) -> String:
	var next = today()*1440+hour*60
	if next <= minutes: next += 1440
	advance(next-minutes)
	return '已等到 %02d:00' % hour

func set_speed(multiplier: float) -> String:
	speed = multiplier
	return '时速 × %s' % speed

func calendar_menu():
	var choices = {
		'睡到明早六点':sleep_night,'等待一小时':wait_hours.bind(1),'等待六小时':wait_hours.bind(6),
		'等到中午 12:00':wait_until.bind(12),'等到傍晚 18:00':wait_until.bind(18),
		'慢速 · 每天 40 分钟':set_speed.bind(.5),'正常 · 每天 20 分钟':set_speed.bind(1.0),'快速 · 每天 10 分钟':set_speed.bind(2.0)}
	menu('北山日历  ·  %s季  ·  明天%s  ·  时速 × %s' % [season(today()),weather(today()+1),speed],choices)

func save_menu():
	saves.save_menu()

func _notification(what):
	if what in [NOTIFICATION_WM_WINDOW_FOCUS_OUT,NOTIFICATION_WM_MOUSE_EXIT] and cabin and cabin.dragging: _cancel_drag()
	if what == NOTIFICATION_WM_CLOSE_REQUEST and journal: saves.request_close()

func set_outfit(id: int):
	if recipes[0].outfit == id: return
	recipes[0].outfit = id
	artists[0] = Pixels.new(recipes[0])
	if actors: actors[0].pose(artists[0].frame(0,0,''))

func change_looks(next: Array):
	recipes = next
	for i in recipes.size():
		artists[i] = Pixels.new(recipes[i])
		if i < actors.size(): actors[i].pose(artists[i].frame(0,0,''))
	save_style(Looks.PATH,recipes)

func change_animals(next: Array):
	animals = next
	var time = troupe.time
	troupe.free()
	place_animals(time)
	save_style(Animals.PATH,animals)

func place_animals(time: float):
	troupe = preload('res://animal_troupe.gd').new()
	world.add_child(troupe)
	if precinct.active: return
	troupe.setup(world,animals,mystery)
	troupe.tick(time,quarter)
	troupe.footfall.connect(animal_step)

func animal_step(pos: Vector2, species: int, running: bool):
	var distance = player.distance_to(pos)
	if distance >= 4.5: return
	var pitch = 1.75 - Animals.HEIGHT_RATIOS[species]
	var db = (-10.0 if running else -14.0) + linear_to_db(1.0-distance/4.5)
	sounds.play(world.surface(pos),db,pitch)

func footing() -> String:
	if mystery and world.shops.at(player): return 'wood'
	if precinct.active and sacred_art.home_at(player): return 'wood'
	if precinct.active:
		if precinct.inside: return 'wood'
		return 'stone' if Mountain.trail(player.x,player.y) or cabin.lot_bounds.has_point(player) else 'soil'
	if not mystery:
		if cabin.ground >= Cabin.DECK: return 'wood'
		if Fields.BEDS.has_point(player) or (farm.expanded and Fields.EXTENSION.has_point(player)): return 'soil'
	return world.surface(player)

func save_style(path: String, styles: Array):
	if not Looks.save_recipes(path,styles):
		notice = '造型已应用，但未能写入本地'
		remaining = 3

func enter_precinct():
	positions[0] = player
	precinct.active = true
	precinct.pos = precinct.SPAWN
	refresh_precinct()

func refresh_precinct():
	autosave_due = true
	if world is MountainWorld and precinct.active and cabin == precinct.building and world.can_reuse(precinct):
		player = precinct.pos
		session.cancel()
		pack.hide()
		facing = 0
		heading = Vector2.DOWN.rotated(-quarter*PI/2)
		stride = 0
		remaining = 0
		world.place(self)
		camera.reset_focus()
		controls_dirty = true
		climate.invalidate()
		minimap.refresh()
		step(0)
	else: load_area(false,true)
	sounds.play('page')

func _create_world(to_street: bool):
	precinct.active = not to_street
	if to_street: return preload('res://world/shopping_street/shopping_street.tscn').instantiate()
	return preload('res://world/mountain/mountain.tscn').instantiate()

func load_area(to_street: bool,restoring = false):
	commands.dismiss()
	if entry_time >= 0: finish_entry()
	street_closeup = false
	hud.show()
	controls_dirty = true
	climate.invalidate()
	camera.reset_focus()
	if world:
		if not restoring:
			positions[int(mystery)] = player
			autosave_due = true
		farm.clear_selection()
		farm.stop_work()
		world.free()
	mystery = to_street
	clock.set_story_mode(static_street())
	commands.era = clock.era
	world = _create_world(to_street)
	grade.set_shader_parameter('arcade',mystery)
	ghost_layer = null
	facing = 0
	heading = Vector2.DOWN.rotated(-quarter*PI/2)
	session = Session.new()
	pack.hide()
	mountain_house = null
	mountain_house_layer = null
	cabin = precinct.lot(self) if precinct.active else residence
	pack.cabin = cabin
	player = precinct.pos if precinct.active else positions[int(mystery)]
	stride = 0.0
	remaining = 0
	viewport.add_child(world)
	world.sun_yaw = sun.rotation.y
	world.mount(self)
	if mystery and story.text:
		var who = story.target(player)
		if who: _face_subject(who)
	quality.apply(self)
	actors.clear()
	shadows.clear()
	for i in (4 if mystery else 1):
		var actor: Actor = PlayerScene.instantiate()
		actor.mount(world,artists[i].frame(0,0,''),mystery and i == 0)
		actors.append(actor)
		shadows.append(actor.shadow)
	place_animals(0)
	for i in 3:
		hud.names[i].visible = mystery
		hud.names[i].text = Street.NAMES[i]
	hud.title.text = '鸣坂异闻　·　失约' if mystery else '北山神社'
	if precinct.active: hud.title.text = '北山神社　·　'+('里世界' if precinct.other else '表世界')
	update_controls()
	minimap.refresh()
	step(0)
	start_entry()

func toggle_night_rain():
	climate.preview = ''
	night_rain = not night_rain
	climate.invalidate()

func refresh_life():
	if not mystery and not precinct.active: life_layer = redraw(life,life_layer)

func refresh_house():
	if cabin == mountain_house: mountain_house_layer = redraw(cabin,mountain_house_layer)
	elif not mystery: house_layer = redraw(cabin,house_layer)
	minimap.queue_redraw()

func refresh_farm():
	if mystery or precinct.active: return
	farm.tick(0,player)
	farm.redraw(field_layer)
	controls_dirty = true
	minimap.queue_redraw()

func redraw(model, old):
	if model is Cabin:
		climate.invalidate()
		world.occluders.invalidate_house()
		return model.redraw(world,old)
	if old: old.free()
	var layer = Art.new()
	layer.cube = world.cube
	layer.sight = world.sight
	world.add_child(layer)
	if model is Callable: model.call(layer)
	else: model.draw(layer)
	layer.finish()
	return layer

func refresh_ghost():
	ghost_layer = cabin.redraw_ghost(world,ghost_layer,player)
	if ghost_layer: ghost_layer.visible = not hotbar.stage

func plan_height(cell: Vector2i) -> float:
	if cabin == mountain_house: return cabin.surface(cell,cabin.level)
	return cabin.level*Cabin.RISE+Cabin.DECK

func _cancel_drag():
	cabin.pointer_cancel()
	refresh_ghost()
	controls_dirty = true

func _input(event: InputEvent):
	if not cabin.dragging or not event is InputEventMouseButton: return
	if event.button_index == MOUSE_BUTTON_LEFT and not event.pressed:
		if get_viewport().gui_get_hovered_control() or not Rect2(Vector2.ZERO,Vector2(VIEW)).has_point(event.position):
			_cancel_drag()
		else: _unhandled_input(event)
		get_viewport().set_input_as_handled()

func _unhandled_input(event: InputEvent):
	if not event is InputEventMouse or interaction_mode() not in [InteractionMode.EXPLORE,InteractionMode.BUILD] or session.pending.is_valid() or session.preparing: return
	if wild and not cabin.editing and event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_RIGHT:
		perform(&'secondary')
		return
	if precinct.active and not cabin.editing:
		if wild and hotbar.is_visible_in_tree() and not precinct.inside and event is InputEventMouseButton and event.pressed and event.button_index==MOUSE_BUTTON_LEFT:
			var k = wild.target()
			var center = Vector3(k.x,wild.ground(wild.pos(k))+.09,k.z)
			var hit_cell = Plane(Vector3.UP,center.y).intersects_ray(camera.project_ray_origin(event.position),camera.project_ray_normal(event.position))
			if hit_cell!=null and absf(hit_cell.x-center.x)<=.5 and absf(hit_cell.z-center.z)<=.5:
				perform(&'interact')
		return
	if mystery: return
	if event is InputEventMouseButton and event.pressed and event.button_index in [MOUSE_BUTTON_WHEEL_UP,MOUSE_BUTTON_WHEEL_DOWN]:
		if hotbar.stage: key(KEY_UP if event.button_index == MOUSE_BUTTON_WHEEL_UP else KEY_DOWN)
		elif not cabin.demolishing: pad.cycle(-1 if event.button_index == MOUSE_BUTTON_WHEEL_UP else 1)
		return
	if hotbar.stage: return
	if not cabin.editing and not (event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT): return
	var pixel = event.position
	var plane = Plane(Vector3.UP,plan_height(cabin.cell_at(player)) if cabin.editing else 0.0)
	var origin = camera.project_ray_origin(pixel)
	var ray = camera.project_ray_normal(pixel)
	if not cabin.editing and shrine.BOX.intersects_ray(origin,ray) != null:
		farm.clear_selection()
		if shrine.near(player) or player.distance_squared_to(shrine.GATE) < .85: key(KEY_F)
		else: tell('沿石路向北，走近登山路标进入神社')
		return
	var hit = plane.intersects_ray(origin,ray)
	if hit == null: return
	if not cabin.editing:
		var result = farm.select_at(player,Vector2(hit.x,hit.z))
		controls_dirty = true
		if result == 'ok': key(KEY_F)
		elif result: tell(result)
		return
	var cell = cabin.cell_at(Vector2(hit.x,hit.z))
	if cabin == mountain_house and cabin.lot.has_point(cell):
		hit = Plane(Vector3.UP,plan_height(cell)).intersects_ray(origin,ray)
		if hit != null: cell = cabin.cell_at(Vector2(hit.x,hit.z))
	if not cabin.lot.has_point(cell):
		if cabin.dragging: _cancel_drag()
		return
	if cabin.dragging or cabin.can_drag() and event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT and event.pressed:
		if event is InputEventMouseMotion: cabin.pointer_move(cell,player)
		elif event.button_index != MOUSE_BUTTON_LEFT:
			_cancel_drag()
			return
		elif event.pressed: cabin.pointer_begin(cell,player)
		else:
			var message = build(KEY_F,cell)
			if message: tell(message)
			return
		controls_dirty = true
		refresh_ghost()
		return
	if cabin.tool == Cabin.HOUSE:
		cell = (cell-Cabin.ROOM_SIZE/2).clamp(Vector2i.ZERO,cabin.lot.size-Cabin.ROOM_SIZE)
	if cell != cabin.cursor:
		cabin.point(cell)
		controls_dirty = true
		cabin.refresh(player)
		refresh_ghost()
		remaining = 0
	if event is InputEventMouseButton and event.pressed:
		if event.button_index == MOUSE_BUTTON_LEFT: key(KEY_F)
		elif event.button_index == MOUSE_BUTTON_RIGHT: key(Interaction.PICK_TOOL if cabin.demolishing else KEY_R)

const COMPONENTS = {KEY_L:[Bag.WALL,Bag.FENCE],KEY_U:[Bag.BOARD,Bag.ROOF],Cabin.FURNISH:preload('res://hotbar.gd').FURNITURE,
	KEY_P:[Bag.BOARD,Bag.WALL,Bag.WINDOW,Bag.DOOR,Bag.ROOF,Bag.LANTERN,Bag.TABLE,Bag.SCREEN,Bag.FENCE]}

func _choose_tool():
	hotbar.stage = 1
	hotbar.choices = []
	hotbar.sync()
	controls_dirty = true
	if ghost_layer: ghost_layer.hide()

func _accept_slot():
	var tool = hotbar.tool
	if hotbar.stage == 1:
		cabin.reset_tool()
		if tool == 0 or tool in COMPONENTS:
			hotbar.stage = 2
			hotbar.choices = COMPONENTS.get(tool,[])
			if hotbar.choices and bag.selected not in hotbar.choices:
				bag.equip(bag.find_slot(hotbar.choices[0]))
			if tool == Cabin.FURNISH: cabin.focus_furniture(player)
			selection_changed()
			return
	hotbar.stage = 0
	if tool and tool != Cabin.FURNISH:
		build(tool)
	else:
		selection_changed()

func _pick_slot(row: int,index: int):
	if session.pending.is_valid() or atlas.visible or commands.visible or pack.visible or styling: return
	if not cabin.editing:
		bag.equip(index)
		selection_changed()
	elif row == 1:
		hotbar.tool = index
		hotbar.stage = 1
		_accept_slot()
	elif hotbar.stage == 2 or (not hotbar.stage and not cabin.demolishing and (not cabin.tool or cabin.tool in COMPONENTS)):
		bag.equip(index)
		if hotbar.stage: _accept_slot()
		else: selection_changed()

func select_plot(code: int):
	var direction = {KEY_UP:Vector2.UP,KEY_DOWN:Vector2.DOWN,KEY_LEFT:Vector2.LEFT,KEY_RIGHT:Vector2.RIGHT}[code]
	var result = farm.select_dir(player,direction.rotated(-quarter*PI/2))
	controls_dirty = true
	if result == 'ok': remaining = 0
	else: tell(result)

func selection_changed():
	if cabin.dragging: _cancel_drag()
	sounds.play('select')
	controls_dirty = true
	if cabin.editing and not hotbar.stage:
		cabin.refresh(player)
		refresh_ghost()
	elif hotbar.stage and ghost_layer: ghost_layer.hide()
	hotbar.sync()

func _unhandled_key_input(event: InputEvent):
	var command = Router.command(self,event)
	if command:
		if Router.plot_modifier(event) and command in Router.ARROWS and not mystery and not precinct.active and not pad.navigating() and not session.pending.is_valid():
			select_plot(command)
		else: key(command)
		get_viewport().set_input_as_handled()

func face(input: Vector2):
	if input.is_zero_approx(): return
	heading = input.normalized().rotated(-quarter*PI/2)

func movement() -> Vector2:
	return pad.movement()

func commit_session():
	remaining = 0
	heading = session.toward
	var who = session.target
	sounds.play('talk' if session.partner or who in story.neighbors.NAMES else ('piano' if who == '钢琴' else 'page'))
	if wild and who in Street.NAMES:
		session.release()
		wild.market.resident(wild,who)
	elif who in story.errands.OFFERS or who == '千代婆婆':
		session.release()
		story.errands.visit(self,who)
	else: story.open(who)
	minimap.refresh()
	controls_dirty = true

func _face_subject(who: String):
	session.start(who,story.point(who)-player,heading,false,Vector2.ZERO)
	session.preparing = false
	heading = session.toward

func converse(who: String):
	_face_subject(who)
	story.open(who)
	minimap.refresh()
	controls_dirty = true

func begin(clip: String, target: Vector2, effect: Callable, duration := .58, impact := .62):
	session.perform(clip,target-player,effect,duration,impact)
	if target != player: heading = session.toward
	remaining = 0
	controls_dirty = true

func _cut_root(i: int):
	begin('axe',supplies.points[i],collect.bind(i,true))

func collect(i: int,root = false) -> String:
	var target = supplies.root_nearby(player) if root else supplies.nearby(player)
	if target != i: return '采集目标已变化'
	var result = supplies.uproot(bag,i) if root else supplies.collect(bag,i)
	if supplies.last_success:
		sounds.play(['chop','mine','glass','gather'][supplies.type_at(i)])
		supply_layer = redraw(supplies,supply_layer)
	else: sounds.play('error')
	return result

func use_mountain_house():
	var item = mountain_house.nearby(player)
	if item: begin('reach',item.bounds().get_center(),use_house.bind(item,mountain_house),.36)

func use_house(item,model = cabin) -> String:
	if model.nearby(player) != item: return '已离开交互范围'
	var was_open = item.opened
	var result = model.interact(player) if item.kind in [Cabin.DOOR,Cabin.LAMP,Cabin.LANTERN] else life.interact(self,item,model)
	match item.kind:
		Cabin.DOOR:
			if was_open == item.opened: sounds.play('error')
			else: sounds.play('open' if item.opened else 'close')
		Cabin.CABINET,Cabin.FRIDGE: sounds.play('drawer')
		Cabin.TABLE,Cabin.BOOKCASE,Cabin.DESK: sounds.play('page')
		Cabin.BED,Cabin.SOFA,Cabin.SCREEN: sounds.play('cloth')
		Cabin.TV,Cabin.LAMP,Cabin.LANTERN: sounds.play('glass')
		_: sounds.play('knock')
	if was_open != item.opened:
		if model == mountain_house: mountain_house_layer = redraw(model,mountain_house_layer)
		else: refresh_house()
		autosave_due = true
	return result

func interaction() -> String:
	if cabin.editing: return build(KEY_F)
	var job = controls.job
	if job == 'gate':
		enter_precinct()
		return ''
	if job == 'ferment': return life.kitchen.ferment(self)
	if job == 'craft':
		life.crafting.menu(self)
		return ''
	if job == 'site': return build(KEY_B)
	if job == 'house':
		var item = cabin.nearby(player)
		var clip = 'inspect' if item.kind in [Cabin.TABLE,Cabin.BOOKCASE,Cabin.DESK] else 'reach'
		begin(clip,item.bounds().get_center(),use_house.bind(item),.36)
		return ''
	if not job: return ''
	var tool = controls.tool
	if controls.resource >= 0 and bag.selected != tool:
		var slot = bag.find_slot(tool)
		if slot < 0: return '背包中没有'+Bag.NAMES[tool]
		bag.equip(slot)
		hotbar.sync()
	if controls.reason:
		sounds.play('error')
		return controls.reason
	var resource = controls.resource
	if resource >= 0 and supplies.growing.has(resource):
		menu('砍掉树根后，这里将不再长树',{'保留树根 · 等待长成':Callable(),'砍掉树根 · 消耗 1 点斧头耐久':_cut_root.bind(resource)})
	elif resource >= 0: begin(TOOL_CLIPS[tool],supplies.points[resource],collect.bind(resource))
	elif job == 'chest': begin('reach',farm.target_point(player),open_chest.bind(farm.chest_at(player)),.36)
	elif job == 'inspect':
		begin('inspect',farm.target_point(player),Callable(),.36)
		remaining = 2.2
		return farm.key(KEY_F,player)
	else: begin_field(job)
	return ''

func begin_field(job: String):
	var point = farm.target_point(player)
	begin('gather' if job == 'fertilize' else job,point,tend.bind(job,point))

func tend(job: String, point: Vector2) -> String:
	if farm.target_point(player) != point or farm.action(player) != job: return '地块状态已变化'
	var id = bag.selected
	var before = bag.items[id]
	var result = farm.key(KEY_F,player)
	if job == 'fertilize': sounds.play('gather',-5.0)
	else: sounds.play(job if bag.items[id] < before else 'error')
	return result

func open_chest(chest) -> String:
	if (chest == bag.shipping or chest == bag.storage) and farm.chest_at(player) != chest: return '已离开箱子'
	sounds.play('open')
	pack.show_pack(bag,false,chest)
	return ''

const TOOL_CLIPS = {Bag.HAMMER:'hammer',Bag.AXE:'axe',Bag.PICK:'pick',Bag.BASKET:'gather'}

func open_floor_plan(id: String = ''):
	if not mountain_house or cabin.editing: return
	if precinct.inside or sacred_art.active or wild.build.upstairs(wild) or wild.beasts.riding(wild):
		tell('请先下马、离开公共建筑或回到地面')
		return
	commands.dismiss()
	minimap.stop()
	cabin = mountain_house
	pack.cabin = cabin
	build(KEY_B)

	if not id: id = wild.held
	if mountain_house.part_kind(id)>=0:
		mountain_house.select_part(id)
		hotbar.stage = 0
		selection_changed()

func build_supplies():
	var options = {'住宅平面图 · 优先使用对应成品':open_floor_plan}
	var stock = mountain_house.available_stock()
	for id in ['原木']+mountain_house.RAW:
		options['%s ×%d · 自动供料 · 查看来源与用途'%[id,wild.count(id)]] = wild.forge.depot.material.bind(wild,id)
	for id in wild.items:
		if mountain_house.part_kind(id)>=0:
			options['%s ×%d · 选中构件'%[id,wild.count(id)]] = open_floor_plan.bind(id)
	for stack in bag.worn_tools():
		var slot = bag.carried.index_of(stack)
		options['修理%s · 第%d格 · 木1 石1'%[Bag.NAMES[stack.id],slot+1]] = _repair.bind(slot)
	menu('可用建材 · 木%d 石%d 玻璃%d'%[stock.x,stock.y,stock.z],options,build_supplies)

func _repair(slot: int) -> String:
	var stack = bag.carried.stacks[slot]
	if not stack or stack.id not in Bag.TOOLS or stack.durability >= Bag.USES: return '请选择需要修理的工具'
	var error = mountain_house.repair_cost()
	if error: return error
	autosave_due = true
	return bag.repair(stack.id,slot)

func build(code: int,pointer_cell = null) -> String:
	var confirmed = code == KEY_B and cabin.editing and not cabin.history.is_empty()
	var count = cabin.parts.size()
	var revision = cabin.revision
	var level = cabin.level
	var editing = cabin.editing
	var cursor = cabin.cursor
	var placing_house = cabin.tool == Cabin.HOUSE and code == KEY_F
	if not editing and cabin == mountain_house and code in [KEY_B,KEY_X]:
		cabin.cursor = cabin.cell_at(player+heading).clamp(Vector2i.ZERO,cabin.lot.size-Vector2i.ONE)
	var result = cabin.pointer_end(pointer_cell,player) if pointer_cell != null else cabin.key(code,player,quarter)
	if editing != cabin.editing:
		camera.reset_focus()
		if cabin.editing: camera.entry_level = cabin.level
		hotbar.stage = 0
		hotbar.choices = []
		hotbar.tool = 0
		if cabin.editing and not cabin.demolishing: _choose_tool()
		session.cancel()
		minimap.refresh()
		if confirmed and cabin.parts and not precinct.active: minimap.guide(minimap.home_label,minimap.points[minimap.home_label])
		else: sounds.play('cancel' if code == KEY_ESCAPE else 'select')
		if confirmed: autosave_due = true
	elif revision != cabin.revision:
		minimap.queue_redraw()
		var change = cabin.redo.back() if code == KEY_Z else cabin.history.back()
		var kind = change.piece.kind
		if count > cabin.parts.size(): sounds.play('break')
		elif kind == Cabin.WINDOW: sounds.play('glass')
		elif kind in Cabin.FURNITURE_HEIGHT: sounds.play('place')
		else: sounds.play('hammer')
		if code in [KEY_Z,KEY_Y]: session.cancel()
		else: begin(TOOL_CLIPS[change.equipment],change.piece.bounds().get_center(),Callable(),.32)
	elif result and code != KEY_G: sounds.play('error')
	elif cursor != cabin.cursor or code in controls.titles: sounds.play('tick')
	if placing_house and revision != cabin.revision:
		hotbar.tool = Cabin.FURNISH
		hotbar.stage = 2
		hotbar.choices = COMPONENTS[Cabin.FURNISH]
	elif not hotbar.stage:
		if cabin.demolishing or cabin.tool or hotbar.tool != Cabin.FURNISH:
			hotbar.tool = KEY_DELETE if cabin.demolishing else cabin.tool
		hotbar.choices = COMPONENTS.get(hotbar.tool,[])
	if revision != cabin.revision or level != cabin.level or editing != cabin.editing or code == KEY_0:
		refresh_house()
	refresh_ghost()
	if cabin == mountain_house and not cabin.editing:
		cabin = precinct.building
		pack.cabin = cabin
		hotbar.sync_field(wild)
	else: hotbar.sync()
	update_controls()
	return result

func update_controls():
	controls_dirty = true
	hud.more.text = controls.label(&'notebook',pad.active)+('   手帐' if wild else '   更多操作')
	pack_button.text = '随身背包'+('   '+controls.label(&'inventory',true) if pad.active else '')

func perform(action: StringName):
	if action in Router.HELD and not Router.field_context(self): return
	if action in Router.FIELD and interaction_mode()==InteractionMode.MENU: return
	var code = Router.action_code(action)
	if code: key(code)

func pad_button(button: int):
	controls.resolve(self)
	if button in controls.buttons: key(controls.buttons[button],true)

func key(code: int,resolved := false):
	if entry_time >= 0 and not commands.visible: finish_entry()
	if wild and wild.naming: return
	if (code == KEY_F2 or (code == KEY_F4 and mystery)) and interaction_mode() == InteractionMode.EXPLORE and not session.pending.is_valid():
		var closeup = code == KEY_F4
		hud.visible = not hud.visible and street_closeup == closeup
		street_closeup = closeup
		return
	if code not in [KEY_Q,KEY_E]: hud.show()
	if code == KEY_F3:
		music.toggle()
		controls_dirty = true
		return
	if atlas.visible:
		atlas.key(code)
		return
	if commands.visible:
		commands.key(code)
		return
	controls_dirty = true
	if styling:
		if code == KEY_ESCAPE: dresser.hide()
		else: dresser.navigate(code)
		return
	if session.pending.is_valid() and code != KEY_TAB:
		if code == KEY_ESCAPE:
			sounds.play('cancel')
			session.cancel()
			farm.stop_work()
		return
	if not resolved: controls.resolve(self)
	dispatch(code)

func dispatch(code: int):
	if cabin.dragging:
		_cancel_drag()
		if code in [KEY_ESCAPE,Interaction.PICK_TOOL,KEY_V]: return
	if code not in [KEY_Q,KEY_E]: hud.show()
	controls_dirty = true
	if mystery and wild:
		if story.calendar and code != KEY_J: return
		if story.text and code not in [KEY_J,KEY_F,KEY_SPACE,KEY_1,KEY_2]: return
	if code == KEY_F12:
		if development and interaction_mode() == InteractionMode.EXPLORE and not session.preparing and not session.pending.is_valid(): development.menu(self)
		return
	if code == KEY_TAB and wild:
		if not cabin.editing and not pack.visible and not story.calendar: travel.open()
		return
	if wild and not session.preparing and interaction_mode() == InteractionMode.EXPLORE:
		if code == KEY_V:
			notebook.open()
			return
		if code == KEY_M:
			atlas.open()
			return
	if wild and not mystery and not cabin.editing and not pack.visible and code not in [KEY_Q,KEY_E]:
		wild.ui.dispatch(wild,code)
		return
	if session.preparing and code not in [KEY_TAB,KEY_ESCAPE,KEY_Q,KEY_E]: return
	if wild and mystery and not story.text and not story.choice:
		if code == KEY_R:
			toggle_night_rain()
			return
		if code == KEY_B:
			notebook.housing()
			return
		if code in [KEY_I,KEY_LEFT,KEY_RIGHT,KEY_UP,KEY_DOWN] or KEY_1 <= code and code <= KEY_8:
			wild.ui.dispatch(wild,code)
			return
	if code == KEY_V:
		commands.open(controls,key)
		return
	if pack.visible:
		if pack.moving >= 0 and code not in controls.titles and code not in [KEY_UP,KEY_DOWN,KEY_LEFT,KEY_RIGHT,KEY_I] and not (code >= KEY_1 and code <= KEY_8): return
		match code:
			Interaction.SORT: pack.sort_slots()
			Interaction.SALE: pack.confirm_sale()
			Interaction.TRANSFER: pack.move_amount()
			_: pack.key(code)
		return
	if precinct.active and not cabin.editing and code not in [KEY_Q,KEY_E,KEY_I,KEY_F5,KEY_B,KEY_X,Cabin.HOUSE,Cabin.FURNISH,Cabin.WALL_VIEW]:
		match code:
			KEY_F,KEY_SPACE:
				minimap.stop()
				if controls.job == 'house': tell(interaction())
				else: precinct.interact(self)
			KEY_M: atlas.open()
			Interaction.CRAFT: life.crafting.menu(self)
		return
	if not cabin.editing:
		if code in controls.titles:
			match code:
				KEY_F5: save_menu(); return
				KEY_N: life.menu(self); return
				Interaction.TODAY: life.planner.menu(self); return
				Interaction.CRAFT: life.crafting.menu(self); return
				Interaction.NOTEBOOK: story.notebook(self); return
				KEY_J when not mystery: calendar_menu(); return
				KEY_U: farm.menu(self); return
	if code == KEY_TAB:
		if cabin.editing: build(KEY_ESCAPE)
		if precinct.active: return
		load_area(not mystery)
		sounds.play('page')
		return
	if code in [KEY_Q,KEY_E]:
		quarter = posmod(quarter + (1 if code == KEY_E else -1),4)
		sounds.play('tick')
		return
	if code == KEY_M and not cabin.editing and code in controls.titles:
		atlas.open()
		return
	if code in [KEY_F,KEY_SPACE,KEY_ESCAPE]: minimap.stop()
	if mystery:
		if code not in controls.titles: return
		if session.preparing:
			session.release()
			minimap.stop()
			return
		if code == KEY_F and not story.text:
			if controls.job == 'stall':
				wild.market.visit_stall(wild)
				return
			if controls.job == 'shop':
				wild.market.shop(wild)
				return
			session.start(controls.subject,story.point(controls.subject)-player,heading,gait != '',movement())
			remaining = 0
			if session.tick(0,session.held_input): commit_session()
			return
		elif code in [KEY_J,KEY_T]: sounds.play('page')
		elif code == KEY_F: sounds.play('tick')
		else: sounds.play('select')
		remaining = 0
		if wild and code == KEY_T:
			minimap.stop()
			advance(story.next_stop(minutes)-minutes)
		else:
			story.key(code,player)
			if code == KEY_J and not story.calendar: commands.resume()
		if wild: save_in = minf(save_in,5)
		if session.target and not story.text: session.release()
		if code != KEY_J: minimap.refresh()
		return
	if code in [KEY_W,KEY_A,KEY_S,KEY_D]: return
	if code in [Cabin.HOUSE,Cabin.FURNISH,Cabin.WALL_VIEW]:
		if code not in controls.titles: return
		if code == Cabin.WALL_VIEW:
			cabin.wall_view = (cabin.wall_view+1)%Cabin.WALL_VIEWS.size()
			if cabin.editing:
				cabin.refresh(player)
				refresh_ghost()
			refresh_house()
			tell('住宅视角 · '+Cabin.WALL_VIEWS[cabin.wall_view])
			sounds.play('tick')
		else:
			if not cabin.editing: build(KEY_B)
			_pick_slot(1,code)
		return
	if code in Router.ARROWS and (not cabin.editing or hotbar.stage):
		hotbar.navigate(code)
		selection_changed()
		return
	if cabin.editing:
		if code in [KEY_L,KEY_U,KEY_O,KEY_K,KEY_DELETE]:
			_pick_slot(1,code)
			return
		if code == Interaction.PICK_TOOL:
			_choose_tool()
			return
		if hotbar.stage and code in [KEY_F,KEY_SPACE]:
			_accept_slot()
			return
		if hotbar.stage and code not in controls.titles: return
	remaining = 2.2
	if cabin.demolishing and (code == KEY_I or (code >= KEY_1 and code <= KEY_8)): return
	if code == KEY_I or (code == KEY_F and controls.reason and controls.resource >= 0):
		pack.show_pack(bag,cabin.editing)
		sounds.play('cloth')
		if controls.reason and (controls.resource >= 0 or not bag.items[controls.tool]):
			var slot = bag.find_slot(controls.tool)
			if slot >= 0: pack.focus_slot(slot)
	elif code >= KEY_1 and code <= KEY_8:
		notice = bag.equip(code-KEY_1)
		if bag.slots[code-KEY_1] < 0: sounds.play('error')
		else: selection_changed()
	elif code in [KEY_F,KEY_SPACE]: notice = interaction()
	elif cabin.editing or (code == KEY_B and cabin.lot_bounds.has_point(player)) or (code == KEY_X and code in controls.titles): notice = build(code)
	else: remaining = 0

const STREET_BOUNDS = Street.DISTRICT
const PIANO_BOUNDS = Rect2(1.94,-2.75,2.12,1.25)

func passable(p: Vector2,from: Vector2,walker: Cabin) -> bool:
	if wild and precinct.active: return not wild.blocked(p)
	if precinct.active:
		return precinct.bounds().has_point(p) and (precinct.inside or Mountain.walkable(p)) and not walker.blocked(p) and not sacred_art.blocked(p)
	if not Street.region_bounds(from).has_point(p): return false
	if world.shops.blocked(p,null if walker == cabin else walker): return false
	if not Street.WEST.has_point(p): return not Street.blocked(p,from)
	if p.y < -3.5: return true
	if PIANO_BOUNDS.has_point(p) or Street.blocked(p,from): return false
	for who in Street.NAMES:
		var npc = story.point(who)
		if p.distance_to(npc)<.47 and p.distance_to(npc)<=from.distance_to(npc): return false
	return true

func move_speed(running = false) -> float:
	var speed = RUN_SPEED if running else WALK_SPEED
	if wild:
		if precinct.active and wild.beasts.riding(wild): return speed*1.7
		if precinct.active and wild.active('登山'): speed *= 1.2
		if wild.energy < 5 and not wild.active('耐力'): return speed*.72
	return speed

func _step_to(next: Vector2):
	player = next
	if mystery:
		world.shops.step_to(player)
	else:
		cabin.step_to(player)
		if mountain_house: mountain_house.step_to(player)
		if precinct.active: sacred_art.step_to(player)

func walk(input: Vector2, delta: float, running = false):
	var start = player
	var motion = input.normalized().rotated(-quarter*PI/2)*delta*move_speed(running)
	var parts = maxi(1,ceili(motion.length()/.08))
	# Count accepted steps per axis so rounding cannot push a waypoint across a cliff edge.
	var progress = Vector2i.ZERO
	for i in parts:
		var next = Vector2(start.x+motion.x*((progress.x+1.0)/parts),player.y)
		if next != player and passable(next,player,cabin):
			progress.x += 1
			_step_to(next)
		next = Vector2(player.x,start.y+motion.y*((progress.y+1.0)/parts))
		if next != player and passable(next,player,cabin):
			progress.y += 1
			_step_to(next)
	face(input)
	var distance = player.distance_to(start)
	if distance > 0:
		if wild and (mystery or not wild.beasts.riding(wild)):
			var climb = maxf(0,wild.ground(player)-wild.ground(start)) if precinct.active else 0.0
			var effort = climb*(.025 if wild.active('登山') else .1)
			if running and not wild.active('耐力'): effort += distance*.035
			wild.energy = maxf(0,wild.energy-effort)
		if precinct.active: precinct.pos = player
		elif not mystery:
			farm.clear_selection()
			if not minimap.route and pad.is_working():
				var job = farm.next_work(player)
				if job: begin_field(job)
		gait = 'run' if running else 'walk'
		var next_stride = stride+distance/(2.35 if running else 1.85)
		# The planted leg takes weight one frame after each half-stride starts.
		if floori(next_stride*2-.25) != floori(stride*2-.25):
			sounds.play(footing(),-2.0 if running else -5.0,1.07 if running else 1.0)
		stride = fposmod(next_stride,1.0)

var ground := .07
var _previous_feet: Vector3

func interaction_mode() -> InteractionMode:
	if atlas.visible or commands.visible or styling or (wild and wild.naming): return InteractionMode.MENU
	if pack.visible: return InteractionMode.INVENTORY
	if mystery and story.calendar: return InteractionMode.MENU
	if mystery and story.text != '': return InteractionMode.DIALOGUE
	if not mystery and cabin.editing: return InteractionMode.BUILD
	return InteractionMode.EXPLORE

func _physics_process(delta: float):
	_previous_feet = Vector3(player.x,ground,player.y)
	simulate(delta)

func _process(delta: float):
	present(delta,Engine.get_physics_interpolation_fraction())

func step(delta: float):
	simulate(delta)
	present(delta)

func simulate(delta: float):
	if entry_time >= 0 and not commands.visible and movement(): finish_entry()
	remaining -= delta
	if not hud.visible and (commands.visible or pack.visible or (mystery and story.text != '') or (wild and wild.naming)): hud.show()
	gait = ''
	if session.motion and not session.mobile and not session.pending.is_valid() and not cabin.editing and movement(): session.cancel()
	if mystery and (session.preparing or session.remaining):
		var preparing = session.preparing
		if session.tick(delta,movement() if preparing else Vector2.ZERO): commit_session()
		if preparing and not session.preparing: controls_dirty = true
	if session.motion and session.mobile: session.advance(delta)
	if session.preparing:
		heading = session.toward
	elif session.motion and not session.mobile:
		var effect = session.advance(delta)
		if effect.is_valid():
			notice = effect.call()
			controls_dirty = true
			remaining = 2.2
	elif interaction_mode() == InteractionMode.EXPLORE:
		var input = movement()
		if input:
			if minimap.route or minimap.status: minimap.stop()
			walk(input,delta,pad.is_running())
		elif minimap.route: minimap.advance(delta)
	if not gait: stride = 0.0
	ground = .07
	if mystery:
		var shops = world.shops
		if shops.update(player):
			climate.invalidate()
			controls_dirty = true
			minimap.refresh(false)
		shops.animate_doors(player,delta,sounds)
		street_floor = shops.active.storey if shops.active else 0
		ground = Cabin.DECK if Scenery.BOARDWALK.has_point(player) else shops.ground
	if precinct.active:
		mountain.update(world,precinct)
		sacred_art.update(world,precinct)
		if sacred_art.update_view(player): climate.invalidate()
		var deck = sacred_art.deck
		precinct.lodging_floor = deck.plan.storey if deck else 0
		var hall = precinct.building
		if hall.update_view(player):
			precinct.inside = hall.inside
			climate.invalidate()
			minimap.refresh(false)
			refresh_house()
			controls_dirty = true
		if wild:
			if mountain_house.update_view(player):
				mountain_house_layer = redraw(mountain_house,mountain_house_layer)
				controls_dirty = true
			wild.tick(delta)
			ground = wild.ground(player)+(.72 if wild.beasts.riding(wild) else 0.0)
			if not mountain_house.inside: ground += hall.ground
		else: ground = cabin.ground+Mountain.footing(player)
		if deck: ground = deck.frame.origin.y+deck.plan.ground+(.72 if wild and wild.beasts.riding(wild) else 0.0)
	else:
		if wild and not session.preparing and not story.calendar and interaction_mode() == InteractionMode.EXPLORE:
			advance(delta*1.2*speed)
		troupe.tick(delta,quarter,player,street_time(),climate.rain and not static_street())
	if not mystery and not precinct.active:
		if not pad.is_working(): farm.stop_work()
		if not pad.navigating(): advance(delta*1.2*speed)
		if farm.tick(delta,player):
			controls_dirty = true
			farm.redraw(field_layer)
		if cabin.update_view(player): house_layer = redraw(cabin,house_layer)
		ground = cabin.ground
	saves.tick(delta)

func static_street() -> bool:
	return mystery and not wild

func street_time() -> int:
	return Street.STOPS[story.slot] if static_street() else int(minutes)%1440

# Start after the destination has resolved its terrain, cutaway and floor.
func start_entry():
	entry_time = 0.0
	camera.reset_focus()
	world.sight.set_shader_parameter('entry_origin',player)
	world.sight.set_shader_parameter('entry_floor',ground)
	if mystery:
		world.shops.glazing.set_shader_parameter('entry_origin',player)
		world.shops.glazing.set_shader_parameter('entry_floor',ground)
	present(0)

func finish_entry():
	if entry_time < 0: return
	_end_entry()
	camera.update_camera(self,0)

func _end_entry():
	entry_time = -1.0
	_apply_entry(true)
	hud.modulate.a = 1.0
	camera.reset_focus()

func _apply_entry(update_halos: bool):
	world.sight.set_shader_parameter('entry_time',entry_time)
	if mystery: world.shops.glazing.set_shader_parameter('entry_time',entry_time)
	if not update_halos: return
	var size := Vector3.ONE if entry_time < 0 else Vector3.ONE*maxf(.001,smoothstep(4.8,5.6,entry_time))
	for halo in world.halos: halo.scale = size
	if not mystery:
		for halo in house_layer.halos: halo.scale = size
		if mountain_house_layer:
			for halo in mountain_house_layer.halos: halo.scale = size
func _advance_entry(delta: float):
	var previous := entry_time
	entry_time += delta
	if entry_time >= ENTRY_DURATION:
		_end_entry()
		return
	_apply_entry(previous == 0 or (previous < 5.6 and entry_time > 4.8))
	hud.modulate.a = smoothstep(6.7,ENTRY_DURATION,entry_time)

func present(delta: float, fraction := 1.0):
	var foot := Vector3(player.x,ground,player.y)
	if gait and fraction < 1.0:
		foot = _previous_feet.lerp(foot,fraction)
	actors[0].position = foot
	feet[0] = foot
	if entry_time >= 0 and not commands.visible: _advance_entry(delta)
	camera.update_camera(self,delta)
	if mystery: story.neighbors.tick(self,delta)
	for i in actors.size():
		if i > 0: feet[i] = actors[i].position
		shadows[i].position = feet[i]-Vector3.UP*.035
	world.sight.set_shader_parameter('feet',feet)
	climate.refresh(self)
	hud.presenter.sync(self)
	if mystery:
		world.shops.road.set_shader_parameter('feet',feet)
		world.shops.reflect_street(camera,climate.rain and shower.visible)
	climate.present(delta,camera.focus,ground)
