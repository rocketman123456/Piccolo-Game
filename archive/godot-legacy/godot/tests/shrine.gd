extends RefCounted

func choose(town,part: String):
	var menu = town.commands
	assert(menu.visible)
	for i in menu.entries.size():
		if part in menu.entries[menu.index]:
			town.key(KEY_ENTER)
			return
		town.key(KEY_DOWN)
	assert(false,part)

func run():
	var town = preload('res://tests/fixture.gd').new()
	town.persistence = false
	Engine.get_main_loop().root.add_child(town)
	var shrine = town.shrine
	var bag = town.bag
	var initial = town.journal.capture(town)
	town.minimap.guide('神社',shrine.ALTAR)
	town.minimap.advance(30.0)
	assert(shrine.near(town.player))
	town.step(0)
	assert('供奉板' not in town.hud.action.text and town.shrine_layer.lamps.is_empty())
	var original = bag.stock
	var p = town.precinct
	town.key(KEY_SPACE)
	assert(p.active and town.player == p.SPAWN and not town.commands.visible)
	town.key(KEY_M)
	town.key(KEY_R)
	choose(town,'绘马架')
	assert(p.nearby() == '绘马架')
	town.key(KEY_F)
	choose(town,'供奉板')
	assert(p.nearby() == '供奉板' and town.commands.visible and town.house_layer.lamps.is_empty())
	assert(town.cabin.altar.finish == 1 and town.cabin.is_protected(town.cabin.altar))
	town.key(KEY_DOWN)
	town.key(KEY_ENTER)
	assert('请先完成' in town.commands.feedback.text and bag.stock == original)
	town.key(KEY_UP)
	town.key(KEY_ENTER)
	assert(not town.commands.visible and shrine.stage == 1 and bag.stock == original-Vector3i(12,6,0))
	var planner = town.life.planner
	assert('重挂铃绳' in planner.track(town,planner.GOALS.find('北山神社')))
	bag.give(bag.RADISH,3)
	bag.give(bag.CARROT,2)
	var carrots = bag.carried.stacks[bag.find_slot(bag.CARROT)]
	carrots.locked = true
	town.key(KEY_SPACE)
	town.key(KEY_ENTER)
	assert('供品不足' in town.commands.feedback.text and bag.items[bag.RADISH] == 3 and shrine.stage == 1)
	town.key(KEY_ESCAPE)
	carrots.locked = false
	town.key(KEY_SPACE)
	town.key(KEY_ENTER)
	assert(shrine.stage == 2 and bag.items[bag.RADISH] == 0 and bag.items[bag.CARROT] == 0)
	var saved = town.journal.capture(town)
	town.journal.restore(town,initial)
	assert(shrine.stage == 0 and shrine.last_gift == -1 and bag.stock == original)
	town.journal.restore(town,saved)
	assert(p.nearby() == '供奉板' and shrine.stage == 2 and '点亮长明灯' in town.hud.action.text)
	town.key(KEY_SPACE)
	town.key(KEY_ENTER)
	assert('供品不足' in town.commands.feedback.text and bag.stock.z == original.z and shrine.stage == 2)
	town.key(KEY_ESCAPE)
	bag.give(bag.HONEY,1)
	town.key(KEY_SPACE)
	town.key(KEY_ENTER)
	assert(shrine.stage == 3 and bag.items[bag.HONEY] == 0 and bag.stock.z == original.z-4)
	town.minutes = 1200
	town.step(0)
	assert(town.cabin.altar.finish == 4 and town.house_layer.lamps.size() == 2 and town.house_layer.lamps[0].light_energy > 3)
	var before = bag.items[bag.FERTILIZER]
	town.key(KEY_M)
	town.key(KEY_R)
	choose(town,'北山山道')
	town.key(KEY_F)
	assert(not p.active and shrine.near(town.player) and town.shrine_layer.lamps.is_empty())
	town.key(KEY_F)
	assert(p.active and town.house_layer.lamps.size() == 2)
	var empty = bag.carried.stacks.count(null)
	assert(bag.give(bag.FEED,empty*99))
	town.key(KEY_M)
	town.key(KEY_R)
	choose(town,'供奉板')
	assert(p.nearby() == '供奉板')
	town.key(KEY_ENTER)
	assert('背包装不下' in town.commands.feedback.text and shrine.last_gift == -1)
	town.key(KEY_ESCAPE)
	town.key(KEY_ESCAPE)
	assert(bag.take(bag.FEED,99))
	town.key(KEY_SPACE)
	town.key(KEY_ENTER)
	town.key(KEY_ESCAPE)
	town.journal.restore(town,town.journal.capture(town))
	town.key(KEY_SPACE)
	town.key(KEY_ENTER)
	assert(bag.items[bag.FERTILIZER] == before+1 and '已经祈愿' in town.commands.feedback.text)
	town.key(KEY_ESCAPE)
	town.sleep_night()
	town.key(KEY_SPACE)
	town.key(KEY_ENTER)
	assert(bag.items[bag.FERTILIZER] == before+2)
	town.free()
