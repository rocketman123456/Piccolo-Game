extends RefCounted

const Bag = preload('res://bag.gd')
const Cabin = preload('res://cabin.gd')

static func build_stove(town):
	var cabin = town.cabin
	var outside = Vector2(0,1)
	town.precinct.active = false
	cabin.key(KEY_B,outside,0)
	for part in [[Cabin.BOARD,0],[Cabin.BOARD,4],[Cabin.STOVE,0]]:
		town.bag.equip(town.bag.slots.find(Bag.BOARD+part[0]))
		cabin.cursor = Vector2i(0,part[1])
		assert(cabin.key(KEY_F,outside,0) == '')
	cabin.key(KEY_B,outside,0)
	town.player = Cabin.ORIGIN+Vector2(.5,1.25)
	cabin.update_view(town.player)
	assert(cabin.nearby(town.player).kind == Cabin.STOVE)

func _choose(town,text: String):
	for button in town.commands.list.get_children():
		if button.text.contains(text):
			button.pressed.emit()
			return
	assert(false,'找不到食谱：'+text)

func run():
	var town = preload('res://tests/fixture.gd').new()
	town.persistence = false
	Engine.get_main_loop().root.add_child(town)
	town.set_process(false)
	town.set_physics_process(false)
	var kitchen = town.life.kitchen
	var bag = town.bag
	town.precinct.active = false
	town.player = kitchen.FERMENT
	assert(bag.give(Bag.RADISH,1) and bag.fridge.add(Bag.CARROT,1))
	kitchen.menu(town)
	town.key(KEY_ENTER)
	assert(town.commands.feedback.text.contains('胡萝卜') and bag.items[Bag.RADISH] == 1 and not bag.items[Bag.MEAL])
	assert(bag.give(Bag.CUCUMBER,1))
	_choose(town,'黄瓜×1')
	assert(bag.items[Bag.PICKLES] == 1 and not bag.items[Bag.CUCUMBER])
	town.key(KEY_ESCAPE)
	build_stove(town)
	var stove = town.player
	assert(bag.fridge.add(Bag.DRIED,1))
	kitchen.menu(town)
	town.player = Vector2.ZERO
	_choose(town,'→ 山菜汤')
	assert(not bag.items[Bag.SOUP] and bag.fridge.available(Bag.DRIED) == 1)
	town.key(KEY_ESCAPE)
	town.player = stove
	kitchen.menu(town)
	_choose(town,'→ 山菜汤')
	assert(bag.items[Bag.SOUP] == 1 and not bag.items[Bag.RADISH] and not bag.fridge.available(Bag.DRIED))
	assert(bag.give(Bag.EGG,1) and bag.fridge.add(Bag.EGG,1) and bag.give(Bag.HONEY,1))
	var egg = bag.carried.stacks[bag.find_slot(Bag.EGG)]
	egg.locked = true
	_choose(town,'→ 厚蛋烧')
	assert(town.commands.feedback.text.contains('解锁') and bag.fridge.available(Bag.EGG) == 1 and bag.items[Bag.HONEY] == 1)
	egg.locked = false
	town.key(KEY_ENTER)
	assert(bag.items[Bag.OMELET] == 1 and not bag.items[Bag.EGG] and not bag.fridge.available(Bag.EGG))
	assert(bag.give(Bag.POTATO,1) and bag.fridge.add(Bag.MILK,1))
	_choose(town,'→ 奶油炖菜×1')
	assert(bag.items[Bag.STEW] == 1 and not bag.fridge.available(Bag.CARROT))
	town.key(KEY_ESCAPE)
	var p = town.precinct
	p.active = true
	p.inside = true
	p.pos = p.HALL['御厨房']
	town.player = p.pos
	p.stage = p.ROOMS.find('御厨房')
	kitchen.shrine(town)
	assert(not town.commands.visible and town.notice.contains('修缮'))
	p.stage += 1
	assert(bag.give(Bag.RADISH,1) and bag.give(Bag.CARROT,1))
	p.interact(town)
	town.key(KEY_ENTER)
	assert(bag.items[Bag.MEAL] == 1 and not bag.items[Bag.RADISH])
	p.pos = p.HALL['正门']
	town.player = p.pos
	_choose(town,'山菜汤×1 + 厚蛋烧')
	assert(not bag.items[Bag.OFFERING] and bag.items[Bag.SOUP] == 1)
	p.pos = p.HALL['御厨房']
	town.player = p.pos
	town.key(KEY_ENTER)
	assert(bag.items[Bag.OFFERING] == 1 and not bag.items[Bag.SOUP] and not bag.items[Bag.OMELET] and not bag.items[Bag.PICKLES])
	town.free()
