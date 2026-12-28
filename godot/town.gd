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
const NPC_NAMES = ['奈绪','源叔','秋']
var story = Street.new()
const Bag = preload('res://bag.gd')
const Supplies = preload('res://supplies.gd')
var cabin = Cabin.new()
var bag = cabin.bag
var farm = Fields.new(bag)
var pack = preload('res://pack_view.gd').new()
var supplies = Supplies.new()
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
var grade = ShaderMaterial.new()
var light_minute := -1
var world
var house_layer
var ghost_layer
var pack_button = Button.new()
var style_buttons = {KEY_P:Button.new(),KEY_O:Button.new()}
var field_layer
var actors: Array[Sprite3D] = []
var shadows: Array[MeshInstance3D] = []
const Looks = preload('res://looks.gd')
const Animals = preload('res://animals.gd')
var recipes = Looks.load_recipes(Looks.PATH,Looks)
var animals = Looks.load_recipes(Animals.PATH,Animals)
var troupe
var artists = []
const Dresser = preload('res://dresser.gd')
var people_editor = Dresser.new()
var animal_editor = Dresser.new(true)
var dresser = people_editor
var hotbar = preload('res://hotbar.gd').new()
var commands = preload('res://actions.gd').new()
var pad = preload('res://controller.gd').new()
var feet = PackedVector3Array()
var focus: Vector3
var focus_lag: Vector3
var turn_lag = 0.0
var camera_ready = false
const PITCH = 31.0
const SPAN = 10.4
var petals: Array[Sprite3D] = []
var facing = 0
var action = ''
var progress = 0.0
var pending: Callable
var elapsed = 0.0
var gait = ''
var stride = 0.0
const WALK_SPEED = 3.7
const RUN_SPEED = 6.1
var notice = ''
var remaining = 0.0
var date_origin = Time.get_unix_time_from_datetime_string('1996-04-06T00:00:00')

func _ready():
	targets.resize(5)
	feet.resize(4)
	for recipe in recipes: artists.append(Pixels.new(recipe))
	viewport.size = VIEW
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
	pack_button.text = '随身背包   I'
	pack_button.position = Vector2(1088,83)
	pack_button.size = Vector2(164,46)
	pack_button.focus_mode = Control.FOCUS_NONE
	pack_button.add_theme_font_size_override('font_size',19)
	pack_button.pressed.connect(key.bind(KEY_I))
	hud.add_child(pack_button)
	update_controls()
	for code in style_buttons:
		var style_button = style_buttons[code]
		style_button.position = Vector2(731 if code == KEY_P else 550,24)
		style_button.size = pack_button.size
		style_button.focus_mode = Control.FOCUS_NONE
		style_button.add_theme_font_size_override('font_size',19)
		style_button.pressed.connect(key.bind(code))
		hud.add_child(style_button)
	hotbar.bag = bag
	hotbar.chosen.connect(key)
	hud.add_child(hotbar)
	pack.size = Vector2(1280,720)
	pack.equipped.connect(selection_changed)
	hud.add_child(pack)
	pack.hide()
	hud.add_child(people_editor)
	hud.add_child(animal_editor)
	people_editor.applied.connect(change_looks)
	animal_editor.applied.connect(change_animals)
	hud.add_child(commands)
	add_child(pad)
	camera.set_perspective(23.0, .5, 65.0)
	camera.environment = Environment.new()
	camera.environment.background_mode = Environment.BG_COLOR
	camera.environment.background_color = Color('ffd8a1')
	camera.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	camera.environment.ambient_light_color = Color('adcaf4')
	camera.environment.fog_enabled = true
	camera.environment.fog_mode = Environment.FOG_MODE_DEPTH
	camera.environment.fog_density = .72
	viewport.add_child(camera)
	sun.rotation_degrees = Vector3(-36,-48,0)
	sun.shadow_blur = 1.25
	sun.shadow_bias = .035
	sun.shadow_normal_bias = .55
	sun.directional_shadow_blend_splits = true
	sun.shadow_enabled = true
	sun.directional_shadow_max_distance = 48
	viewport.add_child(sun)
	load_area(false)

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
	if world:
		positions[int(mystery)] = player
		world.free()
	mystery = to_street
	ghost_layer = null
	pack_button.visible = not mystery
	facing = 0
	action = ''
	pending = Callable()
	pack.hide()
	player = positions[int(mystery)]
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
	place_animals(0)
	for i in 3:
		hud.names[i].visible = mystery
		hud.names[i].text = NPC_NAMES[i]
	hud.title.text = '鸣坂异闻   /   失约' if mystery else '鸣坂北山   /   春耕'
	_process(0)

func redraw(model, old):
	if old: old.free()
	var layer = Art.new()
	if model != cabin or not cabin.editing:
		layer.cube = world.cube
		layer.sight = world.sight
	world.add_child(layer)
	model.draw(layer)
	layer.finish()
	return layer

func refresh_ghost():
	if ghost_layer:
		ghost_layer.free()
		ghost_layer = null
	if not cabin.editing: return
	ghost_layer = Art.new()
	world.add_child(ghost_layer)
	ghost_layer.cube = BoxMesh.new()
	var mat = StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.vertex_color_use_as_albedo = true
	mat.no_depth_test = true
	mat.render_priority = 1
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	ghost_layer.cube.material = mat
	preload('res://cabin_art.gd').new().ghost(cabin,ghost_layer,player)
	ghost_layer.finish()

func _unhandled_input(event: InputEvent):
	if mystery or pack.visible or dresser.visible or commands.visible or not event is InputEventMouse: return
	if not cabin.editing:
		if event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT: key(KEY_F)
		return
	var pixel = event.position*.5
	var plane = Plane(Vector3.UP,cabin.level*Cabin.RISE+Cabin.DECK)
	var hit = plane.intersects_ray(camera.project_ray_origin(pixel),camera.project_ray_normal(pixel))
	if hit == null: return
	var cell = Vector2i(((Vector2(hit.x,hit.z)-Cabin.ORIGIN)*4).floor())
	if not Cabin.SITE.has_point(cell): return
	if cell != cabin.cursor:
		cabin.cursor = cell
		cabin.refresh(player)
		refresh_ghost()
		remaining = 0
	if event is InputEventMouseButton and event.pressed:
		if event.button_index == MOUSE_BUTTON_LEFT: key(KEY_F)
		elif event.button_index == MOUSE_BUTTON_RIGHT: key(KEY_R)

func selection_changed():
	if cabin.editing:
		cabin.refresh(player)
		refresh_ghost()
	hotbar.sync()

func _unhandled_key_input(event: InputEvent):
	if event is InputEventKey and event.pressed and (not event.echo or event.keycode in [KEY_UP,KEY_DOWN,KEY_LEFT,KEY_RIGHT]):
		key(event.keycode)

func face(input: Vector2):
	if input.is_zero_approx(): return
	facing = 2 if absf(input.x)>absf(input.y) else int(input.y<0)
	var mirror = facing==2 and input.x<0
	if mirror != actors[0].flip_h:
		actors[0].flip_h = mirror
		shadows[0].mesh.material.set_shader_parameter('mirror',mirror)

func begin(name_: String, target: Vector2, callback=Callable()):
	face((target-player).rotated(quarter*PI/2))
	action = name_
	progress = 0
	pending = callback
	remaining = 0

func collect(i: int) -> String:
	var result = supplies.collect(bag,i)
	supply_layer = redraw(supplies,supply_layer)
	return result

func use_house() -> String:
	var result = cabin.key(KEY_F,player,quarter)
	house_layer = redraw(cabin,house_layer)
	return result

# Resolve the same nearby target for prompts and all use inputs. Construction
# commits to the undoable draft immediately; world actions commit on completion.
func interaction(execute: bool) -> String:
	var use_key = 'A  ' if pad.active else 'F  '
	if cabin.editing:
		if execute: return build(KEY_F)
		return '' if cabin.reason else use_key+'放置'+Cabin.NAMES[cabin.kind]
	var hint = cabin.hint(player)
	if hint:
		if execute: begin('interact',player,use_house)
		return use_key+hint
	var resource = supplies.nearby(player)
	var job = 'gather' if resource >= 0 else farm.action(player)
	if not job:
		if cabin.ramp and cabin.ramp.progress(player) > .5:
			return ('X  ' if pad.active else 'B  ')+'铺设梯口平台'
		return ''
	var tool = Bag.GATHER_TOOLS[resource] if resource >= 0 else Bag.REQUIRED.get(job,-1)
	if job == 'sow': tool = bag.seed_choice
	if execute and tool >= 0 and bag.selected != tool:
		bag.equip(bag.slots.find(tool))
		selection_changed()
	var reason = bag.requirement(job,resource,tool)
	if reason:
		if execute: return reason
		return ('Y  ' if pad.active else 'I  ')+('查看种子' if job == 'sow' else '修理'+Bag.NAMES[tool])
	if not execute:
		if job == 'sow': return use_key+'播'+Bag.NAMES[tool].trim_suffix('种')
		return use_key+('采集'+Bag.NAMES[Bag.WOOD+resource] if resource >= 0 else farm.hint(player))
	if resource >= 0: begin(job,Supplies.POINTS[resource],collect.bind(resource))
	elif job == 'chest': begin('interact',farm.target_point(player),open_chest.bind(farm.chest_at(player)))
	elif job == 'interact': return farm.key(KEY_F,player)
	else: begin(job,farm.target_point(player),farm.key.bind(KEY_F,player))
	return ''

func open_chest(chest) -> String:
	pack.show_pack(bag,false,chest)
	return ''

func build(code: int) -> String:
	var count = cabin.parts.size()
	var level = cabin.level
	var result = cabin.key(code,player,quarter)
	if count != cabin.parts.size() and code not in [KEY_Z,KEY_Y,KEY_ESCAPE]: begin('hammer',cabin.preview().bounds().get_center())
	if count != cabin.parts.size() or level != cabin.level or code in [KEY_B,KEY_ESCAPE]:
		house_layer = redraw(cabin,house_layer)
	refresh_ghost()
	hotbar.sync()
	update_controls()
	return result

func update_controls():
	pack_button.text = ('建造背包' if cabin.editing else '随身背包')+('   Y' if pad.active else '   I')
	style_buttons[KEY_P].text = '人物造型' if pad.active else '人物造型   P'
	style_buttons[KEY_O].text = '动物造型' if pad.active else '动物造型   O'

func open_actions():
	var options = {}
	if pack.visible:
		if not pack.use.disabled: options[pack.use.text] = key.bind(KEY_F)
		if not pack.repair.disabled: options['修理工具'] = key.bind(KEY_R)
		options['移动 / 换位'] = key.bind(KEY_M)
		options['整理当前栏'] = pack.sort_slots
		if pack.shipping:
			options['免费补种'] = pack.refill_seeds
			if not pack.sale.disabled: options[pack.sale.text] = pack.confirm_sale
	elif cabin.editing:
		options['确认改建'] = key.bind(KEY_B)
		if cabin.kind == Cabin.STAIRS: options['减小宽度'] = key.bind(KEY_MINUS)
		if cabin.kind in [Cabin.STAIRS,Cabin.BOARD,Cabin.WALL,Cabin.WINDOW,Cabin.ROOF]: options['调整宽度'] = key.bind(KEY_COMMA)
		if cabin.kind in [Cabin.BOARD,Cabin.ROOF,Cabin.WINDOW]: options['调整高度' if cabin.kind == Cabin.WINDOW else '调整长度'] = key.bind(KEY_PERIOD)
		if cabin.kind == Cabin.WINDOW:
			options['抬高窗台'] = key.bind(KEY_BRACKETRIGHT)
			options['降低窗台'] = key.bind(KEY_BRACKETLEFT)
		options['关闭连铺' if cabin.repeat else '开启连铺'] = key.bind(KEY_G)
		options['上一层'] = key.bind(KEY_PAGEUP)
		options['下一层'] = key.bind(KEY_PAGEDOWN)
		options['拆除'] = key.bind(KEY_X)
		options['撤销'] = key.bind(KEY_Z)
		options['重做'] = key.bind(KEY_Y)
		options['放弃本轮改建'] = key.bind(KEY_ESCAPE)
	else:
		if not mystery:
			options['随身背包'] = key.bind(KEY_I)
			options['开始建造'] = key.bind(KEY_B)
			options['切换种子'] = key.bind(KEY_C)
		else:
			options['日历与手册'] = key.bind(KEY_J)
			options['等待下一时段'] = key.bind(KEY_T)
		options['人物造型'] = key.bind(KEY_P)
		options['动物造型'] = key.bind(KEY_O)
		options['切换试玩'] = key.bind(KEY_TAB)
	commands.open(options)

func key(code: int):
	if commands.visible:
		commands.key(code)
		return
	if dresser.visible:
		if code == KEY_ESCAPE or code == (KEY_O if dresser == animal_editor else KEY_P): dresser.hide()
		return
	if code == KEY_V and not pending.is_valid():
		open_actions()
		return
	if code in [KEY_P,KEY_O] and not pack.visible and not pending.is_valid():
		dresser = animal_editor if code == KEY_O else people_editor
		dresser.gamepad = pad.active
		dresser.open(animals if code == KEY_O else recipes)
		return
	if code == KEY_TAB:
		if cabin.editing: build(KEY_ESCAPE)
		load_area(not mystery)
		return
	if pack.visible:
		pack.key(code)
		return
	if pending.is_valid():
		if code == KEY_ESCAPE:
			action = ''
			pending = Callable()
		return
	if code in [KEY_Q,KEY_E]:
		quarter = posmod(quarter + (1 if code == KEY_E else -1),4)
		return
	if mystery:
		if code == KEY_F and not story.text: begin('interact',player)
		story.key(code,player)
		return
	if code in [KEY_W,KEY_A,KEY_S,KEY_D]: return
	remaining = 2.2
	if code == KEY_I:
		pack.show_pack(bag,cabin.editing)
	elif code >= KEY_1 and code <= KEY_8:
		notice = bag.equip(code-KEY_1)
		selection_changed()
	elif code in [KEY_F,KEY_SPACE]: notice = interaction(true)
	elif cabin.editing or code == KEY_B: notice = build(code)
	elif code == KEY_C: notice = farm.key(code,player)
	else: remaining = 0

func can_walk(p: Vector2) -> bool:
	if mystery:
		if not Rect2(-7.6,-2.58,15.2,6.95).has_point(p): return false
		if Rect2(1.94,-2.75,2.12,1.25).has_point(p): return false
		for npc in [story.nao(),Street.GEN,Street.AKI]:
			if p.distance_to(npc)<.47 and p.distance_to(npc)<=player.distance_to(npc): return false
		return true
	if not Rect2(-7.55,-5.5,15.1,10.65).has_point(p): return false
	var mirrored = Vector2(absf(p.x),p.y)
	if mirrored.distance_to(Vector2(1.3,-5.75)) < .37: return false
	return not cabin.blocked(p) and not farm.blocked(p)

func walk(input: Vector2, delta: float, running = false):
	var start = player
	var motion = input.normalized().rotated(-quarter*PI/2)*delta*(RUN_SPEED if running else WALK_SPEED)
	var parts = maxi(1,ceili(motion.length()/.08))
	for i in parts:
		var next = player + Vector2(motion.x/parts,0)
		if next != player and can_walk(next):
			player = next
			if not mystery: cabin.step_to(player)
		next = player + Vector2(0,motion.y/parts)
		if next != player and can_walk(next):
			player = next
			if not mystery: cabin.step_to(player)
	face(input)
	var distance = player.distance_to(start)
	if distance > 0:
		gait = 'run' if running else 'walk'
		stride = fposmod(stride+distance/(2.35 if running else 1.85),1.0)

func _process(delta: float):
	elapsed += delta
	remaining -= delta
	gait = ''
	if action:
		progress += delta / (.32 if action=='hammer' else .58)
		if progress >= 1:
			action = ''
			if pending.is_valid():
				notice = pending.call()
				pending = Callable()
				remaining = 2.2
	elif not commands.visible and not dresser.visible and not pack.visible and not (story.text != '' if mystery else cabin.editing):
		var input = Vector2(int(Input.is_key_pressed(KEY_D))-int(Input.is_key_pressed(KEY_A)),int(Input.is_key_pressed(KEY_S))-int(Input.is_key_pressed(KEY_W)))
		if not input: input = pad.stick
		if input: walk(input,delta,pad.running or Input.is_key_pressed(KEY_SHIFT))
	if not gait: stride = 0.0
	pose(0,artists[0].frame(facing,int(progress*4) if action else int(stride*8),action if action else gait))
	var ground = .07
	if mystery and absf(player.x)<4 and player.y>3.025: ground = .24
	troupe.tick(delta,quarter)
	if not mystery:
		minutes += delta/6.0
		if farm.tick(delta,player): field_layer = redraw(farm,field_layer)
		if cabin.update_view(player): house_layer = redraw(cabin,house_layer)
		if supplies.tick(delta): supply_layer = redraw(supplies,supply_layer)
		ground = cabin.ground
	actors[0].position = Vector3(player.x,ground,player.y)
	feet[0] = Vector3(player.x,ground,player.y)
	update_camera(delta)
	for i in actors.size():
		if i > 0: feet[i] = actors[i].position
		shadows[i].position = feet[i]-Vector3.UP*.035
	world.sight.set_shader_parameter('feet',feet)
	update_hud()
	for i in petals.size():
		var t = elapsed + 2.731*i
		petals[i].position = Vector3(fposmod(t*.86+i*31,20)-10,5-fposmod(t*.53,5),sin(t*1.5)*.46+fposmod(i*3.782,16)-8)
		petals[i].rotation.z = t*2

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
	var distance = SPAN / (2.0 * tan(deg_to_rad(camera.fov)*.5))
	camera.rotation = Vector3(-deg_to_rad(PITCH),angle,0)
	camera.position = focus + camera.basis.z*distance
	# Compensate for foreshortening without tipping heads through nearby geometry.
	var upright = Basis(Vector3.UP,angle)
	upright.y /= camera.basis.y.y
	for actor in actors: actor.basis = upright
	for animal in troupe.sprites: animal.basis = upright
	camera.environment.fog_depth_begin = distance+1.8
	camera.environment.fog_depth_end = distance+16.0
	grade.set_shader_parameter('editing',editing)
	if mystery:
		var points = [story.nao(),Street.GEN,Street.AKI]
		for i in 3:
			var pos = Vector3(points[i].x,.07,points[i].y)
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
		var bounds = cabin.preview().bounds()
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
	for sign in world.signs: fade_detail(sign,count,blend)
	for halo in world.halos: fade_detail(halo,count,blend)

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
	var from_noon := absf(now-720.0)
	var gold := smoothstep(120,310,from_noon)
	var dusk := smoothstep(290,375,from_noon)
	sun.rotation_degrees.x = lerpf(-54,-24,gold)
	sun.light_color = Color('fff2d6').lerp(Color('ffb573'),gold)
	sun.light_energy = lerpf(.96,1.32,gold)*(1.0-.92*dusk)
	sun.shadow_opacity = .94-.52*dusk
	camera.environment.ambient_light_energy = .48-.11*dusk
	camera.environment.fog_light_color = Color('ffe6c2').lerp(Color('ffbd91'),gold).lerp(Color('8074a4'),dusk)
	grade.set_shader_parameter('dusk',dusk)
	world.sight.set_shader_parameter('dusk',dusk)
	for lamp in world.lamps: lamp.light_energy = .35+3.1*dusk
	var tint := Color.WHITE.lerp(Color('8489bb'),dusk)
	for tree in world.grove:
		tint.a = tree.modulate.a
		tree.modulate = tint

func update_hud():
	var now = Street.STOPS[story.slot] if mystery else int(minutes)%1440
	var day = 7+story.day if mystery else floori(minutes/1440)
	var date = Time.get_date_dict_from_unix_time(date_origin + 86400*day)
	_light_at(now)
	hotbar.visible = not mystery and not pack.visible and not dresser.visible
	if hotbar.visible: hotbar.sync()
	hud.message.position.y = 534
	hud.clock.text = '%d.%02d.%02d   %02d:%02d   /   %s   %s' % [date.year,date.month,date.day,now/60,now%60,'静时' if mystery else '流时',COMPASS[quarter]]
	hud.book.visible = mystery and story.calendar
	var hint = ''
	var info = ''
	var modal = pack.visible or commands.visible or dresser.visible
	if mystery:
		hud.mission.text = story.objective()
		if story.calendar: hud.book.text = story.agenda()
		if not modal:
			info = story.text
			hint = story.hint(player,pad.active)
	else:
		hud.mission.text = cabin.status if cabin.editing else farm.status()
		if not modal:
			if not pending.is_valid(): hint = interaction(false)
			if remaining > 0: info = notice
	hud.prompt(hint)
	hud.center_text(hud.message,info)
