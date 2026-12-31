extends SceneTree

func _initialize(): run.call_deferred()

func click_plot(town,index: int):
	var point = town.farm.point(index)
	var event = InputEventMouseButton.new()
	event.position = town.camera.unproject_position(Vector3(point.x,0,point.y))
	event.button_index = MOUSE_BUTTON_LEFT
	event.pressed = true
	town._unhandled_input(event)

func blocked_action(town,required: String):
	var selected = town.bag.selected
	town.key(KEY_F)
	assert(town.controls.reason.contains(required) and town.controls.primary == town.controls.reason)
	assert(not town.controls.support.contains('空格') and KEY_F not in town.controls.titles)
	assert(not town.session.pending.is_valid() and not town.pack.visible and town.bag.selected == selected)

func run():
	var town = preload('res://tests/fixture.gd').new()
	town.persistence = false
	root.add_child(town)
	town.set_process(false)
	town.set_physics_process(false)
	var bag = town.bag
	var farm = town.farm
	town.player = farm.point(18)
	town.key(KEY_3)
	blocked_action(town,'锄头')
	assert(town.controls.support.contains('左右选格 · 上下翻页') and town.controls.support.contains('Shift + 方向键选地'))
	assert(JOY_BUTTON_DPAD_UP not in town.controls.buttons and KEY_C not in town.controls.titles)
	town.pad.set_active(true)
	town.pad_button(JOY_BUTTON_A)
	assert(town.controls.support.contains('LT + 方向键选地'))
	assert(not town.session.pending.is_valid() and not town.pack.visible and bag.selected == bag.RADISH_SEED)
	town.pad.set_active(false)
	town.step(.6)
	assert(not farm.plots[18].tilled and bag.items[bag.HOE] == bag.USES)
	town.key(KEY_1)
	town.pad.working = true
	town.key(KEY_F)
	town.step(.38)
	assert(farm.plots[18].tilled and bag.items[bag.HOE] == bag.USES-1)
	town.pad.stick = Vector2.RIGHT
	town.step(.24)
	assert(town.session.pending.is_valid() and not farm.plots[19].tilled)
	town.key(KEY_ESCAPE)
	town.pad.stick = Vector2.ZERO
	town.pad.working = false
	town.step(1)
	assert(not farm.plots[19].tilled and bag.items[bag.HOE] == bag.USES-1)
	town.player = farm.point(18)
	blocked_action(town,'种子')
	town.key(KEY_3)
	town.key(KEY_F)
	town.step(.25)
	town.key(KEY_ESCAPE)
	assert(not farm.plots[18].crop and bag.items[bag.RADISH_SEED] == 8)
	town.key(KEY_F)
	town.step(.4)
	town.step(2)
	assert(farm.plots[18].crop and bag.items[bag.RADISH_SEED] == 7)
	blocked_action(town,'水壶')
	click_plot(town,18)
	assert(farm.has_selection(town.player) and not town.session.pending.is_valid() and not town.pack.visible)
	assert(farm.plots[18].watered != farm.day and bag.selected == bag.RADISH_SEED)
	town.key(KEY_2)
	click_plot(town,18)
	town.step(.6)
	assert(farm.plots[18].watered == farm.day and bag.items[bag.CAN] == bag.USES-1)
	town.player = farm.point(2)
	blocked_action(town,'采收篮')
	assert(farm.plots[2].crop.ripe)
	town.key(KEY_8)
	town.key(KEY_F)
	town.step(.6)
	assert(not farm.plots[2].crop and bag.items[bag.BASKET] == bag.USES-1)
	town.player = town.supplies.POINTS[0]
	town.key(KEY_F)
	town.step(.6)
	assert(bag.selected == bag.AXE and bag.items[bag.AXE] == bag.USES-1)
	town.key(KEY_F)
	assert(town.commands.visible and town.commands.index == 0)
	town.key(KEY_ENTER)
	assert(not town.commands.visible and not town.session.pending.is_valid())
	assert(not town.passable(town.player,town.player+Vector2.RIGHT,town.cabin))
	town.key(KEY_F)
	town.key(KEY_DOWN)
	town.key(KEY_ENTER)
	town.key(KEY_ESCAPE)
	town.step(.6)
	assert(town.supplies.root_nearby(town.player) == 0 and bag.items[bag.AXE] == bag.USES-1)
	town.key(KEY_F)
	town.key(KEY_DOWN)
	town.key(KEY_ENTER)
	town.step(.6)
	assert(town.passable(town.player,town.player+Vector2.RIGHT,town.cabin))
	assert(town.supplies.root_nearby(town.player) == -1 and bag.items[bag.AXE] == bag.USES-2)
	town.key(KEY_TAB)
	var story = town.story
	town.player = story.nao()+Vector2.RIGHT
	town.pad.stick = Vector2.RIGHT
	town.walk(Vector2.RIGHT,.01,true)
	var stop = town.player
	town.key(KEY_F)
	town.key(KEY_F)
	town.step(.06)
	assert(not story.text and town.player == stop and not town.gait)
	town.key(KEY_ESCAPE)
	town.pad.stick = Vector2.ZERO
	town.step(.5)
	assert(not story.text and not town.session.partner)
	town.face(Vector2.RIGHT)
	town.key(KEY_F)
	town.key(KEY_TAB)
	town.step(.5)
	assert(not story.text and not town.mystery)
	town.key(KEY_TAB)
	town.key(KEY_F)
	town.step(.15)
	assert(story.choice and town.player == stop)
	assert(town.hud.action.text.contains('空格  认出钥匙') and town.hud.action.text.contains('Enter  追问传闻'))
	for quarter in 4:
		var hero = [2,1,2,0][quarter]
		var partner = [2,0,2,1][quarter]
		assert(town.actors[0].texture == town.artists[0].frame(hero,0,''))
		assert(town.actors[1].texture == town.artists[1].frame(partner,0,''))
		assert(town.actors[0].flip_h == (quarter == 0) and town.actors[1].flip_h == (quarter == 2))
		town.key(KEY_E)
		for i in 20: town.step(.05)
	town.key(KEY_1)
	assert(story.state == 'search' and town.session.target == '奈绪')
	town.key(KEY_F)
	town.pad.stick = Vector2.RIGHT
	town.step(.05)
	assert(town.player.x > stop.x and town.session.partner == 1)
	town.pad.stick = Vector2.ZERO
	town.step(.4)
	assert(town.actors[1].texture == town.artists[1].frame(0,0,''))
	town.player = Vector2(4.46,-1.85)
	town.step(0)
	assert(town.hud.action.text.contains('调查钢琴'))
	town.key(KEY_F)
	town.step(.2)
	assert(story.state == 'found' and story.clues.size() == 2)
	assert(town.actors[0].texture == town.artists[0].frame(2,2,'inspect'))
	town.key(KEY_F)
	town.step(.15)
	assert(not story.text and town.actors[0].texture == town.artists[0].frame(2,0,''))
	town.free()
	await process_frame
	await create_timer(.35).timeout
	print('Interaction checks passed')
	quit()
