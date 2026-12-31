extends Node

const MAPS = [preload('res://foundation/mountain.tscn'),preload('res://foundation/street.tscn'),
	preload('res://foundation/estate.tscn'),preload('res://foundation/honmachi.tscn')]
const REGIONS = ['北山','旧商街','住宅区','鸣坂本町']
const Controls = preload('res://foundation/controls.gd')
const Pack = preload('res://foundation/pack.gd')
const House = preload('res://foundation/house.gd')
const Garden = preload('res://foundation/garden.gd')
const Mine = preload('res://foundation/mine.gd')
const Drops = preload('res://foundation/drops.gd')
var drops = Drops.new()
var till_at := Vector2.INF
const Mountain = preload('res://foundation/mountain.gd')
const Crafting = preload('res://foundation/crafting.gd')
const Save = preload('res://foundation/save.gd')
const Player = preload('res://actors/player/player.tscn')
const Looks = preload('res://looks.gd')
const SETTINGS = 'user://narusaka-foundation.cfg'
const WORK_TIME = .36
const DEMOLITION = 10
var hammer_target
var hammer_left := 0.0
const RECOVERY = 10.0
var cuts := {}
var chopping := -1
var elapsed := 0.0

var pack = Pack.new()
var house = House.new(pack)
var garden = Garden.new()
var crafting = Crafting.new()
var saves = Save.new()
var camera = preload('res://foundation/view.gd').new()
var quality = preload('res://core/settings/quality.gd').new()
var sounds = preload('res://sounds.gd').new()
var music = preload('res://music.gd').new()
var artist = preload('res://pixels.gd').new(Looks.preset(0))
var ui = preload('res://foundation/notebook.gd').new()
var region := 0
var hour := 12
var weather := '晴'
var player := Vector2(0,1)
var mine_depleted := 0
var in_mine := false
var on_mountain: bool:
	get: return region == 0 and not in_mine
var world
var actor
var house_layer
var ghost
var target
var plot := -1
var resource_id := -1
var heading := Vector2.DOWN
var stride := 0.0
var action := ''
var work_left := 0.0
var repeat_dir := Vector2i.ZERO
var repeat_left := 0.0
var volume := 70
var preferences := SETTINGS

func _init():
	if DisplayServer.get_name() == 'headless':
		saves.path = ''
		preferences = ''

func _ready():
	get_tree().auto_accept_quit = false
	Controls.install()
	camera.mount(self)
	add_child(sounds)
	add_child(music)
	load_settings()
	var notice = saves.load_game(self)
	if not saves.has_progress: garden.scatter(house,true)
	add_child(ui)
	ui.mount(self)
	_enter(region,true)
	ui.open('start')
	if notice: ui.detail.text = notice+'\n\n'+ui.detail.text

func load_settings():
	var config := ConfigFile.new()
	if preferences and config.load(preferences) == OK:
		quality.level = clampi(config.get_value('display','quality',1),0,2)
		volume = clampi(config.get_value('audio','volume',70),0,100)
	_apply_settings()

func _apply_settings():
	quality.apply_view(camera.viewport,camera.environment,camera.sun)
	AudioServer.set_bus_mute(0,volume == 0)
	AudioServer.set_bus_volume_db(0,linear_to_db(maxi(1,volume)*.01))

func adjust(id: String,step: int):
	if id == 'quality': quality.level = posmod(quality.level+step,quality.LABELS.size())
	else: volume = clampi(volume+step*10,0,100)
	_apply_settings()
	if not preferences: return
	var config := ConfigFile.new()
	config.set_value('display','quality',quality.level)
	config.set_value('audio','volume',volume)
	if config.save(preferences) != OK: ui.error('设置已生效，但无法写入磁盘')

func _notification(what):
	if what == NOTIFICATION_WM_CLOSE_REQUEST:
		if ui.page in ['start','restart']: get_tree().quit()
		else: save_game(true)

func save_game(leaving := false):
	if not saves.store(self):
		if leaving: ui.open('unsaved')
		ui.error('存档写入失败，原存档已保留')
	elif leaving: get_tree().quit()
	else: ui.tell('手帐已保存')

# State survives travel. Nodes, rendering batches and collision queries belong to one map only.
func _enter(destination: int,restoring := false):
	house.quick = false
	target = null
	plot = -1
	till_at = Vector2.INF
	resource_id = -1
	chopping = -1
	house_layer = null
	ghost = null
	camera.last_layer = null
	camera.last_center = Vector3.INF
	if world: world.free()
	region = destination
	camera.build_zoom = 0.0
	camera.quick_zoom = 0.0
	world = Mine.new() if in_mine else MAPS[region].instantiate()
	camera.viewport.add_child(world)
	world.sun_yaw = camera.sun.rotation.y
	if in_mine: world.depleted = mine_depleted
	if on_mountain:
		world.forest = garden.forest
		garden.rehome(house)
		world.piles = garden.piles
		house.forest = garden.forest
	hammer_target = null
	world.mount()
	if restoring and region:
		var home = world.shops.parcel_at(player)
		if home and home.address.kind == 'shop': world.shops.restore(player,saves.shop_floor)
	if not restoring or world.blocked(player):
		player = world.spawn
		house.storey = 0
		house.ramp = null
	if on_mountain:
		house.update_view(player)
		house_layer = house.redraw(world,null)
		garden.dirty = Garden.ALL
		garden.marked = -1
		garden.preview = Vector2.INF
		drops.mount(self)
	actor = Player.instantiate()
	actor.mount(world,artist.frame(0,0,''),true)
	actor.show_silhouette(true)
	heading = Vector2.DOWN
	work_left = 0
	stride = 0
	_sync_player()
	_pose(false)
	camera.grade.set_shader_parameter('arcade',region != 0)
	if restoring:
		camera.yaw = camera.angle
		camera.aim(self)
	else: camera.start_entry(self)
	set_environment(hour,weather)
	equip_slot(pack.current)

func set_environment(at: int,sky: String):
	hour = at
	weather = sky
	var local_sky := '晴' if in_mine else weather
	camera.set_daylight(21 if in_mine else hour,local_sky)
	garden.set_rain(camera.RAIN.has(weather))
	if on_mountain and garden.dirty:
		garden.draw(world,garden.marked,till_at)
		ui.refresh_hud()
	sounds.set_weather(local_sky)
	music.select(region)

func new_game():
	if not saves.has_progress and not saves.blocked:
		ui.close()
		camera.start_entry(self)
		return
	if not saves.archive_progress():
		ui.error('旧存档归档失败，未开始新游戏')
		return
	ui.close()
	pack = Pack.new()
	house = House.new(pack)
	garden = Garden.new()
	crafting = Crafting.new()
	drops = Drops.new()
	garden.scatter(house,true)
	in_mine = false
	mine_depleted = 0
	cuts.clear()
	hour = 12
	weather = '晴'
	camera.angle = 0.0
	camera.yaw = 0.0
	saves.blocked = false
	_enter(0)
	if not saves.store(self): ui.error('新进度尚未保存，旧存档已归档')

func travel(destination: int):
	ui.close()
	if destination == region and not in_mine: return
	in_mine = false
	_enter(destination)
	if not saves.store(self): ui.error('存档写入失败，原存档已保留')

func rest(days := 1):
	ui.close()
	for i in days:
		garden.rest()
		var trees: int = garden.forest.size()
		garden.grow_forest(house)
		if trees != garden.forest.size(): garden.rehome(house)
		garden.scatter(house)
	cuts.clear()
	chopping = -1
	mine_depleted = 0
	if region == 0:
		world.depleted = 0
		if in_mine: world.layout()
		else: world.sync_ground()
		# A replenished rock or tree must not trap the player inside it.
		if world.blocked(player): player = world.spawn
		camera.last_center = Vector3.INF
		_sync_player()
		camera.aim(self)
	ui.refresh_hud()
	save_game()

func _sync_player():
	world.update_player(player)
	if region == 0:
		if on_mountain and house.update_view(player): house_layer = house.redraw(world,house_layer)
		_find_target()
	var ground: float = 0.0 if in_mine else (house.ground if on_mountain else world.shops.ground)
	actor.position = Vector3(player.x,ground,player.y)
	actor.shadow.position = actor.position

func _find_target():
	var item = house.nearby(player) if on_mountain else null
	var bed := -1
	var pickup: int = world.nearest if in_mine or world.nearest == Mountain.PORTAL else -1
	var candidate := Vector2.INF
	if on_mountain and pack.held() == 'tree_seed' and world.nearest != Mountain.PORTAL:
		item = null
		var ahead := (player+heading.normalized()*1.4).floor()+Vector2(.5,.5)
		if not house.storey and not house.ramp and garden.can_sprout(ahead,house): candidate = ahead
	elif on_mountain and item and world.nearest >= 0 and world.nearest < world.loose_count and not house.storey and not house.ramp:
		var bounds: Rect2 = item.bounds()
		if player.distance_squared_to(world.point(world.nearest)) < player.distance_squared_to(player.clamp(bounds.position,bounds.end)): item = null
	if on_mountain and not item and not house.storey and not house.ramp and pack.held() != 'tree_seed':
		bed = garden.nearest(player)
		pickup = world.nearest
		if pack.held() == 'hoe' and pickup == -1 and (bed < 0 or garden.point(bed).floor() != player.floor()) and garden.expandable(player,house):
			candidate = player.floor()+Vector2(.5,.5)
			bed = -1
		if bed >= 0 and pickup >= 0:
			if player.distance_squared_to(garden.point(bed)) < player.distance_squared_to(world.point(pickup)): pickup = -1
			else: bed = -1
	if on_mountain: garden.draw(world,bed,candidate)
	if item == target and plot == bed and resource_id == pickup and till_at == candidate: return
	till_at = candidate
	target = item
	plot = bed
	resource_id = pickup
	chopping = -1
	ui.refresh_hud()

func can_chop() -> bool:
	return resource_id >= 0 and pack.held() == 'axe' and world.required(resource_id) == 'axe'

func durability() -> int:
	if house.demolishing and (house.quick or house.editing):
		return DEMOLITION if house.removal and not house.reason else 0
	if not can_chop(): return 0
	return garden.forest[world.point(resource_id)]*2

func chops() -> int:
	var key
	if house.demolishing and (house.quick or house.editing): key = house.removal
	elif can_chop(): key = world.point(resource_id)
	else: return 0
	return cuts[key].hits if cuts.has(key) and cuts[key].expires > elapsed else 0

func _tick_damage(dt: float):
	elapsed += dt
	for key in cuts:
		if elapsed < cuts[key].expires: continue
		cuts.erase(key)
		ui.refresh_hud()
		break

func _tick_outdoors(dt: float):
	_tick_damage(dt)
	if on_mountain and drops.items: drops.tick(self,dt)
	if house.open_doors and house.close_due(dt,player if on_mountain else Vector2.INF) and on_mountain:
		_door_changed(false)

func _door_changed(opened: bool):
	house_layer = house.redraw(world,house_layer)
	sounds.play('open' if opened else 'close')
	_find_target()
	ui.refresh_hud()

func interaction() -> String:
	if resource_id == Mountain.PORTAL: return '离开旧矿洞' if in_mine else '进入旧矿洞'
	if target:
		if target.kind == House.DOOR: return '关门' if target.opened else '拉开推门'
		return '使用'+Pack.NAMES[House.PARTS.find_key(target.kind)]
	if on_mountain and pack.held() == 'tree_seed':
		if garden.forest.size() >= Mountain.MAX_TREES: return '林地已满，先砍一棵树'
		return '种下树种  ·  无需浇水' if till_at.is_finite() else '请面向空地，远离道路、田地、房屋和树木'
	if till_at.is_finite(): return '开垦新田  ·  石锄'
	if plot >= 0: return garden.hint(plot,pack)
	if resource_id >= 0:
		var tool = world.required(resource_id)
		if tool and pack.held() != tool: return '请选中'+Pack.NAMES[tool]
		if tool == 'axe': return '伐木 %d / %d  ·  按住连砍  ·  树枝 × 8、树种 × 1' % [chops(),durability()]
		if tool: return '采矿  ·  石头 × 8'
		return '拾取%s × 2' % Pack.NAMES[world.resource(resource_id)]
	return ''

func interact():
	if region != 0:
		ui.open('travel',region)
		return
	if resource_id == Mountain.PORTAL:
		in_mine = not in_mine
		player = Mine.ENTRY if in_mine else Mountain.ENTRANCE+Vector2.DOWN*.75
		_enter(0,true)
		if not saves.store(self): ui.error('存档写入失败，原存档已保留')
		return
	if on_mountain and pack.held() == 'tree_seed':
		if not till_at.is_finite() or not garden.can_sprout(till_at,house):
			ui.error(interaction())
			return
		var issue = pack.exchange({'tree_seed':1},{})
		if issue:
			ui.error(issue)
			return
		garden.forest[till_at] = 1
		if garden.rehome(house): world.sync_ground()
		else: world.sync_trees()
		_work('sow',till_at)
		_sync_player()
		ui.tell('种下树苗，四天后长成大树')
		return
	if target:
		if target.kind == House.DOOR:
			if target.opened and house.touches(player,target):
				ui.error('请先离开门口')
				return
			house.set_door(target,not target.opened)
			_door_changed(target.opened)
		else: ui.open(House.PARTS.find_key(target.kind))
	elif till_at.is_finite() and pack.held() == 'hoe':
		plot = garden.extend_at(Vector2i(till_at.floor()))
		till_at = Vector2.INF
		tend()
	elif plot >= 0: tend()
	elif resource_id >= 0:
		var id = world.resource(resource_id)
		var tool = world.required(resource_id)
		if can_chop():
			if action == 'axe' and work_left > 0: return
			var hits := chops()+1
			if hits < durability():
				cuts[world.point(resource_id)] = {hits=hits,expires=elapsed+RECOVERY}
				chopping = resource_id
				_work('axe',world.point(resource_id))
				ui.refresh_hud()
				return
			chopping = -1
		var issue = world.gather(pack)
		if issue:
			ui.error(issue)
			return
		if in_mine: mine_depleted = world.depleted
		elif tool == 'axe':
			garden.forest.erase(world.point(resource_id))
			cuts.erase(world.point(resource_id))
		else: garden.piles.erase(world.point(resource_id))
		_work(tool if tool else 'gather',world.point(resource_id))
		if tool == 'axe': drops.scatter(self,world.point(resource_id),{id:8,'tree_seed':1})
		else:
			if tool: sounds.play('gather',-9.0)
			ui.tell('%s  +%d' % [Pack.NAMES[id],8 if tool else 2])
		world.update_player(player)
		_find_target()
		ui.refresh_hud()
	else: ui.tell('靠近碎石或矿脉再互动' if in_mine else '靠近树枝、碎石、田格、工作台或北边的旧矿洞再互动')

func _work(motion: String,point: Vector2):
	action = motion
	work_left = WORK_TIME
	if player != point: heading = player.direction_to(point)
	sounds.play({'axe':'chop','pick':'mine'}.get(motion,motion),-9.0 if motion == 'gather' else 0.0)
	_pose(false)

func tend():
	var job = garden.action(plot,pack.held())
	var harvested := ''
	if job == 'harvest': harvested = Garden.FRUIT[garden.plots[plot].crop.seed]
	var issue = garden.work(plot,pack)
	if issue:
		ui.error(issue)
		return
	ui.notice.hide()
	if job == 'sow' and garden.rehome(house):
		world.sync_ground()
		world.update_player(player)
	_work(job,garden.point(plot))
	if harvested:
		sounds.play('gather',-9.0)
		var book = crafting.learn('kitchen')
		ui.tell('收获%s  ·  %s' % [Pack.NAMES[harvested],book if book else '已放入背包'])
	garden.draw(world,plot)
	ui.refresh_hud()

func craft(station: String,id: String):
	if station != 'hand':
		var nearby = house.nearby(player) if on_mountain else null
		if not nearby or House.PARTS.find_key(nearby.kind) != station:
			ui.error('请靠近'+Crafting.STATIONS[station])
			return
	var issue = crafting.craft(pack,station,id)
	if issue:
		ui.error(issue)
		return
	sounds.play('hammer' if station != 'stove' else 'place')
	if id == 'hammer' and pack.held() == id: equip_slot(pack.current)
	if id in ['bench','stove']:
		if on_mountain:
			begin_build(id)
			ui.tell('已做成%s，在北山选址放置，或返回收进背包' % Pack.NAMES[id])
		else:
			ui.refresh_menu()
			ui.tell('已做成%s，已放入背包，请回北山摆放' % Pack.NAMES[id])
	else:
		ui.tell('完成  ·  %s × %d' % [Pack.NAMES[id],Crafting.RECIPES[id].get('yield',1)])
		ui.refresh_menu()

func switch_tool(step: int):
	pack.cycle(step)
	sounds.play('tick')
	equip_slot(pack.current)

func equip_slot(slot: int):
	chopping = -1
	pack.current = slot
	var id = pack.held()
	if on_mountain: _find_target()
	if on_mountain and (id in House.PARTS or id == 'hammer'):
		house.quick = true
		house.select('remove' if id == 'hammer' else id)
		house.turn = 0
		_quick_preview(true)
	else: _leave_quick()

func _leave_quick():
	if house.quick:
		house.quick = false
		house.stop()
		ghost = house.redraw_ghost(world,ghost,player)
	ui.refresh_hud()

func _quick_preview(force := false):
	if house.aim_ahead(player,heading) or force:
		house.plan(player)
		ghost = house.renderer.redraw_ghost(house,world,ghost,player,true)
		ui.refresh_hud()
	house.renderer.follow_grid(house,ghost,player)

func _walk(direction: Vector2,dt: float) -> bool:
	if direction == Vector2.ZERO: return false
	heading = direction.rotated(-camera.yaw)
	var displacement := heading*dt*(6.0 if Input.is_action_pressed('run') else 3.6)
	var steps := ceili(displacement.length()/.1)
	var old := player
	var redraw := false
	for _i in steps:
		for axis in 2:
			if not displacement[axis]: continue
			var p := player
			p[axis] += displacement[axis]/steps
			if world.blocked(p) or (on_mountain and house.blocked(p)): continue
			player = p
			if on_mountain: redraw = house.update_view(player) or redraw
			elif region: world.shops.step_to(player)
	if player == old:
		if on_mountain and pack.held() == 'tree_seed': _find_target()
		return false
	if redraw: house_layer = house.redraw(world,house_layer)
	_sync_player()
	var before := floori(stride/4)
	stride += player.distance_to(old)*4.5
	if floori(stride/4) != before:
		var surface = 'stone' if in_mine else (world.surface(player) if region else ('wood' if house.inside else 'grass'))
		sounds.play(surface,-8.0)
	return true

func _pose(moving: bool):
	var facing = actor.orient(heading.rotated(camera.yaw))
	var motion = 'walk' if moving else ''
	var frame := int(stride)%8 if moving else 0
	if work_left > 0.0:
		motion = action
		frame = clampi(int((1.0-work_left/WORK_TIME)*4),0,3)
	actor.pose(artist.frame(facing,frame,motion,ui.ART.get(pack.held(),-1)))

func materials() -> Array:
	var available := []
	for id in House.PARTS:
		if pack.count(id): available.append(id)
	available.append('remove')
	return available

func begin_build(id: String):
	if not on_mountain:
		ui.error('建造请先返回北山')
		return
	ui.close()
	if not house.editing:
		_leave_quick()
		house.start(id,player)
		actor.visible = false
		actor.shadow.visible = false
		garden.draw(world,-1)
		work_left = 0
		camera.build_focus = player
	else: house.select(id)
	_preview(true)

func end_build():
	ui.close()
	house.stop()
	house.update_view(player)
	house_layer = house.redraw(world,house_layer)
	ghost = house.redraw_ghost(world,ghost,player)
	actor.visible = true
	actor.shadow.visible = true
	_sync_player()
	_pose(false)
	camera.aim(self)
	ui.refresh_hud()

func _preview(rebuild := false):
	house.plan(player)
	if rebuild: house_layer = house.redraw(world,house_layer)
	ghost = house.redraw_ghost(world,ghost,player)
	camera.track(house)
	camera.aim(self)
	ui.refresh_hud()

func move_cursor(cell: Vector2i):
	var next = cell.clamp(Vector2i.ZERO,house.lot.size-Vector2i.ONE)
	if next == house.cursor: return
	house.cursor = next
	_preview()

func build_action(command: String):
	var issue := ''
	match command:
		'prev','next':
			var list := materials()
			var i := list.find('remove' if house.demolishing else house.chosen())
			var step := 1 if command == 'next' else -1
			house.select(list[posmod(i+step,list.size()) if i >= 0 else (0 if step > 0 else -1)])
		'turn':
			if house.demolishing: return
			house.turn = (house.turn+1)%4
		'width','length':
			if house.demolishing: return
			house.cycle_dimension(command == 'width')
		'up','down':
			var level: int = house.level+(1 if command == 'up' else -1)
			if level < 0 or level >= House.LEVELS:
				ui.error('楼层范围为 1 到 8 层')
				return
			house.level = level
		'remove': house.select('remove')
		'undo','redo': issue = house.revisit(command == 'undo',player)
		'accept':
			var change = house.plan(player)
			if house.demolishing and not change.error:
				if hammer_left > 0: return
				hammer_target = house.removal
				hammer_left = WORK_TIME
				if house.quick: _work('hammer',player)
				else: sounds.play('hammer')
				var hits := chops()+1
				if hits < DEMOLITION:
					cuts[hammer_target] = {hits=hits,expires=elapsed+RECOVERY}
					ui.refresh_hud()
					return
				cuts.erase(hammer_target)
				hammer_target = null
			issue = house.commit(change)
	if issue:
		ui.error(issue)
		return
	if command in ['accept','undo','redo']:
		if garden.rehome(house): world.sync_ground()
		sounds.play('break' if house.demolishing else 'place')
		var book = house.progress(crafting)
		if book: ui.tell(book)
		elif command != 'accept': ui.tell('已撤销' if command == 'undo' else '已重做')
		elif house.demolishing: ui.tell('构件已退回背包')
		elif house.kind == House.STAIRS: ui.tell('走上木楼梯，选木地板铺设上层出口')
		else: ui.tell('已放好%s' % Pack.NAMES[house.chosen()])
	if house.quick:
		if command == 'accept':
			house_layer = house.redraw(world,house_layer)
			_sync_player()
			if not pack.held():
				_leave_quick()
				return
		_quick_preview(true)
	else: _preview(command not in ['turn','width','length','prev','next','remove'])

func _input(event: InputEvent):
	if event is InputEventJoypadButton or (event is InputEventJoypadMotion and absf(event.axis_value) > .38): ui.use_pad(true)
	elif event is InputEventKey or event is InputEventMouseButton: ui.use_pad(false)

func _unhandled_input(event: InputEvent):
	if ui.page or camera.entry_time >= 0: return
	if house.quick and event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT:
		build_action('accept')
	if not house.editing: return
	if not (event is InputEventMouseMotion or event is InputEventMouseButton): return
	var cell = camera.cell_under(event.position,house)
	if cell == null: return
	move_cursor(cell)
	if event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT: build_action('accept')

func _direction(direction: Vector2,dt: float):
	var d := Vector2i.ZERO
	if absf(direction.x) > absf(direction.y): d.x = signi(roundi(direction.x*100))
	else: d.y = signi(roundi(direction.y*100))
	repeat_left -= dt
	if d == Vector2i.ZERO:
		repeat_dir = d
		return
	if repeat_dir == d and repeat_left > 0: return
	repeat_left = (.12 if ui.page else .075) if repeat_dir == d else .29
	repeat_dir = d
	if ui.page: ui.navigate(d)
	else:
		move_cursor(house.cursor+Vector2i(Vector2(d).rotated(-camera.angle).round()))

func _process(delta: float):
	var dt := minf(delta,.1)
	ui.tick(delta)
	camera.tick_weather(dt)
	if ui.page or not Input.is_action_pressed('accept'): chopping = -1
	if ui.page in ['start','restart']:
		if Input.is_action_just_pressed('accept') or Input.is_action_just_pressed('ui_accept'): ui.activate()
		elif ui.page == 'restart' and (Input.is_action_just_pressed('back') or Input.is_action_just_pressed('settings')): ui.back()
		elif Input.is_action_just_pressed('settings'): ui.select_start_settings()
		else: _direction(Input.get_vector('west','east','north','south'),dt)
		return
	if camera.entry_time >= 0:
		var skip := Input.is_action_just_pressed('accept') or Input.is_action_just_pressed('back') or Input.is_action_just_pressed('ui_accept') or Input.get_vector('west','east','north','south') != Vector2.ZERO
		camera.advance_entry(self,camera.ENTRY_DURATION if skip else delta)
		return
	var zoom_goal := float(house.editing)
	var quick_goal := float(house.quick)
	if camera.build_zoom != zoom_goal or camera.quick_zoom != quick_goal:
		camera.build_zoom = move_toward(camera.build_zoom,zoom_goal,dt/.38)
		camera.quick_zoom = move_toward(camera.quick_zoom,quick_goal,dt/.38)
		camera.aim(self)
	if camera.turn_time < camera.TURN_DURATION:
		camera.advance_turn(dt)
		camera.aim(self)
	if Input.is_action_just_pressed('settings'):
		if ui.page: ui.back()
		else: ui.open('settings')
		return
	if Input.is_action_just_pressed('journal'):
		var journal := 'site' if house.editing else 'journal'
		if not ui.page: ui.open(journal)
		elif ui.page == journal: ui.close()
		return
	if Input.is_action_just_pressed('back'):
		if ui.page: ui.back()
		elif house.editing: end_build()
		elif house.quick: _leave_quick()
		return
	var direction := Input.get_vector('west','east','north','south')
	if ui.page:
		if Input.is_action_just_pressed('accept'): ui.activate()
		elif Input.is_action_just_pressed('kit') and ui.page == 'pack': ui.equip()
		elif Input.is_action_just_pressed('prev'): ui.flip(-1)
		elif Input.is_action_just_pressed('next'): ui.flip(1)
		else: _direction(direction,dt)
		return
	hammer_left = maxf(0,hammer_left-dt)
	if not Input.is_action_pressed('accept') and not Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT): hammer_target = null
	var orbit := int(Input.is_action_just_pressed('orbit_right'))-int(Input.is_action_just_pressed('orbit_left'))
	if orbit: camera.turn(orbit)
	if house.editing:
		_tick_damage(delta)
		if Input.is_action_pressed('kit'):
			camera.pan(direction,dt,house.lot_bounds)
			repeat_dir = Vector2i.ZERO
		else: _direction(direction,dt)
		for command in ['prev','next','turn','width','length','accept']:
			if Input.is_action_just_pressed(command):
				build_action(command)
				break
	else:
		if Input.is_action_just_pressed('kit'):
			ui.open('pack',pack.current)
			return
		if Input.is_action_just_pressed('prev'): switch_tool(-1)
		if Input.is_action_just_pressed('next'): switch_tool(1)
		work_left = maxf(0,work_left-dt)
		var moving := _walk(direction,dt)
		if region: world.shops.animate_doors(player,dt,sounds)
		_tick_outdoors(delta)
		_pose(moving)
		if house.quick:
			if direction != Vector2.ZERO: _quick_preview()
			for command in ['turn','width','length','accept']:
				if Input.is_action_just_pressed(command):
					build_action(command)
					break
		elif Input.is_action_just_pressed('accept') or (chopping >= 0 and chopping == resource_id and work_left == 0): interact()
	if hammer_target:
		if not house.demolishing or not (house.quick or house.editing) or house.removal != hammer_target or house.reason:
			hammer_target = null
		elif hammer_left == 0: build_action('accept')
	camera.aim(self)
