extends Node

const Art = preload('res://art.gd')
const Pixels = preload('res://pixels.gd')
const Street = preload('res://street.gd')
const Fields = preload('res://fields.gd')
const Cabin = preload('res://cabin.gd')
const Scenery = preload('res://scenery.gd')
const Hud = preload('res://hud.gd')
const VIEW = Vector2i(640,360)
const COMPASS = ['北','西','南','东']
const Session = preload('res://interaction_session.gd')
var session = Session.new()
var heading := Vector2.DOWN
var story = Street.new()
const Bag = preload('res://bag.gd')
const Supplies = preload('res://supplies.gd')
var cabin = Cabin.new()
var bag = cabin.bag
var farm = Fields.new(bag)
var pack = preload('res://pack_view.gd').new()
var supplies = Supplies.new()
var life = preload('res://life.gd').new()
var life_layer
var speed = 1.0
var persistence = true
var journal
var autosave_due = false
var save_in = 90.0
var retry_in = 0.0
var supply_layer
var mystery = false
var minutes = 15*60+36.0
var quarter = 0
var angle = 0.0
var targets = PackedVector4Array()
var positions = [Vector2(.55,1.5), Vector2(-3.1,-.65)]
var player: Vector2
var viewport = SubViewport.new()
var camera = Camera3D.new()
var sun = DirectionalLight3D.new()
var hud = Hud.new()
var minimap = preload('res://minimap.gd').new()
var atlas = preload('res://atlas.gd').new()
var grade = ShaderMaterial.new()
var light_minute := -1
const Daylight = preload('res://daylight.gd')
const Development = preload('res://development.gd')
var development: Development
var world
var house_layer
var ghost_layer
var pack_button = Button.new()
var field_layer
var actors: Array[Sprite3D] = []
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
var controls_position: Vector2
var controls_in_pack = false
var pad = preload('res://controller.gd').new()
var sounds = preload('res://sounds.gd').new()
var music = preload('res://music.gd').new()
var feet = PackedVector3Array()
var focus: Vector3
var focus_lag: Vector3
var turn_lag = 0.0
var camera_ready = false
const PITCH = 31.0
const SPAN = 10.4
const FOV = 23.0
const CAMERA_DISTANCE = SPAN / (2.0 * tan(deg_to_rad(FOV)*.5))
var petals: Array[Sprite3D] = []
var climate_day = -1
var rain = false
var fall_speed = .53
var facing = 0
var elapsed = 0.0
var gait = ''
var stride = 0.0
const WALK_SPEED = 3.7
const RUN_SPEED = 6.1
var notice = ''
var remaining = 0.0
var date_origin = Time.get_unix_time_from_datetime_string('1996-04-06T00:00:00')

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
	targets.resize(5)
	feet.resize(4)
	for recipe in recipes: artists.append(Pixels.new(recipe))
	viewport.size = VIEW
	viewport.msaa_3d = Viewport.MSAA_4X
	viewport.own_world_3d = true
	viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	add_child(viewport)
	var display = TextureRect.new()
	display.size = Vector2(VIEW)*2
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
	if development: development.install(self)
	update_controls()
	hotbar.bag = bag
	hotbar.picked.connect(_pick_slot)
	hotbar.tools = {0:'单件放置',KEY_DELETE:'单件拆除',KEY_L:'直线',KEY_U:'矩形',KEY_O:'绘制房间',KEY_J:'自动铺顶',KEY_M:'移动',KEY_9:'复制',
		KEY_K:'区域拆除',KEY_P:'区域涂装',KEY_EQUAL:'替换材质',KEY_C:'吸管取样',KEY_HOME:'框选移动',KEY_INSERT:'框选复制',KEY_T:'房间模板'}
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
	camera.set_perspective(FOV, 3.0, 65.0)
	camera.environment = Environment.new()
	camera.environment.background_mode = Environment.BG_COLOR
	camera.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	camera.environment.fog_enabled = true
	camera.environment.fog_mode = Environment.FOG_MODE_DEPTH
	viewport.add_child(camera)
	sun.shadow_blur = 1.25
	sun.shadow_bias = .035
	sun.shadow_normal_bias = .55
	sun.directional_shadow_blend_splits = true
	sun.shadow_enabled = true
	sun.directional_shadow_max_distance = 48
	viewport.add_child(sun)
	journal = preload('res://journal.gd').new('user://sandbox-' if development else 'user://town-')
	var saved = journal.load_slot('auto') if persistence else {}
	if saved: journal.restore(self,saved)
	else: load_area(false)
	if journal.warning: tell(journal.warning)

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
	hotbar.sync()
	return message

func today() -> int:
	return floori(minutes/1440)

func season(day: int) -> String:
	var month = Time.get_date_dict_from_unix_time(date_origin+day*86400).month
	return '冬春夏秋'[month/3%4]

func weather(day: int) -> String:
	var roll = posmod(hash(day+19960406),100) if day else 99
	if roll < 28: return '雪' if season(day) == '冬' else '雨'
	return '阴' if roll < 50 else '晴'

func advance(amount: float):
	var target = minutes+amount
	var day = today()
	if target >= (day+1)*1440:
		var regrown = false
		while target >= (day+1)*1440:
			life.planner.close_day(self)
			day += 1
			minutes = day*1440.0
			farm.new_day(day,weather(day),season(day))
			if supplies.new_day(day): regrown = true
			life.new_day(self)
		refresh_farm()
		refresh_life()
		if regrown and not mystery: supply_layer = redraw(supplies,supply_layer)
		controls_dirty = true
		light_minute = -1
		autosave_due = true
	minutes = target

func sleep_night() -> String:
	advance((today()+1)*1440+360-minutes)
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
	menu('保存与读取  ·  读档将替换当前进度',{'保存到手动栏':save_manual,'读取手动存档':load_progress.bind('manual'),'读取自动存档':load_progress.bind('auto')})

func save_manual() -> String:
	return '已手动保存' if persistence and journal.save(self,'manual') else '未能保存进度'

func load_progress(slot: String) -> String:
	if not persistence: return '存档已关闭'
	var data = journal.load_slot(slot)
	if data: journal.restore(self,data)
	if journal.warning: return journal.warning
	return '已读取存档' if data else '还没有此存档'

func autosave():
	if not persistence or cabin.editing or session.pending.is_valid(): return
	if not journal.save(self,'auto'):
		autosave_due = true
		retry_in = 5.0
		tell('自动保存失败，5 秒后重试，请检查磁盘空间')
		return
	retry_in = 0.0
	save_in = 90.0
	autosave_due = false

func _notification(what):
	if what == NOTIFICATION_WM_CLOSE_REQUEST and journal:
		if cabin.editing: build(KEY_ESCAPE)
		session.cancel()
		autosave()

func set_outfit(id: int):
	if recipes[0].outfit == id: return
	recipes[0].outfit = id
	artists[0] = Pixels.new(recipes[0])
	if actors: pose(0,artists[0].frame(0,0,''))

func change_looks(next: Array):
	recipes = next
	for i in recipes.size():
		artists[i] = Pixels.new(recipes[i])
		if i < actors.size(): pose(i,artists[i].frame(0,0,''))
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
	troupe.setup(world,animals,mystery)
	troupe.tick(time,quarter)
	troupe.footfall.connect(animal_step)

func animal_step(pos: Vector2, species: int, running: bool):
	var distance = player.distance_to(pos)
	if distance >= 4.5: return
	var pitch = 1.75 - Animals.HEIGHT_RATIOS[species]
	var db = (-10.0 if running else -14.0) + linear_to_db(1.0-distance/4.5)
	sounds.play(world.surface(pos,mystery),db,pitch)

func footing() -> String:
	if not mystery:
		if cabin.ground >= Cabin.DECK: return 'wood'
		if Fields.BEDS.has_point(player) or (farm.expanded and Fields.EXTENSION.has_point(player)): return 'soil'
	return world.surface(player,mystery)

func save_style(path: String, styles: Array):
	if not Looks.save_recipes(path,styles):
		notice = '造型已应用，但未能写入本地'
		remaining = 3

func pose(i: int, texture: Texture2D):
	var actor = actors[i]
	if actor.texture == texture: return
	actor.texture = texture
	actor.material_override.set_shader_parameter('pigment',texture)
	shadows[i].mesh.material.set_shader_parameter('mask',texture)

func load_area(to_street: bool):
	controls_dirty = true
	if world:
		positions[int(mystery)] = player
		autosave_due = true
		farm.clear_selection()
		farm.stop_work()
		world.free()
	mystery = to_street
	ghost_layer = null
	pack_button.visible = not mystery
	facing = 0
	heading = Vector2.DOWN.rotated(-quarter*PI/2)
	session = Session.new()
	pack.hide()
	player = positions[int(mystery)]
	if mystery and story.text:
		var who = story.target(player)
		if who:
			session.start(who,story.point(who)-player,heading,false,Vector2.ZERO)
			session.preparing = false
			heading = session.toward
	stride = 0.0
	remaining = 0
	world = Scenery.new()
	viewport.add_child(world)
	world.sun_yaw = sun.rotation.y
	world.setup(mystery)
	light_minute = -1
	actors.clear()
	shadows.clear()
	for i in (4 if mystery else 1):
		var actor = world.portrait(artists[i].frame(0,0,''),Pixels.PIXEL_SIZE)
		actors.append(actor)
		shadows.append(world.caster(actor,sun.rotation.y))
	petals.clear()
	climate_day = -1
	var img = Image.create(3,2,false,Image.FORMAT_RGBA8)
	img.fill(Color('ffcfce'))
	img.set_pixel(0,0,Color.TRANSPARENT)
	var texture = ImageTexture.create_from_image(img)
	for i in 76:
		petals.append(world.sprite(texture,Vector3.ZERO,.028))
	if not mystery:
		farm.tick(0,player)
		cabin.update_view(player)
		house_layer = redraw(cabin,null)
		field_layer = redraw(farm,null)
		supply_layer = redraw(supplies,null)
		life_layer = redraw(life,null)
		if development: redraw(development,null)
	place_animals(0)
	for i in 3:
		hud.names[i].visible = mystery
		hud.names[i].text = Street.NAMES[i]
	hud.title.text = '鸣坂异闻   /   失约' if mystery else '鸣坂北山   /   田园'
	minimap.refresh()
	_process(0)

func update_climate():
	var day = -2 if mystery else today()
	if climate_day == day: return
	climate_day = day
	var sky = '晴' if mystery else weather(day)
	var time = '春' if mystery else season(day)
	rain = sky == '雨'
	fall_speed = 6.4 if rain else (.86 if sky == '雪' else .53)
	var tint = Color('a6d1ffad') if rain else Color.WHITE
	if not rain and time == '秋': tint = Color('ff8740')
	if sky == '雪': tint = Color(1.0,1.5,1.4)
	for flake in petals:
		flake.visible = rain or sky == '雪' or time in ['春','秋']
		flake.modulate = tint
		flake.scale = Vector3(.38,4,1) if rain else Vector3.ONE

func refresh_life():
	if not mystery: life_layer = redraw(life,life_layer)

func refresh_house():
	if not mystery: house_layer = redraw(cabin,house_layer)
	minimap.queue_redraw()

func refresh_farm():
	if mystery: return
	farm.tick(0,player)
	farm.redraw(field_layer)
	controls_dirty = true
	minimap.queue_redraw()

func redraw(model, old):
	if model == cabin:
		light_minute = -1
		return cabin.redraw(world,old)
	if old: old.free()
	var layer = Art.new()
	layer.cube = world.cube
	layer.sight = world.sight
	world.add_child(layer)
	model.draw(layer)
	layer.finish()
	return layer

func refresh_ghost():
	ghost_layer = cabin.redraw_ghost(world,ghost_layer,player)
	if ghost_layer: ghost_layer.visible = not hotbar.stage

func _unhandled_input(event: InputEvent):
	if mystery or atlas.visible or pack.visible or styling or commands.visible or session.pending.is_valid() or not event is InputEventMouse: return
	if event is InputEventMouseButton and event.pressed and event.button_index in [MOUSE_BUTTON_WHEEL_UP,MOUSE_BUTTON_WHEEL_DOWN]:
		if hotbar.stage: key(KEY_UP if event.button_index == MOUSE_BUTTON_WHEEL_UP else KEY_DOWN)
		elif not cabin.demolishing: pad.cycle(-1 if event.button_index == MOUSE_BUTTON_WHEEL_UP else 1)
		return
	if hotbar.stage: return
	if not cabin.editing and not (event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT): return
	var pixel = event.position*.5
	var plane = Plane(Vector3.UP,cabin.level*Cabin.RISE+Cabin.DECK if cabin.editing else 0.0)
	var origin = camera.project_ray_origin(pixel)
	var ray = camera.project_ray_normal(pixel)
	if not cabin.editing and development and development.hit(origin,ray):
		farm.clear_selection()
		controls_dirty = true
		if development.near(player): key(KEY_F)
		else: tell('请靠近调试台')
		return
	var hit = plane.intersects_ray(origin,ray)
	if hit == null: return
	if not cabin.editing:
		var result = farm.select_at(player,Vector2(hit.x,hit.z))
		controls_dirty = true
		if result == 'ok': key(KEY_F)
		elif result: tell(result)
		return
	var cell = Vector2i(((Vector2(hit.x,hit.z)-Cabin.ORIGIN)*4).floor())
	if not Cabin.SITE.has_point(cell): return
	if cell != cabin.cursor:
		cabin.point(cell)
		controls_dirty = true
		cabin.refresh(player)
		refresh_ghost()
		remaining = 0
	if event is InputEventMouseButton and event.pressed:
		if event.button_index == MOUSE_BUTTON_LEFT: key(KEY_F)
		elif event.button_index == MOUSE_BUTTON_RIGHT: key(Interaction.PICK_TOOL if cabin.demolishing else KEY_R)

const COMPONENTS = {KEY_L:[Bag.WALL,Bag.FENCE],KEY_U:[Bag.BOARD,Bag.ROOF],
	KEY_P:[Bag.BOARD,Bag.WALL,Bag.WINDOW,Bag.DOOR,Bag.ROOF,Bag.LANTERN]}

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
			selection_changed()
			return
	hotbar.stage = 0
	if tool:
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
	sounds.play('select')
	controls_dirty = true
	if cabin.editing and not hotbar.stage:
		cabin.refresh(player)
		refresh_ghost()
	elif hotbar.stage and ghost_layer: ghost_layer.hide()
	hotbar.sync()

func _unhandled_key_input(event: InputEvent):
	var command = preload('res://input_router.gd').command(self,event)
	if command:
		if event.shift_pressed and command in preload('res://input_router.gd').ARROWS and not mystery and not pad.navigating() and not session.pending.is_valid():
			select_plot(command)
		else: key(command)
		get_viewport().set_input_as_handled()

func face(input: Vector2):
	if input.is_zero_approx(): return
	heading = input.normalized().rotated(-quarter*PI/2)

func orient(i: int, direction: Vector2) -> int:
	var side = absf(direction.x) > absf(direction.y)
	var mirror = side and direction.x < 0
	if mirror != actors[i].flip_h:
		actors[i].flip_h = mirror
		shadows[i].mesh.material.set_shader_parameter('mirror',mirror)
	return 2 if side else int(direction.y < 0)

func movement() -> Vector2:
	var input = Vector2(int(Input.is_key_pressed(KEY_D))-int(Input.is_key_pressed(KEY_A)),int(Input.is_key_pressed(KEY_S))-int(Input.is_key_pressed(KEY_W)))
	return input if input else pad.stick

func commit_session():
	remaining = 0
	heading = session.toward
	story.open(session.target)
	sounds.play('talk' if session.partner else 'piano')
	minimap.refresh()
	controls_dirty = true

func begin(clip: String, target: Vector2, effect: Callable, duration := .58, impact := .62):
	session.perform(clip,target-player,effect,duration,impact)
	if target != player: heading = session.toward
	remaining = 0
	controls_dirty = true

func collect(i: int) -> String:
	if supplies.nearby(player) != i: return '采集目标已变化'
	var result = supplies.collect(bag,i)
	if supplies.last_success:
		sounds.play(['chop','mine','glass','gather'][supplies.type_at(i)])
		supply_layer = redraw(supplies,supply_layer)
	else: sounds.play('error')
	return result

func use_house(item) -> String:
	if cabin.nearby(player) != item: return '已离开交互范围'
	var was_open = item.opened
	var result = cabin.key(KEY_F,player,quarter) if item.kind in [Cabin.DOOR,Cabin.LAMP,Cabin.LANTERN] else life.interact(self,item)
	match item.kind:
		Cabin.DOOR:
			if was_open == item.opened: sounds.play('error')
			else: sounds.play('open' if item.opened else 'close')
		Cabin.CABINET,Cabin.FRIDGE: sounds.play('drawer')
		Cabin.TABLE,Cabin.BOOKCASE,Cabin.DESK: sounds.play('page')
		Cabin.BED,Cabin.SOFA,Cabin.SCREEN: sounds.play('cloth')
		Cabin.TV,Cabin.LAMP,Cabin.LANTERN: sounds.play('glass')
		_: sounds.play('knock')
	if was_open != item.opened: refresh_house()
	return result

func interaction() -> String:
	if cabin.editing: return build(KEY_F)
	var job = controls.job
	if job == 'debug':
		development.menu(self)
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
	if resource >= 0: begin(job,Supplies.POINTS[resource],collect.bind(resource))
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

func build(code: int) -> String:
	var confirmed = code == KEY_B and cabin.editing and not cabin.history.is_empty()
	var count = cabin.parts.size()
	var revision = cabin.revision
	var level = cabin.level
	var editing = cabin.editing
	var cursor = cabin.cursor
	var result = cabin.key(code,player,quarter)
	if editing != cabin.editing:
		hotbar.stage = 0
		hotbar.choices = []
		hotbar.tool = 0
		if cabin.editing and not cabin.demolishing: _choose_tool()
		session.cancel()
		minimap.refresh()
		if confirmed and cabin.parts: minimap.guide(minimap.home_label,minimap.points[minimap.home_label])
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
		else: begin('hammer',change.piece.bounds().get_center(),Callable(),.32)
	elif result and code != KEY_G: sounds.play('error')
	elif cursor != cabin.cursor or code in controls.titles: sounds.play('tick')
	if not hotbar.stage:
		hotbar.tool = KEY_DELETE if cabin.demolishing else cabin.tool
		hotbar.choices = COMPONENTS.get(cabin.tool,[])
	if revision != cabin.revision or level != cabin.level or editing != cabin.editing or code == KEY_0:
		house_layer = redraw(cabin,house_layer)
	refresh_ghost()
	hotbar.sync()
	update_controls()
	return result

func update_controls():
	controls_dirty = true
	hud.more.text = 'Start   更多操作' if pad.active else 'Tab   更多操作'
	pack_button.visible = not mystery and not cabin.editing
	pack_button.text = '随身背包'+('   Y' if pad.active else '')
	if development:
		for button in development.buttons.values(): button.visible = not cabin.editing

func pad_button(button: int):
	controls.resolve(self)
	if button in controls.buttons: dispatch(controls.buttons[button])

func key(code: int):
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
	controls.resolve(self)
	dispatch(code)

func dispatch(code: int):
	controls_dirty = true
	if session.preparing and code not in [KEY_TAB,KEY_ESCAPE,KEY_Q,KEY_E]: return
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
	if not cabin.editing:
		if development and development.dispatch(self,code): return
		if code in controls.titles:
			match code:
				KEY_F5: save_menu(); return
				KEY_N: life.menu(self); return
				Interaction.TODAY: life.planner.menu(self); return
				Interaction.NOTEBOOK: story.notebook(self); return
				KEY_J when not mystery: calendar_menu(); return
				KEY_U: farm.menu(self); return
	if code == KEY_TAB:
		if cabin.editing: build(KEY_ESCAPE)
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
			session.start(controls.subject,story.point(controls.subject)-player,heading,gait != '',movement())
			remaining = 0
			if session.tick(0,session.held_input): commit_session()
			return
		elif code in [KEY_J,KEY_T]: sounds.play('page')
		elif code == KEY_F: sounds.play('tick')
		else: sounds.play('select')
		remaining = 0
		story.key(code,player)
		if session.target and not story.text: session.release()
		if code != KEY_J: minimap.refresh()
		return
	if code in [KEY_W,KEY_A,KEY_S,KEY_D]: return
	if code in preload('res://input_router.gd').ARROWS and (not cabin.editing or hotbar.stage):
		hotbar.navigate(code)
		selection_changed()
		return
	if cabin.editing:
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
	elif cabin.editing or (code == KEY_B and Cabin.SITE_BOUNDS.has_point(player)) or (code == KEY_X and code in controls.titles): notice = build(code)
	else: remaining = 0

const STREET_BOUNDS = Rect2(-7.6,-2.58,15.2,6.95)
const PIANO_BOUNDS = Rect2(1.94,-2.75,2.12,1.25)
const FARM_BOUNDS = Rect2(-7.55,-5.5,15.1,10.65)

func passable(p: Vector2,from: Vector2,walker: Cabin) -> bool:
	if mystery:
		if not STREET_BOUNDS.has_point(p) or PIANO_BOUNDS.has_point(p): return false
		for who in Street.NAMES:
			var npc = story.point(who)
			if p.distance_to(npc)<.47 and p.distance_to(npc)<=from.distance_to(npc): return false
		return true
	if not FARM_BOUNDS.has_point(p): return false
	if development and development.blocked(p,from): return false
	var mirrored = Vector2(absf(p.x),p.y)
	if mirrored.distance_to(Vector2(1.3,-5.75)) < .37: return false
	return not walker.blocked(p) and not farm.blocked(p)

func walk(input: Vector2, delta: float, running = false):
	var start = player
	var motion = input.normalized().rotated(-quarter*PI/2)*delta*(RUN_SPEED if running else WALK_SPEED)
	var parts = maxi(1,ceili(motion.length()/.08))
	for i in parts:
		var next = player + Vector2(motion.x/parts,0)
		if next != player and passable(next,player,cabin):
			player = next
			if not mystery: cabin.step_to(player)
		next = player + Vector2(0,motion.y/parts)
		if next != player and passable(next,player,cabin):
			player = next
			if not mystery: cabin.step_to(player)
	face(input)
	var distance = player.distance_to(start)
	if distance > 0:
		if not mystery:
			farm.clear_selection()
			if not minimap.route and (pad.working or Input.is_key_pressed(KEY_SPACE)):
				var job = farm.next_work(player)
				if job: begin_field(job)
		gait = 'run' if running else 'walk'
		var next_stride = stride+distance/(2.35 if running else 1.85)
		# The planted leg takes weight one frame after each half-stride starts.
		if floori(next_stride*2-.25) != floori(stride*2-.25):
			sounds.play(footing(),-2.0 if running else -5.0,1.07 if running else 1.0)
		stride = fposmod(next_stride,1.0)

func _process(delta: float):
	elapsed += delta
	remaining -= delta
	gait = ''
	if session.motion and not session.pending.is_valid() and not cabin.editing and movement(): session.cancel()
	if mystery and (session.preparing or session.remaining):
		var preparing = session.preparing
		if session.tick(delta,movement() if preparing else Vector2.ZERO): commit_session()
		if preparing and not session.preparing: controls_dirty = true
	if session.preparing:
		heading = session.toward
	elif session.motion:
		var effect = session.advance(delta)
		if effect.is_valid():
			notice = effect.call()
			controls_dirty = true
			remaining = 2.2
	elif not atlas.visible and not commands.visible and not styling and not pack.visible and not (story.text != '' if mystery else cabin.editing):
		var input = movement()
		if input:
			if minimap.route or minimap.status: minimap.stop()
			walk(input,delta,pad.running or Input.is_key_pressed(KEY_SHIFT))
		elif minimap.route: minimap.advance(delta)
	if not gait: stride = 0.0
	var ground = .07
	if mystery and Scenery.BOARDWALK.has_point(player): ground = Cabin.DECK
	troupe.tick(delta,quarter,player,Street.STOPS[story.slot] if mystery else int(minutes)%1440,rain and not mystery)
	if not mystery:
		if not pad.working and not Input.is_key_pressed(KEY_SPACE): farm.stop_work()
		if not pad.navigating(): advance(delta*1.2*speed)
		if farm.tick(delta,player):
			controls_dirty = true
			farm.redraw(field_layer)
		if cabin.update_view(player): house_layer = redraw(cabin,house_layer)
		ground = cabin.ground
	if persistence:
		save_in -= delta
		if retry_in > 0: retry_in -= delta
		if retry_in <= 0 and (autosave_due or save_in <= 0): autosave()
	actors[0].position = Vector3(player.x,ground,player.y)
	feet[0] = Vector3(player.x,ground,player.y)
	update_camera(delta)
	for i in actors.size():
		if i > 0: feet[i] = actors[i].position
		shadows[i].position = feet[i]-Vector3.UP*.035
	world.sight.set_shader_parameter('feet',feet)
	update_hud()
	update_climate()
	if petals[0].visible:
		for i in petals.size():
			var t = elapsed + 2.731*i
			petals[i].position = Vector3(fposmod(t*.86+i*31,20)-10,5-fposmod(t*fall_speed,5),sin(t*1.5)*.46+fposmod(i*3.782,16)-8)
			petals[i].rotation.z = .13 if rain else t*2

func update_camera(delta: float):
	var editing = not mystery and cabin.editing
	var target = Vector3(-4,Cabin.DECK+cabin.level*Cabin.RISE,0) if editing else feet[0]
	target.y += .76
	if not camera_ready:
		focus = target
		focus_lag = target
		camera_ready = true
	var follow = 1-exp(-minf(delta,.05)*12)
	focus_lag = focus_lag.lerp(target,follow)
	focus = focus.lerp(focus_lag,follow)
	turn_lag = lerp_angle(turn_lag,quarter*PI/2,follow)
	angle = lerp_angle(angle,turn_lag,follow)
	var distance = CAMERA_DISTANCE
	camera.rotation = Vector3(-deg_to_rad(PITCH),angle,0)
	camera.position = focus + camera.basis.z*distance
	# Compensate for foreshortening without tipping heads through nearby geometry.
	var upright = Basis(Vector3.UP,angle)
	upright.y /= camera.basis.y.y
	for actor in actors: actor.basis = upright
	for animal in troupe.sprites: animal.basis = upright
	grade.set_shader_parameter('editing',editing)
	facing = orient(0,heading.rotated(angle))
	if session.motion:
		pose(0,artists[0].frame(facing,session.frame(),session.motion))
	else:
		var inspect = session.inspection() if not gait else 0
		pose(0,artists[0].frame(facing,inspect if inspect else int(stride*8),'inspect' if inspect else gait))
	if mystery:
		for i in 3:
			var point = story.point(Street.NAMES[i])
			var pos = Vector3(point.x,.07,point.y)
			var gaze = -session.toward if session.partner == i+1 else Vector2.DOWN
			pose(i+1,artists[i+1].frame(orient(i+1,gaze.rotated(angle)),0,''))
			var npc = actors[i+1]
			npc.position = pos
			var head = pos + npc.basis.y * (npc.texture.get_height()*npc.pixel_size)
			hud.names[i].position = camera.unproject_position(head)*2 - Vector2(34,38)
	update_sightlines(delta,editing,distance/SPAN)

func update_sightlines(delta: float, editing: bool, lens: float):
	var count = actors.size()
	var focal_px = VIEW.y*lens
	for i in count:
		var actor = actors[i]
		var center = actor.position + actor.basis.y * actor.offset.y * actor.pixel_size
		targets[i] = sight_target(center,actor.offset.y*actor.pixel_size,focal_px)
	if editing:
		var bounds = cabin.focus_bounds()
		var c = bounds.get_center()
		targets[count] = sight_target(Vector3(c.x,Cabin.DECK+cabin.level*Cabin.RISE,c.y),bounds.size.length()*.64,focal_px)
		count += 1
	world.sight.set_shader_parameter('player_screen',targets[0])
	world.sight.set_shader_parameter('actor_count',0 if editing else actors.size())
	var blend = 1.0 if delta == 0 else minf(1.0,delta*6.0)
	# An NPC in front yields to the player, never the other way around.
	for i in range(1,actors.size()):
		var npc = actors[i]
		var gap = Vector2(targets[i].x-targets[0].x,targets[i].y-targets[0].y).abs()
		var overlap = gap.x < targets[0].w and gap.y < targets[0].w*1.9
		var opacity = .32 if overlap and targets[i].z < targets[0].z else 1.0
		npc.modulate.a = move_toward(npc.modulate.a,opacity,blend)
		npc.material_override.set_shader_parameter('opacity',npc.modulate.a)
		var label = hud.names[i-1]
		if overlap:
			label.position.y = minf(label.position.y,(targets[0].y-targets[0].w)*2-42)
	var distance_limit = targets[count-1].z + 10.0
	for tree in world.grove:
		var depth = camera.basis.z.dot(camera.position-tree.position)
		var opacity = 1.0
		if depth > camera.near and depth < distance_limit:
			var center = camera.unproject_position(tree.position)
			var radius = tree.pixel_size*tree.texture.get_width()*.5*focal_px/maxf(depth,.5)
			# Keep nearby foliage as a soft frame, not a solid screen across the path.
			var edge = absf(center.x - VIEW.x*.5) - radius
			opacity = 1.0 - .88*smoothstep(2.0,5.0,targets[0].z-depth)*(1.0-smoothstep(155.0,270.0,edge))
			for i in count:
				var t = targets[i]
				var gap = center.distance_to(Vector2(t.x,t.y))-radius
				var cover = smoothstep(0,1.6,t.z-depth)*(1.0-smoothstep(.45*t.w,2*t.w,gap))
				opacity = minf(opacity,1-.94*cover)
		if not is_equal_approx(tree.modulate.a,opacity):
			tree.modulate.a = lerpf(tree.modulate.a,opacity,blend)
	for halo in world.halos: fade_detail(halo,count,blend)
	if not mystery:
		for halo in house_layer.halos: fade_detail(halo,count,blend)

func fade_detail(detail, count: int, blend: float):
	var pos = camera.unproject_position(detail.position)
	var depth = camera.basis.z.dot(camera.position-detail.position)
	var opacity = 1.0
	for i in count:
		var t = targets[i]
		if depth < t.z and pos.distance_to(Vector2(t.x,t.y)) < t.w*2.0:
			opacity = 0.0
			break
	detail.modulate.a = move_toward(detail.modulate.a,opacity,blend)

func sight_target(center: Vector3, radius: float, focal_px: float) -> Vector4:
	var pos = camera.unproject_position(center)
	var depth = camera.basis.z.dot(camera.position-center)
	return Vector4(pos.x,pos.y,depth,radius*focal_px/maxf(camera.near,depth))

func _light_at(now: int):
	if light_minute == now: return
	light_minute = now
	music.select(mystery,now)
	Daylight.apply(self,now)
	if not mystery and weather(today()) != '晴':
		sun.light_energy *= .65 if weather(today()) == '阴' else .42
		camera.environment.fog_density += .12

func update_hud():
	var now = Street.STOPS[story.slot] if mystery else int(minutes)%1440
	var day = 7+story.day if mystery else floori(minutes/1440)
	var date = Time.get_date_dict_from_unix_time(date_origin + 86400*day)
	var preview = development.preview() if development else null
	_light_at(preview.minute if preview else now)
	hotbar.visible = not mystery and not pack.visible and not styling and not commands.visible and not atlas.visible
	if hotbar.visible: hotbar.sync()
	hud.message.position.y = 430 if cabin.editing else 534
	if preview:
		hud.clock.text = '预览 %02d:%02d %s  ·  更多操作可恢复' % [preview.minute/60,preview.minute%60,preview.name]
	else:
		hud.clock.text = '%d.%02d.%02d   %02d:%02d   /   %s   %s' % [date.year,date.month,date.day,now/60,now%60,'静时' if mystery else season(day)+weather(day),COMPASS[quarter]]
	hud.book.visible = mystery and story.calendar
	var modal = pack.visible or commands.visible or styling or atlas.visible
	minimap.sync(modal)
	if controls_dirty or controls_position != player or pack.visible != controls_in_pack:
		if controls_dirty: life.planner.summary = ''
		controls_position = player
		controls_in_pack = pack.visible
		controls.resolve(self)
		controls_dirty = false
		if pack.visible and pack.guide != controls.support:
			pack.guide = controls.support
			pack.queue_redraw()
		if commands.visible: commands.open(controls,key)
	var info = ''
	if mystery:
		hud.mission.text = story.objective()
		if story.calendar: hud.book.text = story.agenda()
		if not modal: info = notice if remaining > 0 and notice else story.text
	else:
		hud.mission.text = cabin.status if cabin.editing else farm.status()
		if hotbar.stage: hud.mission.text = '选择建筑工具' if hotbar.stage == 1 else hotbar.tools[hotbar.tool]+' · 选择构件'
		if not cabin.editing:
			hud.mission.text += '\n'+life.planner.tracker(self)
			var preview_text = farm.preview(player)
			if preview_text: hud.mission.text += '\n'+preview_text
		if not modal and remaining > 0: info = notice
	hud.prompt(controls,modal,session.pending.is_valid())
	hud.center_text(hud.message,info)
