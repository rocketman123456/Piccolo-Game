extends SceneTree

var town

func _initialize(): run.call_deferred()

func press(code):
	var event = InputEventKey.new()
	event.keycode = code
	event.pressed = true
	town.key(preload('res://core/input/input_router.gd').command(town,event))

func visit(label):
	var map = town.minimap
	var goal = map.doors.get(label,Vector2.ZERO)
	if not goal: goal = town.story.point(label)
	map.guide(label,goal)
	map.advance(240)
	town.step(0)
	assert(map.status == '已到达'+label,'%s %s %s' % [label,map.status,town.player])
	assert(not map.overview and map.street_frame.get_center().is_equal_approx(town.player))
	assert(map.player_pin.position == map.CENTER)
	for section in range(1,map.Plan.CENTERS.size()):
		if section != map.district: assert(not map.street_frame.has_point(map.Plan.CENTERS[section]))

func run():
	town = preload('res://estate_visit.tscn').instantiate()
	root.add_child(town)
	town.set_process(false)
	town.set_physics_process(false)
	town.step(0)
	var s = town.story
	assert(not town.persistence and town.night_rain)
	assert(town.camera.camera_distance > 30 and town.hud.modulate.a == 0)
	assert(town.world.shops.mirror.render_target_update_mode == SubViewport.UPDATE_ALWAYS)
	town.present(4.5)
	assert(town.camera.angle > 0 and town.camera.camera_distance > town.camera.base_distance)
	assert(town.world.shops.glazing.get_shader_parameter('entry_time') == 4.5)
	town.present(3.0)
	assert(town.hud.modulate.a == 1 and town.camera.camera_distance == town.camera.base_distance)
	assert(town.camera.angle == 0 and town.world.sight.get_shader_parameter('entry_time') < 0)
	town.quarter = 3
	town.start_entry()
	town.present(1.0)
	assert(absf(angle_difference(3*PI/2,town.camera.angle)) < .2)
	var stick = InputEventJoypadMotion.new()
	stick.axis = JOY_AXIS_LEFT_X
	stick.axis_value = .8
	root.push_input(stick,true)
	stick.axis_value = 0
	root.push_input(stick,true)
	town.step(0)
	assert(town.entry_time < 0 and town.hud.modulate.a == 1)
	assert(is_equal_approx(town.camera.angle,3*PI/2))
	assert(town.camera.focus.is_equal_approx(town.feet[0]+Vector3.UP*town.camera.headroom))
	town.quarter = 0
	town.start_entry()
	town.present(1.0)
	press(KEY_R)
	town.step(0)
	assert(not town.night_rain and town.entry_time < 0)
	assert(town.world.shops.mirror.render_target_update_mode == SubViewport.UPDATE_DISABLED)
	# Walk behind the south-facing apartment row, crossing a streaming boundary.
	var start = town.player
	var shops = town.world.shops
	var framing = town.camera.transform
	town.travel.go(3)
	assert(town.entry_time == 0 and shops.glazing.get_shader_parameter('entry_origin') == town.player)
	town.present(2.0)
	town.travel.go(1)
	assert(town.entry_time == 0 and town.world.sight.get_shader_parameter('entry_origin') == town.player)
	town.finish_entry()
	assert(town.camera.basis.is_equal_approx(framing.basis))
	assert(is_equal_approx(town.camera.position.distance_to(town.camera.focus),town.camera.base_distance))
	town.travel.go(2)
	town.present(town.ENTRY_DURATION)
	assert(town.camera.transform.is_equal_approx(framing))
	var block = shops.parcel_at(Vector2(64,-18))
	var map = town.minimap
	var previous = INF
	for x in [63.8,64.0,64.2]:
		town.player = Vector2(x,-24)
		town.camera.reset_focus()
		town.step(0)
		assert(not shops.active and shops.layers[block][-1].is_visible_in_tree())
		assert(shops.glazing.get_shader_parameter('player_screen') == town.world.sight.get_shader_parameter('player_screen'))
		assert(map.pixel(town.player).is_equal_approx(map.CENTER))
		var anchor = map.pixel(Vector2(64,-18))
		assert(anchor.x < previous and map.window.get_rect().has_point(anchor))
		previous = anchor.x
	town.player = start
	town.camera.reset_focus()
	town.step(0)
	press(KEY_M)
	town.atlas.toggle_overview()
	assert(town.atlas.overview)
	for center in map.Plan.CENTERS: assert(map.street_frame.has_point(center))
	town.atlas.toggle_overview()
	for section in [2,3,4,5,0,1]:
		press(KEY_TAB)
		assert(town.minimap.district == section and town.atlas.visible)
	press(KEY_M)
	assert(not town.atlas.visible)
	press(KEY_J)
	assert(s.calendar)
	press(KEY_J)
	assert(not s.calendar)
	press(KEY_R)
	assert(town.night_rain)
	press(KEY_R)
	assert(not town.night_rain)
	var e = s.errands
	for label in ['团地篮球场','邻里菜圃','锦鲤桥','章鱼烧摊','自动贩卖机']:
		visit(label)
		assert(s.target(town.player) == label)
	var bridge = s.Parks.BRIDGE.get_center()
	assert(not town.passable(bridge-Vector2(2,0),town.player,town.cabin) and town.passable(bridge,town.player,town.cabin))
	for section in range(1,5):
		var center = s.Plan.CENTERS[section]
		var gates = s.Plan.gates(section)
		assert(gates.size() == 6)
		for gate in gates.values():
			var normal = Vector2.RIGHT if absf(gate.x-center.x) == s.Plan.HALF else Vector2.DOWN
			for j in range(-8,9): assert(town.passable(gate+normal*j*.25,gate,town.cabin))
			assert(not town.passable(gate+normal.orthogonal()*4,gate,town.cabin))
	for profile in s.neighbors.profiles:
		for p in profile.route: assert(town.passable(p,p,town.cabin),profile.title)
	for i in 3:
		var who = ['麦子','茂叔','美晴'][i]
		visit(['麦穗面包房','青空果蔬店','白鸥洗衣房'][i])
		visit(who)
		assert(s.target(town.player) == who)
		press(KEY_F)
		town.step(.4)
		assert(town.commands.visible and who in town.commands.heading.text)
		town.key(KEY_ENTER)
		assert(e.OFFERS[who][0] in e.bought)
		town.key(KEY_ESCAPE)
	visit('团地路标')
	visit('千代婆婆')
	assert(e.cash == 200 and '200' in e.trade('千代婆婆'))
	e.trade('千代婆婆')
	e.trade('麦子')
	assert(e.cash == 400)
	var snapshot = s.snapshot()
	for i in 4: press(KEY_T)
	assert(e.cash == 700 and not e.bought and not e.delivered)
	s.restore(snapshot)
	assert(e.cash == 400 and e.delivered)
	town.free()
	await process_frame
	await create_timer(.35).timeout
	print('Estate: district tabs, bridge, facilities, 3 counters, delivery, daily reset and save restore OK')
	quit()
