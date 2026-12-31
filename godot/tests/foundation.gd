extends SceneTree

const Main = preload('res://foundation/main.tscn')
const Pack = preload('res://foundation/pack.gd')
const House = preload('res://foundation/house.gd')
const Format = preload('res://core/save/format.gd')
const BENCH = Vector2(-1.9,.45)
const STOVE = Vector2(-3.25,.45)
var prefix := 'user://foundation-test-%d-%d' % [OS.get_process_id(),Time.get_ticks_usec()]
var game
var ui

# Godot only unwinds the current function on an assertion failure.
class Failures extends Logger:
	var failed := false
	func _log_error(_function: String,_file: String,_line: int,_code: String,_rationale: String,_editor_notify: bool,kind: int,_traces: Array[ScriptBacktrace]):
		if kind != Logger.ERROR_TYPE_WARNING: failed = true

var failures := Failures.new()

func _initialize():
	OS.add_logger(failures)
	_run.call_deferred()

func _boot():
	game = Main.instantiate()
	game.saves.path = prefix+'.sav'
	game.preferences = prefix+'.cfg'
	root.add_child(game)
	ui = game.ui

func _finish(code: int):
	if is_instance_valid(game): game.free()
	for suffix in ['.sav','.sav.bak','.sav.tmp','.cfg']:
		var path = prefix+suffix
		if FileAccess.file_exists(path): DirAccess.remove_absolute(path)
	quit(code)

func _run():
	create_timer(30).timeout.connect(_finish.bind(1))
	_boot()
	await process_frame
	assert(ui.page == 'start' and ui.buttons[0].text == '新游戏' and not ui.hud.visible)
	_layout(ui.paper)
	await _tap(KEY_TAB)
	assert(ui.page == 'start' and game.camera.entry_time < 0)
	await _tap(KEY_F)
	assert(ui.arrival.visible and not ui.page and game.camera.entry_time >= 0)
	await _tap(JOY_BUTTON_A,true)
	assert(not ui.arrival.visible and game.garden.piles.has(game.Mountain.LOOSE[0]) and game.camera.entry_time < 0)
	_daily_piles()
	await _start_and_controls()
	await _construction_camera()
	await _tools_and_building()
	await _farming_and_cooking()
	await _pages()
	_maps()
	_persistence()
	_full_pack()
	_toolbar()
	_plant_and_rest()
	await _quick_build()
	await _debug_menu()
	_build_previews()
	_tower()
	_structure()
	_free_build()
	preload('res://tests/cabin.gd').new().run()
	preload('res://tests/construction.gd').new().run()
	if not failures.failed:
		print('FOUNDATION PASS: playthrough, controls, layout, maps, saves, capacity, stairs; toolbar, sowing, cabin, construction')
	_finish(int(failures.failed))

func _send(event: InputEvent):
	Input.parse_input_event(event)
	Input.flush_buffered_events()

func _tap(code: int,pad := false):
	for down in [true,false]:
		var event
		if pad:
			event = InputEventJoypadButton.new()
			event.button_index = code
		else:
			event = InputEventKey.new()
			event.keycode = code
			event.shift_pressed = code == KEY_SHIFT and down
		event.pressed = down
		_send(event)
		await process_frame

func _axis(axis: int,value: float):
	var event := InputEventJoypadMotion.new()
	event.axis = axis
	event.axis_value = value
	_send(event)

func _click(id):
	var i = ui.items.find(id)
	assert(i >= 0,'Missing %s on %s' % [id,ui.page])
	ui.buttons[i].pressed.emit()

func _at(p: Vector2):
	game.player = p
	game._sync_player()

func _gather(i: int):
	_at(game.world.point(i))
	assert(game.resource_id == i,'Pickup not accessible: %d' % i)
	game.interact()
	assert(not game.world.nodes[i].visible and game.resource_id != i)

func _layout(parent: Control):
	var shown: Array[Control] = []
	assert(Rect2(0,0,1280,720).encloses(parent.get_global_rect()))
	for child in parent.get_children():
		if not child is Control or not child.visible: continue
		var rect = child.get_global_rect()
		assert(parent.get_global_rect().encloses(rect),'Off page: %s %s' % [child.name,rect])
		for other in shown:
			assert(not rect.intersects(other.get_global_rect()),'%s: %s %s overlaps %s %s' % [ui.page,child.name,rect,other.name,other.get_global_rect()])
		shown.append(child)

func _exploration_view():
	var outline = game.actor.material_override.next_pass
	assert(outline and outline.get_shader_parameter('pigment') == game.actor.texture)
	assert(game.world.sight.get_shader_parameter('player_screen') == Vector4.ZERO)
	assert(game.camera.grade.get_shader_parameter('player_screen') == Vector4.ZERO)
	if game.world.shops: assert(game.world.shops.glazing.get_shader_parameter('player_screen') == Vector4.ZERO)
	else: assert(game.world.wood_sight.get_shader_parameter('player_screen').w > 0)

func _daily_piles():
	var farm = game.Garden.new()
	var twigs := {}
	var stones := {}
	for day in range(1,65):
		farm.day = day
		farm.piles.clear()
		farm.scatter(game.house,day == 1)
		var a = farm.piles.values().count('twig')
		var b = farm.piles.values().count('stone')
		assert(a >= 6 and a <= 8 and b >= 4 and b <= 6)
		twigs[a] = true
		stones[b] = true
		assert(not farm.rehome(game.house))
	assert(twigs.size() > 1 and stones.size() > 1)
	for day in 70:
		farm.day += 1
		farm.scatter(game.house)
	var full = farm.piles.size()
	farm.scatter(game.house)
	assert(full > 400 and full == farm.piles.size())
	for p in farm.piles: assert(farm.can_scatter(p,game.house))

func _plant_and_rest():
	game.new_game()
	game.camera.advance_entry(game,10)
	var farm = game.garden
	var pack = game.pack
	assert(not pack.exchange({},{'tree_seed':2}))
	pack.swap(pack.slots.find('tree_seed'),0)
	game.equip_slot(0)
	game.interact()
	assert(not game.till_at.is_finite() and pack.count('tree_seed') == 2)
	var tree := Vector2(9.5,9.5)
	game.heading = Vector2.DOWN
	_at(tree-Vector2.DOWN*1.4)
	assert(game.till_at == tree and farm.preview == tree and ui.hint.text.contains('种下'))
	farm.piles[tree] = 'stone'
	var count = farm.piles.size()
	game.interact()
	assert(farm.forest[tree] == 1 and game.world.blocked(tree) and not game.world.blocked(game.player))
	assert(not farm.piles.has(tree) and farm.piles.size() == count)
	game.interact()
	assert(pack.count('tree_seed') == 1)
	game.equip_slot(1)
	for i in game.world.loose_count: _gather(i)
	game.travel(1)
	game.travel(0)
	assert(farm.piles.is_empty() and not game.world.loose_count)
	farm.forest_rng.seed = 1996
	var control = game.Garden.new()
	control.forest[tree] = 1
	control.forest_rng.seed = 1996
	for days in [3,1,7]:
		ui.open('journal')
		_click('rest')
		_layout(ui.paper)
		_click(days)
		for i in days:
			control.rest()
			control.grow_forest(game.house)
			control.rehome(game.house)
			control.scatter(game.house)
		assert(farm.day == control.day and farm.piles == control.piles and farm.forest == control.forest)
		assert(farm.forest[tree] == mini(5,farm.day))
	assert(game.world.loose_count > 100)
	var removed = game.world.point(70)
	_gather(70)
	var saved = farm.piles.duplicate()
	assert(not saved.has(removed) and saved.has(game.world.point(6)))
	game.save_game()
	game.free()
	_boot()
	assert(game.garden.piles == saved and game.garden.forest[tree] == 5 and game.pack.count('tree_seed') == 1)
	_click('begin')
	ui.arrival.pressed.emit()

func _start_and_controls():
	assert(game.region == 0 and game.resource_id == 0 and game.garden.plots.size() == 30)
	assert(game.pack.slots.all(func(id): return id == '') and game.crafting.books == ['start'])
	assert(game.materials() == ['remove'] and game.crafting.recipes('bench').is_empty())
	for id in game.Controls.KEYS:
		var key := false
		var pad := false
		for event in InputMap.action_get_events(id):
			key = key or event is InputEventKey
			pad = pad or event is InputEventJoypadButton or event is InputEventJoypadMotion
		assert(key and pad,id)
	assert(ui.toolbar.size() == 6)
	_exploration_view()
	for step in [1,-2,-1,0]:
		var before_turn = game.camera.yaw
		await _tap(KEY_E)
		assert(is_equal_approx(game.camera.angle,step*PI*.5))
		game.camera.advance_turn(.1)
		game.camera.aim(game)
		var turned := angle_difference(before_turn,game.camera.rotation.y)
		assert(turned > 0 and turned < PI*.5)
		game.camera.advance_turn(.4)
		game.camera.aim(game)
		assert(is_zero_approx(angle_difference(game.camera.rotation.y,game.camera.angle)))
		_exploration_view()
	_layout(ui.hud)
	await _tap(KEY_TAB)
	assert(ui.page == 'journal' and not ui.pad)
	await _tap(KEY_B)
	assert(ui.page == 'journal')
	await _tap(KEY_Q)
	assert(is_zero_approx(game.camera.angle))
	assert('debug' in ui.items)
	await _tap(KEY_F)
	assert(ui.page == 'pack' and game.garden.piles.has(game.Mountain.LOOSE[0]))
	await _tap(KEY_TAB)
	assert(ui.page == 'pack')
	await _tap(KEY_ESCAPE)
	assert(ui.page == 'journal')
	await _tap(KEY_ESCAPE)
	assert(not ui.page and ui.hud.visible)
	await _tap(KEY_ESCAPE)
	assert(ui.page == 'settings')
	await _tap(KEY_TAB)
	assert(ui.page == 'settings')
	await _tap(KEY_B)
	assert(ui.page == 'settings')
	await _tap(KEY_A)
	assert(game.quality.level == 0 and game.camera.viewport.scaling_3d_scale == .75)
	await _tap(JOY_BUTTON_START,true)
	assert(not ui.page and ui.pad)
	await _tap(JOY_BUTTON_BACK,true)
	assert(ui.page == 'journal')
	_axis(JOY_AXIS_LEFT_X,1)
	await process_frame
	_axis(JOY_AXIS_LEFT_X,0)
	await process_frame
	assert(ui.cursor == 1)
	await _tap(JOY_BUTTON_A,true)
	assert(ui.page == 'books' and ui.detail.text.contains('已获得') and ui.outputs == ['bench'])
	assert(ui.products.visible and ui.buttons[0].position.y == ui.buttons[1].position.y)
	ui.navigate(Vector2i.DOWN)
	assert(ui.detail.text.contains('未获得') and ui.outputs.has('stairs'))
	_click('work')
	assert(ui.detail.text.contains('未获得') and ui.detail.text.contains('摆好') and ui.outputs.has('hoe'))
	assert(not game.crafting.recipes('bench') and game.crafting.craft(game.pack,'bench','hoe') == '尚未获得制造书')
	await process_frame
	_layout(ui.paper)
	ui.confirm.pressed.emit()
	_click('pack')
	await process_frame
	_layout(ui.paper)
	assert(ui.buttons[5].position.y == ui.buttons[0].position.y and ui.buttons[6].position.y > ui.buttons[5].position.y)
	assert(ui.buttons[29].visible and ui.buttons[29].position.y > ui.buttons[23].position.y)
	await _tap(JOY_BUTTON_B,true)
	await _tap(KEY_TAB)
	assert(not ui.page and game.garden.piles.has(game.Mountain.LOOSE[0]))
	await _tap(KEY_F)
	assert(not game.garden.piles.has(game.Mountain.LOOSE[0]) and game.pack.count('twig') == 2)
	var before = game.player
	await _tap(KEY_S)
	assert(game.player.y > before.y)
	_gather(1)
	assert(game.crafting.craft(game.pack,'hand','bench') and not game.pack.count('stone'))
	assert(game.world.bounds.has_point(Vector2(13,10)) and not game.world.blocked(Vector2(13,10)))
	var stone_at = game.garden.piles.find_key('stone')
	var stone = game.world.points.find(stone_at)
	assert(game.world.resource(stone) == 'stone' and not game.world.required(stone))
	_gather(stone)
	assert(game.pack.count('stone') == 2 and not game.pack.exchange({'stone':2},{}))
	_at(game.Mountain.ENTRANCE)
	assert(ui.hint.text.contains('进入旧矿洞'))
	await _tap(KEY_F)
	assert(game.in_mine and ui.date.text.contains('旧矿洞') and not game.world.blocked(game.player))
	assert(ui.hint.text.contains('离开旧矿洞'))
	_gather(0)
	var layout = game.world.points.duplicate()
	_at(game.world.spawn)
	await _tap(JOY_BUTTON_A,true)
	assert(game.on_mountain and not game.world.points.has(stone_at))
	for i in 2: assert(not game.world.points.has(game.Mountain.LOOSE[i]))
	assert(game.pack.count('twig') == 4 and game.pack.count('stone') == 2)
	game.interact()
	assert(game.in_mine and not game.world.nodes[0].visible and game.world.points != layout)
	game.save_game()
	game.free()
	_boot()
	assert(game.in_mine and not game.world.nodes[0].visible and game.pack.count('stone') == 2)
	_click('begin')
	ui.arrival.pressed.emit()
	game.interact()
	assert(game.on_mountain)
	_at(game.Mountain.LOOSE[2])
	ui.journal_button.pressed.emit()
	_click('hand')
	assert(ui.items == ['bench'])
	await _tap(KEY_F)
	assert(not ui.page and game.house.editing and not game.house.reason,game.house.reason)
	assert(game.pack.count('bench') == 1 and not game.pack.count('twig') and not game.pack.count('stone'))
	assert('work' not in game.crafting.books and game.house.parts.size() == 6)

func _construction_camera():
	var h = game.house
	var camera = game.camera
	var p = game.player
	assert(not game.actor.visible and not game.actor.shadow.visible and not ui.toolbar[0].visible)
	assert(camera.grade.get_shader_parameter('editing'))
	var cut = game.world.sight.get_shader_parameter('player_screen')
	assert(cut.w > 0 and cut == game.house_layer.sight.get_shader_parameter('player_screen'))
	_layout(ui.hud)
	var initial = h.cursor
	assert(camera.build_focus.is_equal_approx(p) and is_equal_approx(camera.rotation.x,deg_to_rad(-34)))
	for i in 4: game._process(.1)
	assert(camera.position.distance_to(camera.last_center) > camera.lens*8.9)
	assert(Vector2(camera.last_center.x,camera.last_center.z).is_equal_approx(p))
	var origin = h.preview().bounds().position
	await _tap(KEY_A)
	assert(h.preview().bounds().position == origin+Vector2.LEFT*.25)
	await _tap(KEY_D)
	await _tap(JOY_BUTTON_Y,true)
	assert(h.turn == 1 and h.preview().rect.size == Vector2i(4,4))
	for i in 3: await _tap(KEY_R)
	assert(h.turn == 0)
	await _tap(JOY_BUTTON_RIGHT_SHOULDER,true)
	assert(h.demolishing)
	await _tap(KEY_Z)
	assert(h.chosen() == 'bench' and not h.demolishing)
	var focus = camera.build_focus
	Input.action_press('kit')
	_axis(JOY_AXIS_LEFT_Y,1)
	await process_frame
	var mid = camera.build_focus
	await process_frame
	assert(mid.y > focus.y and camera.build_focus.y > mid.y and h.cursor == initial)
	_axis(JOY_AXIS_LEFT_Y,0)
	Input.action_release('kit')
	_axis(JOY_AXIS_TRIGGER_RIGHT,1)
	for frame in 5:
		await process_frame
		assert(is_equal_approx(camera.angle,PI*.5) and game.player == p)
	_axis(JOY_AXIS_TRIGGER_RIGHT,0)
	assert(camera.yaw > 0 and camera.yaw <= PI*.5)
	camera.advance_turn(.4)
	camera.aim(game)
	await _tap(KEY_D)
	assert(h.cursor == initial+Vector2i.UP)
	await _tap(KEY_A)
	await _tap(KEY_Q)
	assert(is_zero_approx(camera.angle))
	await _tap(KEY_ESCAPE)
	assert(ui.page == 'settings' and h.editing)
	await _tap(KEY_ESCAPE)
	assert(not ui.page and h.editing and game.pack.count('bench') == 1)
	await _tap(KEY_TAB)
	assert(ui.page == 'site')
	_click('center')
	assert(camera.build_focus == h.focus_bounds().get_center())
	for i in 8: game.build_action('up')
	assert(h.level == 7 and h.reason)
	for i in 8: game.build_action('down')
	assert(h.level == 0 and not h.reason)
	game.move_cursor(House.PLATFORM+Vector2i(6,0))
	var ghost = game.ghost
	await _tap(JOY_BUTTON_A,true)
	assert(not game.pack.count('bench') and h.parts.size() == 7 and 'work' in game.crafting.books)
	await _tap(KEY_BACKSPACE)
	assert(game.actor.visible and game.actor.shadow.visible and not is_instance_valid(ghost))
	assert(not camera.grade.get_shader_parameter('editing') and game.player == p)
	_exploration_view()
	await _tap(KEY_B)
	assert(ui.page == 'pack')
	await _tap(JOY_BUTTON_BACK,true)
	assert(ui.page == 'pack')
	await _tap(KEY_ESCAPE)
	assert(not ui.page and ui.hud.visible)
	await _tap(KEY_ESCAPE)
	assert(ui.page == 'settings')
	await _tap(KEY_ESCAPE)
	assert(not ui.page and ui.hud.visible)

func _tools_and_building():
	var pack = game.pack
	for i in game.world.loose_count:
		if game.world.resource(i) == 'twig': _gather(i)
	assert(not pack.exchange({},{'twig':20-pack.count('twig')}))
	_at(game.Mountain.ENTRANCE)
	game.interact()
	for i in range(1,game.Mine.LOOSE): _gather(i)
	_at(game.world.spawn)
	game.interact()
	var stock = pack.snapshot().duplicate(true)
	game.craft('bench','hoe')
	assert(pack.snapshot() == stock and ui.notice.text.contains('靠近'))
	assert(game.crafting.craft(pack,'bench','stairs') and pack.snapshot() == stock)
	_at(BENCH)
	game.interact()
	assert(ui.page == 'bench' and 'board' in ui.items and 'stove' not in ui.items and 'door' not in ui.items)
	for tool in ['hoe','can','axe','pick']:
		_click(tool)
		assert(pack.count(tool) == 1 and pack.slots.find(tool) < 6)
	stock = pack.snapshot().duplicate(true)
	_click('hoe')
	assert(pack.snapshot() == stock)
	_click('board')
	assert(pack.count('board') == 4 and 'house' not in game.crafting.books)
	ui.close()
	ui.toolbar[0].pressed.emit()
	ui.open('pack')
	_click(0)
	_click(28)
	assert(not pack.held() and pack.slots[28] == 'hoe')
	ui.equip()
	assert(not pack.held() and ui.page == 'pack')
	for i in 6:
		game.switch_tool(1)
		assert(pack.held() and pack.held() != 'hoe')
	assert(game.garden.work(0,pack) and not game.garden.plots[0].tilled)
	pack.swap(pack.slots.find('twig'),0)
	assert(pack.slots[0] == 'twig')
	_click(28)
	_click(0)
	ui.equip()
	assert(pack.held() == 'hoe' and not ui.page)
	var first_tree = game.world.loose_count
	for i in [first_tree,game.Mine.LOOSE]:
		if i != first_tree:
			_at(game.Mountain.ENTRANCE)
			game.interact()
			assert(game.in_mine)
		var id = game.world.resource(i)
		var before = pack.count(id)
		_at(game.world.point(i)+Vector2(.8,0))
		assert(game.resource_id == i and game.world.blocked(game.world.point(i)))
		game.interact()
		assert(pack.count(id) == before and game.world.nodes[i].visible)
		ui.toolbar[pack.slots.find(game.world.required(i))].pressed.emit()
		game.interact()
		if i == first_tree:
			var tree = game.world.nodes[i]
			assert(tree is MeshInstance3D and tree.mesh.get_aabb().size.z > 1)
			assert(game.chops() == 1 and ui.hint.text.contains('1 / 10'))
			game.interact()
			assert(game.chops() == 1 and pack.count(id) == before)
			_at(game.world.point(first_tree+1)+Vector2(.8,0))
			assert(game.chops() == 0)
			for frame in 4: game._process(.1)
			game.interact()
			assert(game.chops() == 1)
			_at(game.world.point(i)+Vector2(.8,0))
			game._tick_outdoors(9.7)
			assert(game.chops() == 0 and ui.hint.text.contains('0 / 10'))
			_at(game.world.point(first_tree+1)+Vector2(.8,0))
			assert(game.chops() == 1)
			_at(game.world.point(i)+Vector2(.8,0))
			for frame in 4: game._process(.1)
			Input.action_press('accept')
			game.interact()
			await process_frame
			game.work_left = game.WORK_TIME
			for frame in 35: game._process(.1)
			var before_last = game.chops() == 9 and tree.visible and pack.count(id) == before
			game._process(.1)
			Input.action_release('accept')
			assert(before_last)
			assert(not game.can_chop() and not tree.visible)
			assert(game.drops.items.size() == 2 and game.drops.items[0].amount == 8 and pack.count(id) == before)
			assert(game.drops.items[1].id == 'tree_seed' and game.drops.items[1].amount == 1)
			assert(game.drops.sprites[0].texture == ui.item_texture(id))
			var cues = game.sounds.play_count
			game._tick_outdoors(.3)
			game._tick_outdoors(.08)
			assert(game.drops.sprites[0].position.y > .25 and pack.count(id) == before)
			game._tick_outdoors(.1)
			assert(game.drops.items.is_empty() and game.sounds.play_count == cues+2 and pack.count('tree_seed') == 1)
		assert(pack.count(id) == before+8 and not game.world.blocked(game.world.point(i)))
	_at(game.world.spawn)
	game.interact()
	assert(game.on_mountain and not game.world.points.has(game.Mountain.WOODS[0]))
	game.begin_build('board')
	var h = game.house
	game.move_cursor(House.PLATFORM)
	game.build_action('accept')
	assert(h.reason and pack.count('board') == 4)
	game.build_action('remove')
	game.build_action('accept')
	assert(h.reason and h.parts.size() == 7 and pack.count('board') == 4)
	game.begin_build('board')
	for y in [0,4,8]:
		assert('house' not in game.crafting.books)
		game.move_cursor(House.PLATFORM+Vector2i(-4,y))
		game.build_action('accept')
	assert('house' in game.crafting.books and pack.count('board') == 1)
	game.move_cursor(House.PLATFORM+Vector2i(0,8))
	game.build_action('accept')
	var count = h.parts.size()
	game.move_cursor(House.PLATFORM+Vector2i(4,8))
	stock = pack.snapshot().duplicate(true)
	game.build_action('accept')
	assert(h.reason and h.parts.size() == count and pack.snapshot() == stock and pack.count('twig') > 4)
	game.move_cursor(House.PLATFORM+Vector2i(0,8))
	game.build_action('remove')
	for hit in 10:
		assert(game.chops() == hit and h.parts.size() == count and not pack.count('board'))
		game.hammer_left = 0
		game.build_action('accept')
	assert(pack.count('board') == 1 and h.parts.size() == count-1)
	assert(not pack.exchange({},{'stone':2}))
	var stones = pack.count('stone')
	game.build_action('undo')
	assert(pack.count('stone') == stones and not pack.count('board') and h.parts.size() == count)
	game.build_action('redo')
	assert(pack.count('board') == 1 and h.parts.size() == count-1)
	assert(not pack.exchange({'board':1},{}))
	game.build_action('undo')
	assert(h.parts.size() == count-1 and not pack.count('board'))
	game.end_build()

func _farming_and_cooking():
	var farm = game.garden
	var pack = game.pack
	assert(farm.action(0) == 'hoe' and farm.action(2) == 'harvest' and farm.action(3) == 'sow')
	ui.journal_button.pressed.emit()
	_click('debug')
	_click('supplies')
	_click('seeds')
	_click('toggle')
	_click('claim')
	assert(pack.count('turnip_seed') == 10 and pack.count('carrot_seed') == 10 and not pack.count('soup'))
	ui.close()
	var seeds = ['turnip_seed','carrot_seed']
	ui.open('pack')
	for i in 2:
		_click(pack.slots.find(seeds[i]))
		_click(4+i)
	ui.close()
	for i in 2:
		var seed = seeds[i]
		_at(farm.point(i))
		ui.toolbar[4+i].pressed.emit()
		game.interact()
		assert(farm.action(i) == 'hoe' and pack.count(seed) == 10)
		ui.toolbar[0].pressed.emit()
		game.interact()
		assert(farm.action(i) == 'sow')
		game.interact()
		assert(not ui.page and not farm.plots[i].crop and ui.notice.text.contains('种子'))
		ui.toolbar[4+i].pressed.emit()
		assert(ui.hint.text.contains(Pack.NAMES[seed]))
		if i == 0: await _tap(KEY_F)
		else: await _tap(JOY_BUTTON_A,true)
		assert(not ui.page and farm.plots[i].crop.seed == farm.SEEDS[seed])
		game.interact()
		assert(pack.count(seed) == 9 and farm.action(i) == 'water')
	pack.swap(1,29)
	assert(farm.work(0,pack))
	_at(game.Mountain.ENTRANCE)
	game.interact()
	assert(not game.world.nodes[game.Mine.LOOSE].visible)
	game.set_environment(12,'大雪')
	assert(not game.camera.snow_cover)
	game.rest()
	assert(not game.mine_depleted and game.world.nodes.all(func(node): return node.visible))
	assert(not game.world.blocked(game.player))
	_at(game.world.spawn)
	game.interact()
	assert(game.camera.snow_cover and not game.world.points.has(game.Mountain.WOODS[0]) and game.world.nodes[0].visible)
	assert(farm.piles.values().count('twig') in [6,7,8])
	assert(game.world.point(0) != game.Mountain.LOOSE[0])
	for i in game.world.loose_count:
		var p = game.world.point(i)
		assert(game.world.nodes[i].visible == p.is_finite())
		if not p.is_finite(): continue
		assert(game.world.bounds.has_point(p))
		for part in game.house.parts: assert(not part.bounds().has_point(p))
		for j in farm.plots.size(): assert(not farm.plots[j].crop or p.floor() != farm.point(j).floor())
	game.set_environment(12,'晴')
	assert(not farm.plots[0].crop.progress and not farm.plots[1].crop.progress)
	pack.swap(29,1)
	ui.toolbar[1].pressed.emit()
	for day in 5:
		for i in 2:
			if i == 0 and day >= 3: continue
			_at(farm.point(i))
			game.interact()
			assert(farm.action(i) == 'inspect')
		game.rest()
		assert(farm.plots[0].crop.ripe == (day >= 2) and farm.plots[1].crop.ripe == (day == 4))
	assert('kitchen' not in game.crafting.books)
	_at(farm.point(0))
	var turnips = farm.plots[0].crop.amount(0)
	game.interact()
	assert(pack.count('turnip') == turnips and 'kitchen' in game.crafting.books)
	_at(BENCH)
	game.interact()
	_click('stove')
	assert(game.house.editing and not game.house.reason and pack.count('stove') == 1)
	game.move_cursor(House.PLATFORM+Vector2i(1,0))
	game.build_action('accept')
	game.end_build()
	_at(STOVE)
	game.interact()
	assert(ui.page == 'stove')
	_click('soup')
	assert(not pack.count('soup') and pack.count('turnip') == turnips)
	ui.close()
	_at(farm.point(1))
	var carrots = farm.plots[1].crop.amount(1)
	game.interact()
	assert(pack.count('carrot') == carrots and not farm.plots[1].crop)
	_at(STOVE)
	game.interact()
	ui.confirm.pressed.emit()
	assert(pack.count('soup') == 1 and pack.count('turnip') == turnips-1 and pack.count('carrot') == carrots-1)
	ui.close()

func _pages():
	ui.open('books')
	var listed := {}
	for id in ui.items:
		_click(id)
		assert(ui.detail.text.contains('已获得') and not ui.outputs.is_empty())
		for output in ui.outputs:
			assert(not listed.has(output) and game.crafting.RECIPES[output].book == id)
			assert(ui.ART.has(output) and Pack.NAMES.has(output))
			listed[output] = true
		await process_frame
		_layout(ui.paper)
	assert(listed.size() == game.crafting.RECIPES.size())
	ui.close()
	_at(BENCH)
	game.interact()
	assert(ui.page == 'bench' and 'hammer' in ui.items)
	await process_frame
	_layout(ui.paper)
	ui.open('pack')
	await process_frame
	_layout(ui.paper)
	ui.close()
	_layout(ui.hud)
	ui.settings_button.pressed.emit()
	_click('quality')
	_click('quality')
	assert(game.quality.level == 2 and game.camera.viewport.msaa_3d == Viewport.MSAA_8X)
	for i in 4: _click('volume')
	assert(game.volume == 0 and AudioServer.is_bus_mute(0))
	ui.navigate(Vector2i.RIGHT)
	assert(game.volume == 10 and not AudioServer.is_bus_mute(0))
	ui.cancel.pressed.emit()
	_gather(0)

func _visit_shop(home):
	var shops = game.world.shops
	var front: Vector2 = home.address.facing
	var outside: Vector2 = home.address.door+front*2.05
	assert(not game.world.blocked(outside),home.address.title)
	_at(outside)
	var facade = shops.layers[home][-1]
	var door = facade.get_children().filter(func(node): return node in shops.doors).front()
	game._process(.1)
	assert(door.opening and door.amount > 0,home.address.title)
	var inward = -front.rotated(game.camera.yaw)
	for step in 6: assert(game._walk(inward,.1),home.address.title)
	assert(shops.active == home and not facade.visible and shops.layers[home][0].visible,home.address.title)
	assert(game.actor.position.y == home.DECK)
	assert(game.world.blocked(home.address.center+front*3.625+front.orthogonal()*1.5))
	for step in 6: assert(game._walk(-inward,.1),home.address.title)
	assert(shops.active == null and facade.visible and game.player.distance_to(outside) < .01,home.address.title)

func _maps():
	var day = game.garden.day
	var pieces = game.house.parts.size()
	for i in [1,2,3,0]:
		var old = game.world
		ui.open('travel')
		_click(i)
		assert(not is_instance_valid(old) and game.region == i)
		_exploration_view()
		var world = game.world
		assert(world.scene_file_path == game.MAPS[i].resource_path and not world.blocked(game.player))
		var cam = game.camera
		game.set_environment(12,'雨')
		assert(cam.precipitation.visible and cam.precipitation.position == cam.last_center)
		var weather = cam.precipitation.material_override
		assert((weather.get_shader_parameter('shelter_bounds') == Vector4.ZERO) == (i != 0))
		if not i:
			assert(cam.shelter_map and weather.get_shader_parameter('shelter_map') == world.wood_sight.get_shader_parameter('shelter_map'))
		if not i: assert(world.wood_sight.get_shader_parameter('rain_rate') == 1.0)
		game.set_environment(12,'晴')
		var far_distance = cam.position.distance_to(cam.last_center)
		assert(ui.arrival.visible and ui.hud.modulate.a == 0 and cam.entry_time == 0)
		cam.advance_entry(game,4.5)
		assert(cam.position.distance_to(cam.last_center) < far_distance)
		assert(world.sight.get_shader_parameter('entry_time') == 4.5)
		if i: assert(world.shops.glazing.get_shader_parameter('entry_time') == 4.5)
		cam.advance_entry(game,2.6)
		assert(ui.hud.modulate.a > 0 and ui.hud.modulate.a < 1)
		cam.advance_entry(game,.5)
		assert(not ui.arrival.visible and ui.hud.modulate.a == 1 and cam.yaw == cam.angle)
		assert(world.sight.get_shader_parameter('entry_time') < 0)
		if not i: break
		assert(not game.house_layer and not world.has_node('Row0'))
		var shops = world.shops
		assert(not shops.layers.is_empty() and shops.homes.size() == [0,6,148,26][i],str(shops.homes.size()))
		var distant = null
		var start = game.player
		for home in shops.homes:
			assert(world.bounds.has_point(home.address.center))
			if home.address.kind == 'shop': _visit_shop(home)
			else:
				assert(world.blocked(home.address.center))
				if not shops.layers.has(home): distant = home
		_at(start)
		if i == 1:
			assert(world.blocked(Vector2(5,5.9)) and not world.blocked(Vector2(0,5.9)))
			ui.open('hand')
			_click('bench')
			assert(game.pack.count('bench') == 1 and not game.house.editing and ui.page == 'hand' and ui.notice.text.contains('北山'))
			game.craft('bench','wall')
			assert(not game.pack.count('wall'))
			ui.close()
		elif i == 2:
			assert(distant)
			world.update_player(distant.address.center+distant.address.facing*6)
			assert(shops.layers.has(distant) and shops.active == null)
			world.update_player(game.player)
	assert(game.world.has_node('Row0') and game.world.loose_count == game.garden.piles.size())
	assert(game.garden.day == day and game.house.parts.size() == pieces and game.pack.count('soup') == 1)

func _persistence():
	var path = game.saves.path
	var pack = game.pack.snapshot().duplicate(true)
	var garden = game.garden.snapshot()
	var pieces = game.house.layout_snapshot().pieces
	var books = game.crafting.books.duplicate()
	game.travel(1)
	var legacy = Format.read(path,false)
	legacy.angle = -1.35
	legacy.erase('in_mine')
	legacy.erase('mine_depleted')
	legacy.erase('drops')
	legacy.erase('forest')
	legacy.erase('piles')
	legacy.house.origin = Vector2(-12,-9)
	for piece in legacy.house.pieces: piece.rect.position -= Vector2i(8,8)
	legacy.garden.erase('cells')
	legacy.depleted = 1 | (1 << 31)
	assert(Format.store(path,legacy))
	game.free()
	_boot()
	assert(game.region == 1 and game.world.district == 0 and is_equal_approx(game.camera.angle,-PI*.5))
	assert(ui.page == 'start' and ui.buttons[0].text == '继续游戏')
	var original := FileAccess.get_sha256(path)
	_click('new')
	assert(ui.page == 'restart' and ui.items[ui.cursor] == 'cancel')
	_click('cancel')
	assert(ui.page == 'start' and FileAccess.get_sha256(path) == original)
	_click('begin')
	ui.arrival.pressed.emit()
	assert(game.camera.entry_time < 0 and game.camera.yaw == game.camera.angle)
	assert(game.volume == 10 and game.quality.level == 2 and not game.garden.piles.has(game.Mountain.LOOSE[0]))
	assert(pack == game.pack.snapshot() and game.crafting.books == books and garden == game.garden.snapshot())
	assert(game.house.layout_snapshot().pieces == pieces)
	game.travel(0)
	assert(not game.world.points.has(game.Mountain.LOOSE[0]))
	for sprite in game.world.grove:
		assert(not game.world.bounds.has_point(Vector2(sprite.position.x,sprite.position.z)))
	assert(game.garden.forest.size() == 18)
	for i in range(game.world.loose_count,game.world.nodes.size()):
		assert(game.world.nodes[i] is MeshInstance3D and game.world.nodes[i].visible and game.world.required(i) == 'axe')
	var last = game.Mountain.WOODS.back()
	game.garden.forest.erase(last)
	game.garden.forest[game.Mountain.WOODS[8]] = 2
	var positions = game.garden.piles.duplicate()
	game.save_game()
	game.free()
	_boot()
	assert(not game.world.points.has(last) and game.garden.forest[game.Mountain.WOODS[8]] == 2)
	assert(game.garden.piles == positions)
	var prior_layout = Format.read(path,false)
	prior_layout.erase('piles')
	prior_layout.ground_items = game.Mountain.LOOSE.duplicate()
	for i in 8: prior_layout.ground_items.append(Vector2.INF)
	prior_layout.ground_items[24] = Vector2(8.5,8.5)
	prior_layout.ground_items[31] = Vector2(9.5,8.5)
	prior_layout.depleted = 1 | (1 << 31)
	var current = Format.read(path,false)
	assert(Format.store(path,prior_layout))
	game.free()
	_boot()
	assert(game.garden.piles[Vector2(8.5,8.5)] == 'stone' and not game.garden.piles.has(Vector2(9.5,8.5)))
	assert(Format.store(path,current))
	game.free()
	_boot()
	_click('begin')
	ui.arrival.pressed.emit()
	game.save_game()
	var data = Format.read(path,false)
	data.garden.plots[0].erase('tilled')
	assert(Format.store(path,data))
	game.free()
	_boot()
	assert(game.saves.backup_loaded and game.pack.snapshot() == pack and game.region == 0)
	assert(game.saves.store(game) and not game.saves.backup_loaded)
	assert(Format.read(path+'.bak',false).garden == garden)
	var prior := FileAccess.get_sha256(path)
	var backup := FileAccess.get_sha256(path+'.bak')
	_click('new')
	_click('restart')
	assert(game.region == 0 and game.garden.day == 1 and game.garden.piles.has(game.Mountain.LOOSE[0]) and game.camera.entry_time == 0)
	assert(game.pack.snapshot() == Pack.new().snapshot() and game.crafting.books == ['start'])
	assert(game.volume == 10 and game.quality.level == 2)
	var history: String = path+'.history'
	var folder := history+'/'+DirAccess.get_directories_at(history)[0]
	var archived: String = folder+'/'+path.get_file()
	assert(FileAccess.get_sha256(archived) == prior and FileAccess.get_sha256(archived+'.bak') == backup)
	for entry in [archived,archived+'.bak',folder,history]: assert(DirAccess.remove_absolute(entry) == OK)
	game.free()
	_boot()
	assert(game.saves.has_progress and game.garden.piles.has(game.Mountain.LOOSE[0]) and game.garden.day == 1 and game.pack.snapshot() == Pack.new().snapshot())
	for file in [path,path+'.bak']:
		var f = FileAccess.open(file,FileAccess.WRITE)
		f.store_string('broken')
		f.close()
	game.free()
	_boot()
	assert(game.saves.blocked)
	_click('new')
	assert(ui.page == 'restart')
	ui.back()
	assert(ui.page == 'start' and game.saves.blocked)
	ui.close()
	game.save_game(true)
	assert(ui.page == 'unsaved' and FileAccess.get_file_as_string(path) == 'broken')
	_click('resume')
	assert(not ui.page)

func _full_pack():
	var pack = game.pack
	assert(not pack.exchange({},{'board':1}))
	var h = game.house
	h.start('board',Vector2.ZERO)
	h.cursor = Vector2i.ZERO
	assert(not h.commit(h.plan(game.player)))
	assert(not pack.exchange({},{'twig':99*23,'stone':99}))
	var before = pack.snapshot().duplicate(true)
	assert(game.crafting.craft(pack,'hand','bench') and pack.snapshot() == before)
	assert(game.world.gather(pack) and not game.world.depleted and game.world.nodes[0].visible)
	var harvest = game.garden.plots[2].snapshot()
	assert(game.garden.work(2,pack) and game.garden.plots[2].snapshot() == harvest)
	h.select('remove')
	assert(h.commit(h.plan(game.player)) and h.parts.size() == 7 and pack.snapshot() == before)
	assert(h.revisit(true,game.player) and pack.snapshot() == before)
	assert(not pack.exchange({'stone':99},{'bench':1}) and pack.count('bench') == 1)
	assert(pack.exchange({},{'fridge':1}) and game.crafting.craft(pack,'bench','fridge'))
	h.stop()
	assert(not pack.exchange({},{'axe':1}))
	game.equip_slot(pack.slots.find('axe'))
	var tree = game.world.loose_count
	_at(game.world.point(tree)+Vector2(.8,0))
	for hit in 10:
		game.work_left = 0
		game.interact()
	game._tick_outdoors(.3)
	game._tick_outdoors(.2)
	assert(not game.world.nodes[tree].visible and game.drops.items.size() == 2 and ui.notice.text.contains('空间不足'))
	assert(not pack.exchange({'twig':8},{}))
	game._tick_outdoors(.2)
	assert(not game.world.nodes[tree].visible and pack.count('twig') == 99*23)
	assert(game.drops.items.size() == 1 and game.drops.items[0].id == 'tree_seed')

func _debug_menu():
	ui.open('journal')
	_click('debug')
	_click('supplies')
	_layout(ui.paper)
	assert(ui.buttons[ui.items.find('clear')].position.x == ui.cancel.position.x)
	ui.navigate(Vector2i.RIGHT)
	assert(ui.items[ui.cursor] == 'claim')
	_click('parts')
	_layout(ui.paper)
	assert(ui.buttons[ui.items.find('claim')].position.x == ui.cancel.position.x)
	assert(ui.sheet_number.visible and 'chair' not in ui.items)
	_click('toggle')
	assert(ui.debug_menu.selected.has('chair'))
	_click('toggle')
	_click('window')
	await _tap(KEY_C)
	_layout(ui.paper)
	assert('chair' in ui.items and 'window' not in ui.items)
	_click('chair')
	await _tap(JOY_BUTTON_LEFT_SHOULDER,true)
	assert(ui.buttons[ui.items.find('window')].text.contains('已选'))
	ui.next_sheet.pressed.emit()
	assert(ui.buttons[ui.items.find('chair')].text.contains('已选'))
	ui.previous_sheet.pressed.emit()
	assert('window' in ui.items)
	ui.back()
	_click('resources')
	_click('stone')
	var pack = game.pack
	var windows = pack.count('window')
	var chairs = pack.count('chair')
	_click('claim')
	assert(pack.count('window') == windows+10 and pack.count('stone') == 10,str(pack.snapshot()))
	assert(pack.count('chair') == chairs+10 and not ui.sheet_number.visible)
	ui.back()
	var counts := {}
	for id in Pack.NAMES: counts[id] = pack.count(id)
	for batch in [1,2]:
		_click('all')
		for id in Pack.NAMES: assert(pack.count(id) == counts[id]+10*batch,id)
	var loaded = Pack.new()
	assert(loaded.restore(pack.snapshot()) and loaded.count('hammer') == 21)
	ui.back()
	_click('weather')
	var camera = game.camera
	var distance = camera.environment.fog_depth_end
	_layout(ui.paper)
	for sky in ['多云','阴']: _click(sky)
	_click('雾')
	assert(camera.environment.fog_depth_end < distance)
	var thunder := [false]
	camera.thunder.connect(func(): thunder[0] = true,CONNECT_ONE_SHOT)
	for skies in [['小雨','雨','大雨','雷雨'],['雪','大雪']]:
		var count := 0
		for sky in skies:
			_click(sky)
			assert(camera.precipitation.visible and game.sounds.ambience.stream != null)
			assert(camera.precipitation.multimesh.visible_instance_count > count)
			count = camera.precipitation.multimesh.visible_instance_count
			assert((camera.snow_cover > 0) == sky.contains('雪') and (camera.rain_rate > 0) != sky.contains('雪'))
			if sky == '雷雨':
				camera.tick_weather(2.0)
				assert(camera.flash > 0 and not thunder[0])
				camera.tick_weather(1.0)
				assert(thunder[0])
	_click('晴')
	assert(not camera.precipitation.visible and not game.sounds.ambience.stream and not camera.flash)
	assert(ResourceLoader.exists('res://music/'+game.music.current+'.ogg'))
	var energy = camera.sun.light_energy
	ui.back()
	_click('clock')
	var day = game.garden.day
	_click('夜晚')
	assert(camera.sun.light_energy < energy)
	for i in 3: _click('推后一小时')
	assert(game.hour == 0 and game.garden.day == day)
	_click('提前一小时')
	assert(game.hour == 23)
	_click('正午')
	ui.close()

func _drag(from: int,to: int):
	var start: Vector2 = ui.buttons[from].get_global_rect().get_center()
	var end: Vector2 = ui.buttons[to].get_global_rect().get_center() if to >= 0 else Vector2(20,20)
	var press := InputEventMouseButton.new()
	press.position = start
	press.button_index = MOUSE_BUTTON_LEFT
	press.button_mask = MOUSE_BUTTON_MASK_LEFT
	press.pressed = true
	root.push_input(press,true)
	var motion := InputEventMouseMotion.new()
	motion.position = end
	motion.relative = end-start
	motion.button_mask = MOUSE_BUTTON_MASK_LEFT
	root.push_input(motion,true)
	assert(root.gui_is_dragging())
	var release := InputEventMouseButton.new()
	release.position = end
	release.button_index = MOUSE_BUTTON_LEFT
	root.push_input(release,true)
	assert(not root.gui_is_dragging())

func _toolbar():
	for id in Pack.NAMES:
		var stock = Pack.new()
		assert(not stock.exchange({},{id:1}))
		stock.swap(stock.slots.find(id),5)
		stock.cycle(-1)
		var loaded = Pack.new()
		assert(loaded.restore(stock.snapshot()) and loaded.held() == id and loaded.amounts[5] == 1)
	game.new_game()
	game.camera.advance_entry(game,10)
	var pack = game.pack
	var farm = game.garden
	_at(farm.point(3))
	for id in ['twig','stone','turnip','carrot','soup','turnip_seed']:
		assert(not pack.exchange({},{id:1}))
		pack.swap(pack.slots.find(id),0)
		ui.toolbar[0].pressed.emit()
		game.interact()
		assert(not ui.page and not game.house.quick)
		if id != 'turnip_seed': assert(not farm.plots[3].crop and pack.count(id) == 1)
	assert(farm.plots[3].crop.seed == farm.SEEDS.turnip_seed and not pack.held() and not pack.amounts[0])
	_at(farm.point(8))
	game.interact()
	assert(not ui.page and farm.action(8) == 'sow')
	assert(not pack.exchange({},{'can':1,'hoe':1}))
	game.equip_slot(pack.slots.find('can'))
	assert(not pack.count('turnip_seed') and ui.hint.text.contains('浇水'))
	game.interact()
	assert(game.action == 'water' and farm.plots[8].watered == farm.day and not farm.plots[8].crop)
	game.interact()
	assert(ui.notice.text.contains('已浇水'))
	assert(not pack.exchange({},{'carrot_seed':1}))
	pack.swap(pack.slots.find('carrot_seed'),2)
	game.equip_slot(2)
	game.interact()
	assert(farm.action(8) == 'inspect' and not pack.count('carrot_seed'))
	farm.rest()
	assert(farm.plots[8].crop.progress == 1 and farm.action(8) == 'water')
	_at(farm.point(0))
	game.equip_slot(pack.slots.find('can'))
	game.interact()
	assert(not farm.plots[0].tilled and farm.plots[0].watered != farm.day)
	game.set_environment(12,'雪')
	assert(farm.action(8) == 'water')
	for sky in ['小雨','雨','大雨','雷雨']:
		game.set_environment(12,sky)
		if sky == '小雨':
			game.equip_slot(pack.slots.find('hoe'))
			game.interact()
			assert(farm.plots[0].tilled and farm.plots[0].watered == farm.day)
		assert(farm.plots[0].watered == farm.day and farm.plots[8].watered == farm.day)
		assert(farm.plots[1].watered != farm.day)
		game.set_environment(12,'晴')
		assert(farm.plots[0].watered == farm.day)
		farm.rest()
		assert(farm.plots[0].watered != farm.day)
	assert(farm.plots[8].crop.ripe)
	game.set_environment(12,'雨')
	farm.rest()
	assert(farm.plots[0].watered == farm.day)
	game.set_environment(12,'晴')
	_at(Vector2(7.5,1.5))
	game.equip_slot(pack.slots.find('hoe'))
	assert(ui.hint.text.contains('开垦新田'))
	game.interact()
	var added = game.plot
	assert(added >= 30 and farm.plots[added].tilled and farm.point(added) == game.player)
	game.equip_slot(pack.slots.find('can'))
	game.interact()
	assert(not pack.exchange({},{'turnip_seed':1}))
	pack.swap(pack.slots.find('turnip_seed'),2)
	game.equip_slot(2)
	game.interact()
	farm.rest()
	var saved = game.Garden.new()
	assert(saved.restore(farm.snapshot()) and saved.nearest(game.player) == added and saved.plots[added].crop.progress == 1)
	assert(not farm.can_scatter(game.player,game.house))
	assert(not farm.can_scatter(farm.point(8),game.house))
	assert(not farm.can_scatter(game.house.parts[0].bounds().get_center(),game.house))
	assert(farm.plots[0].tilled and not farm.plots[0].crop and farm.can_scatter(farm.point(0),game.house))
	farm.piles[farm.point(0)] = 'stone'
	game.world.sync_ground()
	_gather(game.world.points.find(farm.point(0)))
	assert(not pack.exchange({'stone':2},{}))
	assert(not farm.can_sprout(game.player,game.house))
	assert(not farm.can_sprout(game.house.parts[0].bounds().get_center(),game.house))
	assert(not farm.can_sprout(game.Mountain.WOODS[0]+Vector2.RIGHT,game.house))
	farm.forest_rng.seed = 1996
	var original = farm.forest.duplicate()
	for day in 20:
		farm.rest()
		farm.grow_forest(game.house)
		if farm.forest.size() > original.size(): break
	assert(farm.forest.size() == original.size()+1)
	var sapling = farm.forest.keys().back()
	assert(farm.forest[sapling] == 1 and not original.has(sapling))
	assert(not pack.exchange({},{'axe':1}))
	game.equip_slot(pack.slots.find('axe'))
	var previous := 0.0
	for stage in range(1,6):
		game.world.sync_trees()
		_at(sapling)
		assert(game.durability() == stage*2 and game.world.nodes[game.resource_id].scale.x > previous)
		previous = game.world.nodes[game.resource_id].scale.x
		farm.grow_forest(game.house)
	assert(farm.forest[sapling] == 5)
	assert(not pack.exchange({'axe':1},{}))
	game.drops.scatter(game,Vector2(-5,0),{'stone':3,'twig':4})
	game._tick_outdoors(.3)
	game._tick_outdoors(.2)
	assert(game.drops.items.size() == 2)
	var ground = game.Drops.new()
	assert(ground.restore(game.drops.items.duplicate(true)))
	_at(Vector2(-5,0))
	var cues = game.sounds.play_count
	game._tick_outdoors(.2)
	assert(game.sounds.play_count == cues+2 and game.drops.items.is_empty())
	assert(not pack.exchange({'stone':3,'twig':4},{}))
	assert(not pack.exchange({'can':1,'hoe':1},{}))
	game.equip_slot(0)
	assert(not pack.exchange({'twig':1,'stone':1,'turnip':1,'carrot':1,'soup':1},{}))

func _quick_build():
	game.new_game()
	game.camera.advance_entry(game,10)
	var pack = game.pack
	var h = game.house
	_at(Vector2(5,6))
	game.heading = Vector2.DOWN
	game.crafting.learn('work')
	assert(not pack.exchange({},{'twig':2,'stone':1,'board':2,'wall':1,'window':1}))
	assert(not game.crafting.craft(pack,'bench','hammer') and pack.held() == 'hammer')
	ui.open('pack')
	await process_frame
	var board = pack.slots.find('board')
	_drag(board,-1)
	assert(pack.slots[board] == 'board' and ui.source == -1)
	_drag(board,0)
	assert(pack.held() == 'board' and pack.amounts[0] == 2 and pack.slots[board] == 'hammer' and h.quick)
	_drag(board,0)
	assert(pack.held() == 'hammer' and h.demolishing)
	assert(not pack.exchange({},{'twig':1}))
	var twig = pack.slots.find('twig')
	_drag(twig,1)
	assert(pack.slots[1] == 'twig' and not pack.slots[twig])
	assert(not pack.exchange({},{'twig':1}))
	assert(pack.amounts[1] == 2,str(pack.snapshot()))
	_drag(1,twig)
	for id in ['board','wall','window']:
		_drag(pack.slots.find(id),pack.slots.find(''))
	assert(pack.amounts[1] == 2 and not pack.slots[board])
	ui.close()
	await _tap(KEY_C)
	assert(h.quick and not h.editing and pack.held() == 'board')
	for i in 4: game._process(.1)
	assert(game.camera.position.distance_to(game.camera.last_center) > game.camera.lens*7.2)
	assert(game.camera.last_center.is_equal_approx(game.actor.position+Vector3.UP*.82))
	assert(game.actor.visible and game.actor.shadow.visible and game.ghost.batches[0].visible_instance_count > 0)
	assert(ui.controls.text.contains('T 调宽') and ui.toolbar[1].visible)
	_layout(ui.hud)
	var saved = Pack.new()
	assert(saved.restore(pack.snapshot()) and saved.held() == 'board' and saved.count('hammer') == 1)
	var start = game.player
	var grid = game.ghost.local_grid
	assert(grid.visible and grid.mesh.size == Vector2(8,8) and grid.mesh.material.get_shader_parameter('local_grid'))
	var cursor = h.cursor
	Input.action_press('east')
	game._process(.1)
	var walk = game.player
	var shift := InputEventKey.new()
	shift.keycode = KEY_SHIFT
	shift.pressed = true
	shift.shift_pressed = true
	_send(shift)
	game._process(.1)
	Input.action_release('east')
	var release := InputEventKey.new()
	release.keycode = KEY_SHIFT
	_send(release)
	assert(game.player.distance_to(walk) > walk.distance_to(start) and not ui.page and h.cursor != cursor)
	assert(Vector2(grid.position.x,grid.position.z) == game.player)
	assert(grid.mesh.material.get_shader_parameter('grid_offset') == (game.player-h.lot_origin)/h.CELL)
	await _tap(KEY_T)
	await _tap(KEY_R)
	assert(h.preview().rect.size == Vector2i(4,1))
	await _tap(KEY_G)
	assert(h.preview().rect.size == Vector2i.ONE)
	await _tap(KEY_F)
	assert(h.parts.size() == 7 and h.parts.back().rect.size == Vector2i.ONE and pack.count('board') == 1)
	await _tap(KEY_F)
	assert(h.parts.size() == 7 and pack.count('board') == 1)
	await _tap(KEY_Z)
	assert(h.demolishing and h.removal == h.parts.back())
	assert(not grid.visible)
	await _tap(JOY_BUTTON_A,true)
	assert(game.chops() == 1 and h.parts.size() == 7 and ui.hint.text.contains('1 / 10'))
	Input.action_press('accept')
	game.hammer_left = 0
	game.build_action('accept')
	for frame in 31: game._process(.1)
	assert(game.chops() == 9 and h.parts.size() == 7 and pack.count('board') == 1)
	game._process(.1)
	Input.action_release('accept')
	assert(h.parts.size() == 6 and pack.count('board') == 2 and pack.count('hammer') == 1)
	ui.toolbar[2].pressed.emit()
	await _tap(KEY_T)
	assert(h.preview().size_local() == Vector2i(1,1) and not ui.controls.text.contains('调长'))
	await _tap(KEY_C)
	await _tap(JOY_BUTTON_RIGHT_STICK,true)
	_axis(JOY_AXIS_RIGHT_Y,-1)
	await process_frame
	_axis(JOY_AXIS_RIGHT_Y,0)
	assert(h.preview().size_local().x == 2 and h.preview().panes == 5)
	await _tap(KEY_BACKSPACE)
	assert(not h.quick and not is_instance_valid(game.ghost))
	ui.toolbar[1].pressed.emit()
	game.begin_build('board')
	assert(h.editing and not h.quick)
	game.end_build()
	assert(not pack.exchange({},{'board':1}))
	_put(h,'board',Vector2i(1,1))
	_put(h,'wall',Vector2i(16,20))
	var copy = House.new(pack)
	assert(copy.load_layout(h.layout_snapshot()) and copy.parts.back().rect.size == Vector2i.ONE)
	assert(not pack.exchange({},{'door':1}))
	h.turn = 0
	_put(h,'door',Vector2i(12,23))
	var door = h.parts.back()
	var center = door.bounds().get_center()
	var outside = center+Vector2.DOWN*.6
	_at(outside)
	assert(game.target == door and h.blocked(center))
	game.interact()
	assert(door.opened and not h.blocked(center))
	game.interact()
	assert(not door.opened and h.blocked(center))
	game.interact()
	copy = House.new(pack)
	assert(copy.load_layout(h.layout_snapshot()) and not copy.blocked(center))
	assert(copy.close_due(3.0,outside) and copy.blocked(center))
	game._tick_outdoors(2.9)
	assert(door.opened)
	_at(center)
	game._tick_outdoors(.2)
	game.interact()
	assert(door.opened and not h.blocked(center))
	_at(outside)
	game._tick_outdoors(.01)
	assert(not door.opened and h.blocked(center) and ui.hint.text.contains('拉开'))

func _build_previews():
	var h = game.house
	for id in House.PARTS:
		game.begin_build(id)
		var model = game.ghost.batches[1]
		assert(model.visible_instance_count > 1,'Missing preview: '+id)
		assert(game.ghost.batches[0].visible_instance_count > 0)
	game.end_build()
	h = House.new(Pack.new())
	var renderer = h.renderer
	var layer = preload('res://art.gd').new()
	renderer.art = layer
	for orientation in 8:
		h.wall_view = House.HALF_WALLS if orientation >= 4 else House.FULL_WALLS
		var turn = orientation%4
		var door = h.piece(House.DOOR,House.PLATFORM,turn)
		var center = door.bounds().get_center()
		var right = Vector2.RIGHT.rotated(turn*PI*.5)
		var front = right.orthogonal()*-1
		door.opened = true
		renderer.draw_item(h,door)
		var wings := [false,false]
		for t in layer.transforms:
			var delta = Vector2(t.origin.x,t.origin.z)-center
			if delta.dot(front) > .16 and absf(delta.dot(right)) > 1.1:
				wings[int(delta.dot(right)>0)] = true
		assert(wings[0] and wings[1],'Sliding door orientation %d' % turn)
		layer.transforms.clear()
		layer.colors.clear()
	var bench = h.piece(House.DESK,Vector2i(6,4),0,0,h.sizes[House.DESK])
	var floor_tile = h.piece(House.BOARD,Vector2i(8,4))
	var change = House.Change.new()
	change.added.append(bench)
	h.apply_change(change)
	change = House.Change.new()
	change.added.append(floor_tile)
	for removing in [false,true]:
		h.dirty.clear()
		h.apply_change(change,removing)
		assert(h.dirty.has(h.chunk(bench)) and h.chunk(bench) != h.chunk(floor_tile))
		renderer.draw_item(h,bench)
		var area := 0.0
		for t in layer.transforms:
			if t.origin.y >= House.DECK: continue
			area += t.basis.x.x*t.basis.z.z
		assert(is_equal_approx(area,1.0 if removing else .5))
		layer.transforms.clear()
		layer.colors.clear()
	layer.free()

func _put(h,id: String,cell: Vector2i,level := 0):
	h.select(id)
	h.cursor = cell+House.OLD_OFFSET
	h.level = level
	var error = h.commit(h.plan(Vector2.ZERO))
	assert(not error,'%s %s: %s' % [id,cell,error])
	assert(h.parts.back().size_local() == h.sizes[h.PARTS[id]])

func _free_build():
	var pack = Pack.new()
	var h = House.new(pack)
	assert(not pack.exchange({},{'bench':2,'stove':2}))
	assert(h.lot_bounds == Rect2(-14,-11,28,22))
	for corner in [Vector2i.ZERO,Vector2i(108,0),Vector2i(0,84),Vector2i(108,84)]:
		h.start('bench' if corner.x == 0 else 'stove',Vector2.ZERO)
		h.cursor = corner
		assert(h.preview().rect.size == Vector2i(4,4))
		assert(not h.commit(h.plan(Vector2.ZERO)))
		assert(h.blocked(h.preview().bounds().get_center()))
	var saved = h.layout_snapshot()
	assert(House.new(pack).load_layout(saved))
	saved.erase('origin')
	saved.pieces.resize(1)
	saved.pieces[0].rect = Rect2i(18,17,5,3)
	var old = House.new(pack)
	assert(old.load_layout(saved) and old.nearby(BENCH).bounds().position == Vector2(-2.5,-.75))
	old.start('remove',Vector2(-2,-.5))
	assert(not old.commit(old.plan(BENCH)) and pack.count('bench') == 1)

func _tower():
	var pack = Pack.new()
	var h = House.new(pack)
	assert(not pack.exchange({},{'board':50,'stairs':8}))
	h.start('stairs',Vector2.ZERO)
	h.cycle_dimension(true)
	assert(h.preview().size_local() == Vector2i(4,8))
	for y in [8,12]: _put(h,'board',Vector2i(4,y))
	for level in House.LEVELS:
		for y in [4,8,12,16]: _put(h,'board',Vector2i(8,y),level)
		_put(h,'board',Vector2i(4,16),level)
		if not level: _put(h,'board',Vector2i(4,4))
		var foot = h.lot_origin+(Vector2(House.OLD_OFFSET)+Vector2(6,16.5))*h.CELL
		h.step_to(foot)
		if level == House.LEVELS-1:
			h.select('stairs')
			h.cursor = House.OLD_OFFSET+Vector2i(4,8)
			assert(h.plan(foot).error == '已到顶层')
			break
		_put(h,'stairs',Vector2i(4,8),level)
		for i in range(1,9):
			var step = foot+Vector2.UP*i*h.CELL
			assert(not h.blocked(step))
			h.step_to(step)
		h.select('board')
		h.aim_ahead(h.last_position,Vector2.UP)
		assert(h.level == level+1 and h.cursor == House.OLD_OFFSET+Vector2i(4,4))
		assert(not h.commit(h.plan(h.last_position)))
		var exit = foot+Vector2.UP*9*h.CELL
		assert(not h.blocked(exit))
		h.step_to(exit)
		assert(h.storey == level+1)
	var copy = House.new(pack)
	assert(copy.load_layout(h.layout_snapshot()) and copy.storey == 7)
	var cover = copy.shelter_image()
	assert(is_equal_approx(cover.get_pixelv(House.OLD_OFFSET+Vector2i(8,8)).r*255/8,House.DECK+7*House.RISE))
	assert(cover.get_pixelv(House.OLD_OFFSET+Vector2i(6,10)).r == 0)

func _structure():
	var pack = Pack.new()
	var h = House.new(pack)
	assert(not pack.exchange({},{'board':9,'stairs':1,'wall':2,'window':1,'door':1,'bench':1,'chair':1,'roof':1}))
	h.start('board',Vector2.ZERO)
	h.level = 1
	assert(h.commit(h.plan(Vector2.ZERO)) and pack.count('board') == 9)
	for i in [4,8]:
		for j in range(4,20,4): _put(h,'board',Vector2i(i,j))
	_put(h,'stairs',Vector2i(4,8))
	var foot := Vector2(-5,-.75)
	h.update_view(foot)
	for i in range(1,45):
		var p = foot+Vector2.UP*i*.05
		assert(not h.blocked(p))
		h.step_to(p)
	assert(is_equal_approx(h.ground,2.20) and h.blocked(Vector2(-5,-3.04)))
	var restored = House.new(pack)
	assert(restored.load_layout(h.layout_snapshot()) and restored.ramp and is_equal_approx(restored.ground,h.ground))
	_put(h,'board',Vector2i(8,4),1)
	var cell = House.OLD_OFFSET+Vector2i(8,4)
	var cover = h.shelter_image()
	assert(is_equal_approx(cover.get_pixelv(cell).r*255/8,House.DECK+House.RISE))
	assert(cover.get_pixelv(cell+Vector2i(0,4)).r == 0)
	assert(not h.revisit(true,Vector2.ZERO) and h.shelter_image().get_pixelv(cell).r == 0)
	assert(not h.revisit(false,Vector2.ZERO) and h.shelter_image().get_pixelv(cell).r > 0)
	var landing = Vector2(-4.9,-3.04)
	assert(not h.blocked(landing))
	h.step_to(landing)
	assert(h.storey == 1 and h.ground == 2.25)
	for i in range(1,46):
		var p = landing+Vector2.DOWN*i*.05
		assert(not h.blocked(p))
		h.step_to(p)
	assert(h.storey == 0 and h.ground == .25)
	h.level = 0
	h.select('remove')
	assert(h.commit(h.plan(Vector2.ZERO)) and h.removal.kind == House.BOARD)
	h.cursor = House.OLD_OFFSET+Vector2i(4,16)
	assert(h.commit(h.plan(foot)) and not h.removal.fixed)
	_put(h,'bench',Vector2i(18,16))
	assert(h.nearby(BENCH))
	h.storey = 1
	assert(not h.nearby(BENCH))
	h.storey = 0
	_put(h,'wall',Vector2i(16,20))
	_put(h,'wall',Vector2i(20,20))
	assert(not h.nearby(BENCH))
	h.sizes[House.WINDOW].x = 6
	h.panes = 5
	_put(h,'window',Vector2i(16,20))
	var resized = House.new(pack)
	assert(resized.load_layout(h.layout_snapshot()) and resized.parts.back().panes == 5 and resized.parts.back().rect.size.x == 6)
	_put(h,'door',Vector2i(12,23))
	_put(h,'chair',Vector2i(13,17))
	_put(h,'roof',Vector2i(12,16))
	assert(is_equal_approx(h.shelter_image().get_pixelv(House.PLATFORM).r*255/8,House.DECK+House.RISE))
	assert(not pack.count('board') and not pack.count('chair') and not pack.count('window'))
	assert(House.new(pack).load_layout(h.layout_snapshot()))
