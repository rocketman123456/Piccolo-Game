extends RefCounted

const Bag = preload('res://bag.gd')
const Cabin = preload('res://cabin.gd')

func run():
	var town = preload('res://tests/fixture.gd').new()
	town.persistence = false
	Engine.get_main_loop().root.add_child(town)
	town.set_process(false)
	town.set_physics_process(false)
	var bag = town.bag
	bag.earn(3000,'经营资金')
	assert(town.open_chest(bag.storage) == '已离开箱子' and not town.pack.visible)
	town.life.interact(town,Cabin.Piece.new(Cabin.FRIDGE,Vector2i.ZERO))
	assert(town.pack.visible and town.pack.chest == bag.fridge)
	town.key(KEY_ESCAPE)
	town.life.interact(town,Cabin.Piece.new(Cabin.CABINET,Vector2i.ZERO))
	_choose(town,'打开衣柜')
	assert(town.pack.visible and town.pack.chest == bag.wardrobe)
	town.key(KEY_ESCAPE)
	town.farm.facilities.build(town.farm,'granary')
	town.key(KEY_U)
	_choose(town,'粮仓')
	assert(town.pack.visible and town.pack.chest == bag.granary)
	town.key(KEY_ESCAPE)
	_market(town)
	_pasture(town)
	_kitchen(town)
	_fair_and_story(town)
	var facilities = town.farm.facilities
	facilities.build(town.farm,'shed')
	facilities.build(town.farm,'well')
	var wood = bag.available_stock().x
	bag.wear(Bag.AXE)
	town.key(KEY_U)
	_choose(town,'农具棚')
	_choose(town,'修理手斧')
	assert(bag.items[Bag.AXE] == Bag.USES and bag.available_stock().x == wood-1)
	_choose(town,'修理手斧')
	town.key(KEY_ESCAPE)
	town.key(KEY_ESCAPE)
	assert(bag.available_stock().x == wood-1)
	bag.wear(Bag.CAN)
	town.key(KEY_U)
	_choose(town,'水井')
	assert(bag.items[Bag.CAN] == Bag.USES and bag.available_stock().x == wood-1)
	bag.wear(Bag.AXE)
	bag.wear(Bag.HOE)
	assert(bag.give(Bag.MEAL,1))
	var meals = bag.items[Bag.MEAL]
	assert(bag.give(Bag.HOE,1))
	var spare = bag.carried.stacks[bag.backpack.rfind(Bag.HOE)]
	spare.durability = 0
	town.life.interact(town,Cabin.Piece.new(Cabin.TABLE,Vector2i.ZERO))
	_choose(town,'吃便当')
	assert(bag.items[Bag.MEAL] == meals-1 and bag.items[Bag.AXE] == Bag.USES and bag.items[Bag.HOE] == Bag.USES)
	assert(spare.durability == Bag.USES)
	town.free()

func _choose(town,label: String):
	for button in town.commands.list.get_children():
		if button.text.begins_with(label):
			button.pressed.emit()
			return
	assert(false,'找不到经营选项：'+label)

func _market(town):
	var life = town.life
	var bag = town.bag
	var commands = town.commands
	town.key(KEY_N)
	_choose(town,'田中')
	_choose(town,'草莓种')
	_choose(town,'购买 草莓种 ×5')
	assert(bag.items[Bag.STRAWBERRY_SEED] == 5 and bag.coins == 2675)
	assert(commands.visible and commands.index == 1 and commands.heading.text.contains('¥2675'))
	assert(commands.feedback.text.contains('购入'))
	bag.coins = 0
	town.key(KEY_ENTER)
	assert(commands.visible and commands.index == 1 and commands.feedback.text.contains('余额不足'))
	assert(bag.items[Bag.STRAWBERRY_SEED] == 5 and bag.coins == 0)
	bag.coins = 2675
	town.key(KEY_ESCAPE)
	var selected = commands.list.get_child(commands.index).text
	assert(selected.begins_with('草莓种') and selected.contains('随身5'))
	_choose(town,'返回')
	assert(commands.heading.text.begins_with('鸣坂经营') and commands.heading.text.contains('¥2675'))
	town.key(KEY_ESCAPE)
	assert(not commands.visible)
	var capacity = bag.backpack.size()
	life._expand(bag)
	assert(bag.backpack.size() == capacity+8)
	bag.move_items(bag.storage,Bag.STONE,false,-1)
	var stock = bag.available_stock()
	life._upgrade(town,Bag.CAN)
	assert(bag.tool_level[Bag.CAN] == 1 and bag.available_stock().y == stock.y-3)
	life._upgrade(town,Bag.CAN)
	var coins = bag.coins
	life._upgrade(town,Bag.CAN)
	assert(bag.tool_level[Bag.CAN] == 2 and bag.coins == coins)
	bag.give(Bag.RADISH,4)
	town.key(KEY_N)
	_choose(town,'农协')
	_choose(town,'卖货箱明细')
	town.key(KEY_ENTER)
	assert(commands.heading.text.begins_with('农协'))
	_choose(town,'蔬果店')
	assert(commands.list.get_child(commands.index).text.contains('已交付'))
	town.key(KEY_ENTER)
	assert(commands.feedback.text == '今天已交付')
	assert(bag.coins == coins+144 and bag.items[Bag.RADISH] == 2)
	town.key(KEY_ESCAPE)
	assert(commands.heading.text.begins_with('鸣坂经营'))
	_choose(town,'旧货店')
	_choose(town,'朱提灯')
	_choose(town,'查看祭典纪念品')
	town.key(KEY_ESCAPE)
	assert(commands.heading.text.begins_with('鸣坂经营'))
	_choose(town,'收支账本')
	town.key(KEY_ENTER)
	assert(commands.heading.text.begins_with('鸣坂经营') and commands.index == 9)
	town.key(KEY_ESCAPE)
	assert(not commands.visible)

func _pasture(town):
	var life = town.life
	var pasture = life.pasture
	var bag = town.bag
	pasture.adopt(town,Bag.MILK)
	bag.give(Bag.FEED,5)
	pasture.feed(town,Bag.MILK)
	pasture.feed(town,Bag.MILK)
	assert(bag.items[Bag.FEED] == 3)
	var data = bytes_to_var(var_to_bytes(life.snapshot()))
	town.sleep_night()
	pasture.collect(town,Bag.MILK)
	assert(bag.items[Bag.MILK] == 1)
	bag.take(Bag.MILK,1)
	life.restore(data)
	life.new_day(town)
	town.sleep_night()
	assert(pasture.stalls[Bag.MILK].ready == 1)
	var free = bag.backpack.count(-1)
	bag.give(Bag.COAT,free)
	var before = bag.coins
	life._buy(bag,{Bag.TOMATO_SEED:1},30)
	pasture.collect(town,Bag.MILK)
	assert(bag.coins == before and not bag.items[Bag.MILK] and not bag.items[Bag.TOMATO_SEED])
	bag.take(Bag.COAT,free)
	pasture.collect(town,Bag.MILK)
	assert(bag.items[Bag.MILK] == 1 and pasture.stalls[Bag.MILK].ready == 0)

func _kitchen(town):
	var bag = town.bag
	bag.fridge.add(Bag.CARROT,1)
	var free = bag.backpack.count(-1)
	bag.give(Bag.COAT,free)
	preload('res://tests/kitchen.gd').build_stove(town)
	town.use_house(town.cabin.nearby(town.player))
	for i in 2:
		_choose(town,'白萝卜×1 + 胡萝卜')
		assert(town.commands.visible and town.commands.heading.text.begins_with('燃气灶'))
		if not i:
			assert(bag.fridge.counts[Bag.CARROT] == 1 and bag.items[Bag.RADISH] == 2)
			bag.take(Bag.COAT,free)
	assert(not bag.fridge.counts[Bag.CARROT] and bag.items[Bag.RADISH] == 1 and bag.items[Bag.MEAL] == 1)
	town.key(KEY_ESCAPE)

func _fair_and_story(town):
	var life = town.life
	var bag = town.bag
	bag.give(Bag.CARROT,2)
	life._enter(town,Bag.MILK)
	assert(bag.items[Bag.MILK] == 1 and 'lantern' not in bag.unlocked)
	town.advance((7-town.today())*1440)
	life._enter(town,Bag.MILK)
	life._enter(town,Bag.RADISH)
	assert(not bag.items[Bag.MILK] and bag.items[Bag.RADISH] == 1 and 'lantern' in bag.unlocked)
	town.key(KEY_N)
	_choose(town,'商店街')
	for who in ['奈绪','源叔','秋']:
		_choose(town,who)
		assert(town.commands.visible)
	town.key(KEY_ESCAPE)
	town.key(KEY_ESCAPE)
	life._gate(town)
	assert('torii' not in bag.unlocked)
	town.story.state = 'home'
	life._gate(town)
	life._gate(town)
	assert('torii' in bag.unlocked and town.story.clues.size() == 1)
	var data = bytes_to_var(var_to_bytes(town.story.snapshot()))
	town.story.clues.clear()
	town.story.restore(data)
	assert(town.story.clues[0].contains('鸟居'))
