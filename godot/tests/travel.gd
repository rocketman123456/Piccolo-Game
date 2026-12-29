extends SceneTree

const Journal = preload('res://core/save/journal.gd')
const Plan = preload('res://estate_plan.gd')
const MountainWorld = preload('res://world/mountain/mountain.gd')
var town

func _initialize(): run.call_deferred()

func tap(code: Key):
	var event = InputEventKey.new()
	event.keycode = code
	event.pressed = true
	root.push_input(event,true)
	event.pressed = false
	root.push_input(event,true)

func choose(label: String):
	assert(town.commands.visible)
	for i in town.commands.entries.size()+1:
		if town.commands.index < town.commands.entries.size() and label in town.commands.entries[town.commands.index]:
			tap(KEY_ENTER)
			return
		tap(KEY_DOWN)
	assert(false,label)

func arrive(label: String):
	var atlas = town.atlas
	assert(atlas.visible and atlas.world_view and not town.commands.visible)
	for i in atlas.labels.size():
		if atlas.labels[atlas.selected] == label:
			tap(KEY_ENTER)
			assert(not atlas.visible and not town.commands.visible and town.entry_time >= 0)
			assert(not town.minimap.route and town.minimap.get_parent() == town.hud)
			return
		tap(KEY_RIGHT)
	assert(false,label)

func mount(scene: PackedScene,prefix: String):
	town = scene.instantiate()
	town.journal = Journal.new(prefix)
	if town.persistence and not town.street_visit: town.wild = preload('res://wild_world.gd').new()
	root.add_child(town)
	town.set_process(false)
	town.set_physics_process(false)

func run():
	var prefix = 'user://travel-%d-%d-' % [OS.get_process_id(),Time.get_ticks_usec()]
	var direct = preload('res://town.tscn').instantiate()
	direct.persistence = false
	root.add_child(direct)
	assert(direct.precinct.active and direct.world is MountainWorld)
	direct.free()
	mount(preload('res://town.tscn'),prefix)
	town.present(12)
	tap(KEY_DOWN)
	tap(KEY_UP)
	assert(town.entry_time == 0 and town.hud.modulate.a == 1 and town.commands.visible)
	choose('继续游戏')
	town.present(.25)
	assert(town.entry_time == .25 and not town.commands.visible)
	tap(KEY_F12)
	assert(not town.commands.visible and not town.development)
	var wild = town.wild
	wild.give('蜂蜜',3)
	tap(KEY_TAB)
	assert('画质设置' in town.commands.entries and '配乐' in str(town.commands.entries))
	assert('预览雨夜' not in town.commands.entries and '天气调试' not in town.commands.entries)
	choose('全局大地图')
	tap(KEY_ESCAPE)
	assert(not town.atlas.visible and town.commands.visible and '北山手帐' in town.commands.heading.text)
	tap(KEY_ENTER)
	arrive('旧商街')
	assert(town.mystery and Plan.zone(town.player) == 0)
	var district = town.world
	town.pad.press(JOY_BUTTON_Y)
	assert(town.commands.visible and not town.story.calendar)
	tap(KEY_ESCAPE)
	tap(KEY_J)
	tap(KEY_M)
	tap(KEY_TAB)
	assert(town.story.calendar and not town.commands.visible and not town.atlas.visible)
	tap(KEY_ESCAPE)
	town.story.text = '对话中'
	tap(KEY_M)
	tap(KEY_TAB)
	assert(not town.atlas.visible and not town.commands.visible and town.story.text == '对话中')
	town.story.text = ''
	town.player = Vector2(15.9,0)
	town.walk(Vector2.RIGHT,.1)
	assert(town.travel.current() == 2 and town.entry_time == 0)
	town.present(.25)
	town.walk(Vector2.RIGHT,.1)
	assert(town.entry_time == .25)
	town.walk(Vector2.LEFT,.3)
	assert(town.travel.current() == 1 and town.entry_time == 0)
	town.finish_entry()
	var home = district.shops.homes[0]
	town.player = home.address.door
	district.shops.restore(town.player,1)
	town.step(0)
	assert(town.indoors and town.street_floor == 1)
	tap(KEY_M)
	tap(KEY_Q)
	arrive('四小区')
	assert(town.world == district and town.player == Plan.START and not town.indoors)
	assert(town.street_floor == 0 and home.storey == 0 and not home.ramp)
	town.minimap.guide('南门',Plan.gates(1)['南门'])
	assert(town.minimap.route)
	tap(KEY_TAB)
	assert('画质设置' in town.commands.entries and '配乐' in str(town.commands.entries))
	assert('预览雨夜' not in town.commands.entries and '天气调试' not in town.commands.entries)
	choose('全局大地图')
	arrive('鸣坂本町')
	assert(town.world == district and town.player == Plan.STATION and town.minimap.district == Plan.HONMACHI)
	assert(town.saves.save_manual() == '已手动保存')
	var saved = town.journal.load_slot('manual')
	assert(saved.positions[1] == Plan.STATION and saved.wild.items['蜂蜜'] == 3)
	town.pad.press(JOY_BUTTON_LEFT_STICK)
	town.pad.press(JOY_BUTTON_BACK)
	assert(town.atlas.world_view and town.atlas.visible)
	town.pad.press(JOY_BUTTON_A)
	assert(town.precinct.active and town.wild == wild and wild.count('蜂蜜') == 3)
	town.free()
	var before = {}
	for slot in ['manual','auto','manual.bak','auto.bak','current']:
		if FileAccess.file_exists(prefix+slot): before[slot] = FileAccess.get_sha256(prefix+slot)
	mount(preload('res://street_visit.tscn'),prefix)
	assert(not town.persistence and not town.wild and Plan.zone(town.player) == 0)
	tap(KEY_TAB)
	assert('返回春日手帐' in town.commands.entries and '保存与读取' not in str(town.commands.entries))
	assert(town.commands.heading.text == '街区手帐')
	choose('画质设置')
	assert('画质设置' in town.commands.heading.text)
	tap(KEY_ESCAPE)
	choose('全局大地图')
	arrive('北山')
	assert(town.precinct.active and not town.persistence and not town.wild.count('蜂蜜'))
	town.wild.give('蜂蜜')
	tap(KEY_F5)
	assert(not town.commands.visible)
	tap(KEY_TAB)
	assert('返回春日手帐' in town.commands.entries and '保存与读取' not in str(town.commands.entries))
	tap(KEY_ESCAPE)
	tap(KEY_M)
	choose('全局大地图')
	arrive('鸣坂本町')
	assert(town.player == Plan.STATION and not town.wild and not town.persistence)
	tap(KEY_M)
	tap(KEY_TAB)
	assert(town.minimap.district == 0 and not town.atlas.world_view)
	assert(town.atlas.global_map.is_visible_in_tree())
	town.atlas.global_map.pressed.emit()
	assert(town.atlas.world_view and town.atlas.return_title.is_visible_in_tree())
	town.atlas.choices[town.atlas.labels.find('四小区')].pressed.emit()
	assert(town.player == Plan.START and not town.persistence)
	town.finish_entry()
	town.player = Vector2(179.9,71)
	town.walk(Vector2.RIGHT,.1)
	assert(town.player.x > 180 and town.entry_time < 0)
	tap(KEY_TAB)
	choose('全局大地图')
	arrive('北山')
	assert(town.wild.count('蜂蜜') == 1 and not town.persistence)
	town.saves.tick(180)
	assert(not town.saves.autosave() and town.saves.save_manual() != '已手动保存')
	town.free()
	for slot in ['manual','auto','manual.bak','auto.bak','current']:
		if slot in before:
			assert(FileAccess.get_sha256(prefix+slot) == before[slot])
			DirAccess.remove_absolute(prefix+slot)
		else: assert(not FileAccess.file_exists(prefix+slot))
	print('Travel: four regions, keyboard, controller, atlas buttons, persistent and isolated preview round trips OK')
	quit()
