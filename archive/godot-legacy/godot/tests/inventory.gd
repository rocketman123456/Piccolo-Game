extends RefCounted

const Bag = preload('res://bag.gd')

func run():
	stack_and_sale()
	locked_stacks()
	refund_space()
	tools_and_save()
	capacity_and_trade()
	construction_stock()
	containers()
	gathering()

func gathering():
	var bag = Bag.new()
	bag.equip(bag.find_slot(Bag.BASKET))
	bag.tool_level[Bag.BASKET] = 2
	bag.gather(3)
	assert(bag.items[Bag.FEED] == 3 and bag.items[Bag.BASKET] == Bag.USES-1)
	assert(bag.give(Bag.FEED,bag.carried.room(Bag.FEED,0)-2))
	var before = bag.snapshot()
	bag.gather(3)
	assert(bag.snapshot() == before)

func stack_and_sale():
	var bag = Bag.new()
	assert(bag.give(Bag.RADISH,103))
	assert(bag.give(Bag.RADISH,3,2))
	var pack = bag.carried
	var first = bag.find_slot(Bag.RADISH)
	assert(pack.stacks[first].count == 99 and pack.stacks[first+1].count == 4)
	pack.split(first,7)
	pack.swap(first+3,first+1)
	assert(pack.stacks[first+1].count == 11 and pack.slots[first+3] == -1)
	bag.move_items(bag.shipping,Bag.RADISH,false,-1,5,first+2)
	bag.move_items(bag.shipping,Bag.RADISH,false,2,7,first)
	assert(bag.sale_total() == 3*54+2*36)
	bag.shipping.stacks[5].locked = true
	assert(bag.give(Bag.RADISH,1,2))
	var before = bag.snapshot()
	bag.move_items(bag.shipping,Bag.RADISH,false,1,5,first+2)
	assert(bag.snapshot() == before)
	bag.shipping.sort_slots(3)
	bag.sell()
	assert(bag.coins == 72 and bag.shipping.stacks[5].quality == 2)
	assert(bag.sale_total() == 0 and bag.shipping.counts[Bag.RADISH] == 3)
	bag.shipping.stacks[5].locked = false
	bag.move_items(bag.shipping,Bag.RADISH,true,-1)
	assert(bag.items[Bag.RADISH] == 105 and pack.stacks[first+2].quality == 2)

func locked_stacks():
	var bag = Bag.new()
	var pack = bag.carried
	var seed = Bag.RADISH_SEED
	var slot = bag.find_slot(seed)
	var protected_stack = pack.stacks[slot]
	protected_stack.locked = true
	var before = bag.snapshot()
	pack.split(slot,3)
	pack.swap(slot,slot+1)
	pack.swap(slot+1,slot)
	bag.move_items(bag.storage,seed,false,-1)
	assert(bag.requirement('sow').contains('锁定'))
	assert(bag.take_one(seed) == -1 and not bag.trade({seed:1},{Bag.MEAL:1}))
	assert(bag.snapshot() == before)
	assert(bag.give(seed,2,1) and bag.take_one(seed) == 1)
	assert(not bag.take(seed,2) and pack.available(seed) == 1)
	pack.sort_slots(1)
	assert(is_same(pack.stacks[slot],protected_stack) and protected_stack.count == 8)
	var wood = bag.find_slot(Bag.WOOD)
	var reserved = pack.stacks[wood].count
	var usable = bag.stock.x-reserved
	pack.stacks[wood].locked = true
	bag.deposit(bag.storage,KEY_B)
	assert(bag.stock.x == reserved and bag.available_stock().x == usable)
	assert(not bag.change_stock(Vector3i(-usable-1,0,0)))
	assert(bag.change_stock(Vector3i(-usable,0,0)) and pack.stacks[wood].count == reserved)
	var axe = bag.find_slot(Bag.AXE)
	pack.stacks[axe].locked = true
	bag.equip(axe)
	bag.gather(0)
	assert(bag.stock.x == reserved+Bag.YIELD.x and pack.stacks[wood].count == reserved)
	assert(pack.stacks[axe].durability == Bag.USES-1 and pack.stacks[axe].locked)
	bag.move_items(bag.storage,Bag.AXE,false,1)
	assert(bag.find_slot(Bag.AXE) == axe and bag.storage.counts[Bag.AXE] == 0)

func refund_space():
	var bag = Bag.new()
	bag.equip(bag.backpack.rfind(Bag.WOOD))
	var active = bag.carried.active
	assert(bag.give(Bag.COAT,bag.backpack.count(-1)))
	assert(bag.storage.add(Bag.COAT,bag.storage.slots.size()))
	bag.carried.stacks[bag.find_slot(Bag.GLASS)].locked = true
	var before = bag.snapshot()
	# Paying the active 21-stack frees one slot. Stone has 39 spare places;
	# locked glass cannot accept refunds, so the two refunds compete for it.
	var fits = Vector3i(-21,39,99)
	for delta in [Vector3i(-20,39,1),Vector3i(-21,40,1),Vector3i(-21,39,100)]:
		assert(not bag.can_change_stock(delta) and not bag.change_stock(delta))
	assert(bag.can_change_stock(fits))
	assert(bag.snapshot() == before and is_same(active,bag.carried.active))
	assert(bag.change_stock(fits) and bag.stock == Vector3i(99,99,111))
	assert(bag.available_stock() == Vector3i(99,99,99))

func tools_and_save():
	var bag = Bag.new()
	assert(bag.give(Bag.AXE,1))
	bag.equip(bag.backpack.rfind(Bag.AXE))
	assert(bag.wear(Bag.AXE,17))
	bag.sort_slots(1)
	var saved = bag.snapshot()
	bag.repair(Bag.AXE)
	bag.restore(bytes_to_var(var_to_bytes(saved)))
	assert(bag.items[Bag.AXE] == 23)
	bag.move_items(bag.storage,Bag.AXE,false,1)
	assert(bag.items[Bag.AXE] == Bag.USES and bag.storage.stacks[0].durability == 23)
	bag.move_items(bag.storage,Bag.AXE,false,1)
	assert(bag.requirement('gather',0,Bag.AXE).contains('取回'))
	bag.move_items(bag.storage,Bag.AXE,true,1)
	assert(bag.items[Bag.AXE] == 23)
	assert(bag.wear(Bag.AXE,23))
	bag.move_items(bag.storage,Bag.AXE,false,1)
	bag.storage.sort_slots()
	var broken = 0 if bag.storage.stacks[0].durability == 0 else 1
	bag.move_items(bag.storage,Bag.AXE,true,1,-1,broken)
	assert(bag.carried.stacks[bag.find_slot(Bag.AXE)].durability == 0)
	bag.restore(saved)
	assert(bag.snapshot() == saved)

func capacity_and_trade():
	var bag = Bag.new()
	var free = bag.backpack.count(-1)
	assert(bag.give(Bag.MEAL,20*free))
	var saved = bag.snapshot()
	assert(not bag.give(Bag.MEAL,1))
	assert(not bag.trade({Bag.CARROT_SEED:6},{Bag.PICKLES:21}))
	assert(saved == bag.snapshot())
	assert(bag.trade({Bag.CARROT_SEED:6},{Bag.PICKLES:20}))
	assert(bag.items[Bag.CARROT_SEED] == 0 and bag.items[Bag.PICKLES] == 20)
	assert(bag.expand() and bag.give(Bag.MILK,1))
	assert(bag.find_slot(Bag.MILK) == 24)

func construction_stock():
	var bag = Bag.new()
	bag.deposit(bag.storage,KEY_B)
	assert(bag.stock == Vector3i.ZERO and bag.available_stock() == Vector3i(120,60,12))
	var before = bag.snapshot()
	assert(not bag.change_stock(Vector3i(-120,-61,0)))
	assert(bag.snapshot() == before)
	var materials = bag.stock_snapshot()
	assert(bag.change_stock(Vector3i(-100,-5,1)))
	assert(bag.wear(Bag.HAMMER))
	assert(bag.available_stock() == Vector3i(20,55,13))
	bag.restore_stock(materials)
	assert(bag.snapshot() == before)

func containers():
	var bag = Bag.new()
	bag.move_items(bag.granary,Bag.RADISH_SEED,false,-1)
	assert(bag.items[Bag.RADISH_SEED] == 0 and bag.granary.counts[Bag.RADISH_SEED] == 8)
	bag.move_items(bag.fridge,Bag.WOOD,false,1)
	bag.move_items(bag.wardrobe,Bag.STONE,false,1)
	assert(bag.stock == Vector3i(120,60,12))
	assert(bag.give(Bag.EGG,10,1))
	bag.move_items(bag.fridge,Bag.EGG,false,1)
	bag.deposit(bag.fridge,KEY_G)
	assert(bag.fridge.counts[Bag.EGG] == 10 and bag.items[Bag.EGG] == 0)
	assert(not bag.give(Bag.WALL,1))
	assert(bag.give(Bag.CARROT_SEED,1,2))
	for i in bag.backpack.size():
		if bag.backpack[i] == Bag.CARROT_SEED and bag.carried.stacks[i].quality == 2: bag.equip(i)
	assert(bag.take_one(Bag.CARROT_SEED) == 2)
	assert(bag.take_one(Bag.CARROT_SEED) == 0)
	assert(bag.take_one(Bag.RADISH_SEED) == -1)
