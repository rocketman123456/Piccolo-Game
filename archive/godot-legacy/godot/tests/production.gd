extends RefCounted

const Fields = preload('res://fields.gd')
const Bag = preload('res://bag.gd')

func run():
	_stages()
	_processing()
	_pasture()

func _stages():
	var town = preload('res://tests/fixture.gd').new()
	town.persistence = false
	Engine.get_main_loop().root.add_child(town)
	var farm = town.farm
	var works = farm.facilities
	works.build(farm,'well')
	var stock = farm.bag.stock
	works.build(farm,'sprinkler')
	assert('sprinkler' not in works.built and farm.bag.stock == stock)
	assert(farm.overview().dry > 0 and farm.overview().ripe > 0)
	var legacy = farm.snapshot()
	legacy.facilities.built.sprinkler = true
	var restored = Fields.new()
	restored.restore(legacy)
	assert(restored.overview().dry == 0)
	farm.new_day(1,'晴','春')
	works.build(farm,'sprinkler')
	assert(farm.overview().dry == 0)
	farm.new_day(6,'晴','春')
	works.build(farm,'recycler')
	assert('recycler' not in works.built)
	works.build(farm,'compost')
	works.build(farm,'recycler')
	works.scraps = 4
	farm.new_day(7,'晴','春')
	var remaining = works.scraps
	assert(farm.overview().processing == 1)
	farm.new_day(9,'晴','春')
	assert(works.scraps == remaining and farm.overview().ready == 2)
	works.collect_all(town)
	farm.new_day(10,'晴','春')
	assert(works.scraps == remaining-2 and farm.overview().processing == 1)
	town.free()

func _processing():
	var town = preload('res://tests/fixture.gd').new()
	town.persistence = false
	Engine.get_main_loop().root.add_child(town)
	town.set_process(false)
	town.set_physics_process(false)
	var farm = town.farm
	var kitchen = town.life.kitchen
	town.player = kitchen.FERMENT+Vector2.DOWN*.6
	var works = farm.facilities
	var bag = farm.bag
	for id in ['hive','rack','ferment','nursery']: works.build(farm,id)
	bag.give(Bag.RADISH,1,2)
	bag.give(Bag.CARROT,1)
	works._process_batch(bag,'rack',Bag.RADISH)
	works._process_batch(bag,'nursery',Bag.CARROT)
	farm.new_day(3,'雨','春')
	assert(farm.overview().ready == 3 and farm.overview().processing == 1)
	var free = bag.backpack.count(-1)
	bag.give(Bag.COAT,free-1)
	works.collect_all(town)
	assert(bag.items[Bag.HONEY] == 1 and farm.overview().ready == 2)
	bag.take(Bag.COAT,free-1)
	farm.new_day(4,'晴','春')
	works.collect_all(town)
	works.collect_all(town)
	assert(bag.items[Bag.DRIED] == 1 and bag.items[Bag.CARROT_SEED] == 8)
	assert(bag.carried.stacks[bag.find_slot(Bag.DRIED)].quality == 2)
	var honey = bag.carried.stacks[bag.find_slot(Bag.HONEY)]
	honey.locked = true
	kitchen.menu(town)
	town.commands.list.get_child(1).pressed.emit()
	assert(bag.items[Bag.DRIED] == 1 and not works.batches)
	honey.locked = false
	town.key(KEY_ENTER)
	town.key(KEY_ESCAPE)
	farm.new_day(5,'晴','春')
	farm.restore(bytes_to_var(var_to_bytes(farm.snapshot())))
	works.collect_all(town)
	assert(not bag.items[Bag.PICKLES] and not bag.items[Bag.DRIED])
	farm.new_day(6,'晴','春')
	town.player = Vector2.ZERO
	works.collect_all(town)
	assert(not bag.items[Bag.PICKLES] and works.batches.ferment.ready)
	town.player = kitchen.FERMENT+Vector2.DOWN*.6
	works.collect_all(town)
	assert(bag.items[Bag.PICKLES] == 2)
	bag.give(Bag.EGG,1)
	bag.give(Bag.MILK,1)
	kitchen.menu(town)
	town.commands.list.get_child(2).pressed.emit()
	town.key(KEY_ESCAPE)
	farm.new_day(8,'晴','春')
	works.collect_all(town)
	assert(bag.items[Bag.MEAL] == 2 and bag.items[Bag.PICKLES] == 1)
	assert(bag.carried.stacks[bag.find_slot(Bag.MEAL)].quality == 1)
	town.free()

func _pasture():
	var town = preload('res://tests/fixture.gd').new()
	town.persistence = false
	Engine.get_main_loop().root.add_child(town)
	town.set_process(false)
	town.set_physics_process(false)
	var bag = town.bag
	var pasture = town.life.pasture
	bag.earn(520,'牧场资金')
	pasture.adopt(town,Bag.MILK)
	pasture.adopt(town,Bag.EGG)
	bag.give(Bag.FEED,2)
	pasture.feed_all(town)
	assert(pasture.overview().feed == 2 and bag.items[Bag.FEED] == 1)
	bag.give(Bag.FEED,3)
	pasture.feed_all(town)
	pasture.feed_all(town)
	assert(not pasture.overview().hungry and bag.items[Bag.FEED] == 2)
	town.sleep_night()
	var free = bag.backpack.count(-1)
	bag.give(Bag.COAT,free-1)
	pasture.collect_all(town)
	assert(bag.items[Bag.EGG] == 1 and pasture.overview().ready == 1)
	bag.take(Bag.COAT,free-1)
	pasture.collect_all(town)
	assert(bag.items[Bag.MILK] == 1 and not pasture.overview().ready)
	town.advance(2*1440)
	var works = town.farm.facilities
	works.build(town.farm,'granary')
	works.build(town.farm,'feeder')
	bag.granary.add(Bag.FEED,3)
	bag.granary.stacks[0].locked = true
	town.sleep_night()
	assert(pasture.overview().feed == 3 and bag.items[Bag.FEED] == 2)
	bag.granary.stacks[0].locked = false
	town.sleep_night()
	assert(not pasture.overview().hungry and not bag.granary.counts[Bag.FEED])
	town.sleep_night()
	assert(pasture.overview().ready == 2 and pasture.overview().hungry == 2)
	town.free()
