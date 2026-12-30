extends SceneTree

var town
var building

func _initialize(): call_deferred('run')

func tap(code: Key):
	var event = InputEventKey.new()
	event.keycode = code
	event.pressed = true
	root.push_input(event,true)
	event.pressed = false
	root.push_input(event,true)

func walk_axis(axis: JoyAxis,distance: float):
	if absf(distance) < .0001: return
	var motion = InputEventJoypadMotion.new()
	motion.axis = axis
	motion.axis_value = signf(distance)
	root.push_input(motion,true)
	town.step(absf(distance)/town.move_speed())
	motion.axis_value = 0
	root.push_input(motion,true)

func go(x: float,z: float):
	var goal = building.street_point(Vector2(x,z))
	walk_axis(JOY_AXIS_LEFT_X,goal.x-town.player.x)
	walk_axis(JOY_AXIS_LEFT_Y,goal.y-town.player.y)
	town.step(0)
	assert(town.player.distance_to(goal)<.001,'blocked at %s toward %s' % [town.player,goal])

func visit_floor(x,z,level):
	var home = town.world.shops.active
	assert(not home.ramp and home.storey == level)
	for side in [-1,1]:
		assert(home.blocked(Vector2(x+side*1.9,z+1.5)))
		go(x+side*3.25,z)
		var number = (level+1)*100+(1 if side < 0 else 2)
		assert(('%d 室' % number) in town.hud.mission.text)
		assert(not home.ramp and home.storey == level)
		go(x-.6,z)
		assert('公共楼梯' in town.hud.mission.text)

func residence(home):
	var lot = home.address
	var x = lot.center.x
	var z = lot.center.y
	var top = lot.floors-1
	var hall = x-.6
	go(hall,building.local_point(town.player).y)
	go(hall,z+1)
	for level in lot.floors:
		if lot.kind == 'flat': visit_floor(x,z+1,level)
		if level == top: break
		go(x+.5,z+1)
		go(x+.5,z-1)
		assert(home.ramp and home.storey == level)
		go(x+.5,z-2.5)
		assert(not home.ramp and home.storey == level+1)
		go(hall,z-2.5)
		go(hall,z+1)
	if lot.title == '朝日1栋1单元':
		go(x-3.25,z+1)
		var journal = preload('res://core/save/journal.gd').new('')
		journal.restore(town,bytes_to_var(var_to_bytes(journal.capture(town))))
		town.step(0)
		assert('601 室' in town.hud.mission.text)
		var next = '樱庭2栋1单元'
		town.minimap.guide(next,town.minimap.doors[next])
		town.minimap.advance(240)
		town.step(0)
		assert(town.minimap.status == '已到达'+next and town.world.shops.active.address.title == next,town.minimap.status)
		assert(town.world.shops.active.storey == 0)
		town.minimap.guide('标记点',town.minimap.Plan.CENTERS[4])
		town.minimap.advance(60)
		town.step(0)
		assert(not town.world.shops.active and town.shower.visible)
		return
	for j in top:
		go(hall,z-2.5)
		go(x+.5,z-2.5)
		go(x+.5,z+1)
		assert(not home.ramp and home.storey == top-j-1)
		go(hall,z+1)
	go(x,z+1)
	go(x,z+5.4)
	assert(not town.world.shops.active and town.shower.visible)

func settle_camera():
	if town.entry_time >= 0: town.finish_entry()
	for frame in 40: town.camera.update_camera(town,.05)

func graphics():
	var q = town.quality
	q.path = 'user://graphics-test-%d.cfg' % OS.get_process_id()
	for level in [0,2,1]:
		q.select(town,level)
		var saved = preload('res://core/settings/quality.gd').new()
		saved.path = q.path
		saved.load_preferences()
		assert(saved.level == level)
		assert(town.viewport.msaa_3d == [Viewport.MSAA_DISABLED,Viewport.MSAA_4X,Viewport.MSAA_8X][level])
		assert(town.viewport.scaling_3d_scale == (.75 if level == 0 else 1.0))
		assert(town.sun.directional_shadow_max_distance == [28.,48.,64.][level])
		assert(town.world.shops.mirror.size == q.MIRRORS[level])
	DirAccess.remove_absolute(q.path)

func weather_preview():
	var day = town.today()
	var forecast = town.weather(day)
	var density = 0
	for kind in ['晴','多云','阴','雾','小雨','雨','大雨','雷雨','雪','大雪','恢复自动天气']:
		tap(KEY_F12)
		assert(town.commands.visible and '天气调试' in str(town.commands.entries))
		while '天气调试' not in town.commands.entries[town.commands.index]: tap(KEY_DOWN)
		tap(KEY_ENTER)
		assert(town.commands.visible and kind in town.commands.entries)
		while town.commands.entries[town.commands.index] != kind: tap(KEY_DOWN)
		tap(KEY_ENTER)
		town.step(0)
		var rain = kind in ['小雨','雨','大雨','雷雨']
		var snow = kind in ['雪','大雪']
		assert(not town.commands.visible and not town.night_rain)
		assert(town.shower.visible == (rain or snow))
		assert(town.world.shops.glazing.get_shader_parameter('raining') == rain)
		assert(town.world.shops.road.get_shader_parameter('raining') == rain)
		assert((town.world.sight.get_shader_parameter('snow_cover') > 0) == snow)
		if rain:
			assert(town.shower.multimesh.visible_instance_count > density)
			density = town.shower.multimesh.visible_instance_count
		if kind != '恢复自动天气': assert(town.hud.clock.text.contains('调试·'+kind))
	assert(town.climate.sky == '晴' and not town.hud.clock.text.contains('调试'))
	assert(town.today() == day and town.weather(day) == forecast)
	tap(KEY_R)
	town.step(0)
	assert(town.night_rain and town.shower.visible)

func run():
	var start = preload('res://town.tscn').instantiate()
	start.journal = preload('res://core/save/journal.gd').new('user://shops-%d-%d-' % [OS.get_process_id(),Time.get_ticks_usec()])
	start.wild = preload('res://wild_world.gd').new()
	root.add_child(start)
	current_scene = start
	start.set_process(false)
	start.set_physics_process(false)
	assert(start.commands.visible and '春日手帐' in start.commands.heading.text)
	for title in start.commands.entries:
		if '雨夜漫步' in title: break
		tap(KEY_DOWN)
	assert(start.commands.index < start.commands.entries.size() and '雨夜漫步' in start.commands.entries[start.commands.index])
	var setting = preload('res://main/development.gd').SETTING
	var previous = ProjectSettings.get_setting(setting)
	ProjectSettings.set_setting(setting,true)
	tap(KEY_ENTER)
	await scene_changed
	ProjectSettings.set_setting(setting,previous)
	await process_frame
	town = current_scene
	town.set_process(false)
	town.set_physics_process(false)
	assert(town.street_visit and town.night_rain and not town.persistence and not town.commands.visible)
	weather_preview()
	tap(KEY_TAB)
	assert(town.commands.visible and '系统设置' in town.commands.entries)
	town.commands.list.get_child(town.commands.entries.find('系统设置')).pressed.emit()
	assert('恢复晴天' in town.commands.entries)
	assert('画质设置' in town.commands.entries and '配乐' in str(town.commands.entries) and '天气调试' not in town.commands.entries)
	tap(KEY_R)
	assert(town.night_rain and town.commands.visible)
	tap(KEY_ESCAPE)
	tap(KEY_ESCAPE)
	tap(KEY_F4)
	assert(not town.hud.visible and town.street_closeup)
	tap(KEY_F2)
	assert(not town.hud.visible and not town.street_closeup)
	tap(KEY_F2)
	assert(town.hud.visible)
	graphics()
	var count = town.world.shops.homes.size()
	var floors = 0
	var households = 0
	var villas = 0
	var unique = {}
	for i in count:
		building = town.world.shops.homes[i]
		var lot = building.address
		floors += lot.floors
		assert(not unique.has(lot.title),lot.title)
		unique[lot.title] = true
		if lot.kind == 'flat': households += lot.floors*2
		if lot.kind == 'villa': villas += 1
		if lot.section:
			town.player = lot.center+lot.facing*(lot.footprint.y*.5+.8)
			town.step(0)
		var x = building.lot_bounds.get_center().x
		var dz = building.lot_bounds.end.y+3.5
		var mode = [0,KEY_F2,KEY_F4][i%3]
		var label = lot.title
		tap(KEY_M)
		assert(town.atlas.visible)
		var district = town.minimap.zone(building.lot_bounds.get_center())
		for page in town.atlas.tabs.size():
			if town.minimap.district == district: break
			tap(KEY_PERIOD)
		assert(town.minimap.district == district and label in town.atlas.labels)
		for row in town.atlas.labels.size():
			if town.atlas.labels[town.atlas.selected] == label: break
			tap(KEY_RIGHT)
		assert(town.atlas.labels[town.atlas.selected] == label)
		tap(KEY_ENTER)
		assert(not town.atlas.visible)
		if mode: tap(mode)
		settle_camera()
		var outside = town.camera.rotation
		var distance = town.camera.camera_distance
		assert(town.minimap.route)
		town.minimap.advance(60)
		town.step(0)
		var home = town.world.shops.active
		assert(home == building,'%s: %s at %s' % [label,town.minimap.status,town.player])
		settle_camera()
		assert(town.camera.rotation.is_equal_approx(outside))
		assert(is_equal_approx(town.camera.camera_distance,minf(distance,town.camera.shop_distance)))
		assert(not town.actors[0].material_override.next_pass)
		assert(town.camera.is_position_in_frustum(town.feet[0]))
		if mode: tap(mode)
		assert(home and home.lot_bounds.get_center().x == x and not town.shower.visible)
		assert(home.blocked(Vector2(x-1.75,dz-3.875)))
		if lot.kind != 'shop':
			residence(home)
			continue
		if i < 6: assert(home.blocked(Vector2(x-1.3,-6.2)))
		go(x,building.local_point(town.player).y)
		go(x,dz-6.85)
		var top = lot.floors-1
		for floor_index in top:
			go(x+1,dz-6.85)
			go(x+1,dz-8.6)
			assert(home.ramp and is_equal_approx(home.ground,1.35+floor_index*2))
			if i == 2:
				var journal = preload('res://core/save/journal.gd').new('')
				journal.restore(town,bytes_to_var(var_to_bytes(journal.capture(town))))
				home = town.world.shops.active
				building = home
				assert(home.ramp and is_equal_approx(home.ground,1.35+floor_index*2))
			go(x+1,dz-10)
			assert(home.storey == floor_index+1 and home.ground == 2.25+floor_index*2)
			if floor_index+1 < top:
				go(x,dz-10)
				go(x,dz-6.85)
		if i == 4:
			town.minimap.guide('标记点',Vector2(x,0))
			assert(town.minimap.route and home.storey == top)
			town.minimap.advance(15)
			town.step(0)
			assert(town.player.distance_to(Vector2(x,0)) < .5 and not town.world.shops.active and town.shower.visible)
			continue
		for j in top:
			go(x+1,dz-6.85)
			assert(home.storey == top-j-1)
			go(x,dz-6.85)
			if home.storey:
				go(x,dz-10)
				go(x+1,dz-10)
		if mode: tap(mode)
		settle_camera()
		go(x,dz-3.1)
		settle_camera()
		assert(town.camera.rotation.is_equal_approx(outside) and is_equal_approx(town.camera.camera_distance,distance))
		if mode: tap(mode)
		assert(not town.world.shops.active and town.shower.visible and town.feet[0].y < .1)
	tap(KEY_R)
	town.step(0)
	assert(not town.night_rain and not town.shower.visible and not town.world.shops.glazing.get_shader_parameter('raining'))
	var bindings = InputMap.action_get_events(&'toggle_weather')
	var weather = InputEventKey.new()
	weather.keycode = KEY_P
	InputMap.action_erase_events(&'toggle_weather')
	InputMap.action_add_event(&'toggle_weather',weather)
	tap(KEY_R)
	assert(not town.night_rain)
	tap(KEY_P)
	town.step(0)
	assert(town.night_rain and town.shower.visible and town.controls.hint(KEY_R) == 'P  恢复晴天')
	InputMap.action_erase_events(&'toggle_weather')
	for event in bindings: InputMap.action_add_event(&'toggle_weather',event)
	town.free()
	await process_frame
	await create_timer(.35).timeout
	print('Shops: %d walk-ins, %d floors, %d flat doors, %d villas, atlas routes, round trips, stair save, weather, cameras OK' % [count,floors,households,villas])
	quit()
