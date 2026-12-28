extends RefCounted

const Bag = preload('res://bag.gd')
const Supplies = preload('res://supplies.gd')

func run():
	harvest_and_regrow()
	failed_attempts()
	upgraded_yields()

func harvest_and_regrow():
	var world = Supplies.new()
	var bag = Bag.new()
	var approaches = []
	for i in world.POINTS.size():
		var p = world.POINTS[i].clamp(Vector2(-7.5,-5.4),Vector2(7.45,5))
		assert(world.nearby(p) == i)
		approaches.append(p)
	var saved
	for i in approaches.size():
		var kind = world.type_at(i)
		var tool = Bag.GATHER_TOOLS[kind]
		var item = Bag.FEED if kind == 3 else Bag.MATERIALS[kind]
		bag.equip(bag.find_slot(tool))
		var uses = bag.items[tool]
		var before = bag.items[item]
		world.collect(bag,i)
		assert(world.last_success and world.nearby(approaches[i]) == -1)
		assert(bag.items[item] == before+(1 if kind == 3 else Bag.YIELD[kind]))
		assert(bag.items[tool] == uses-1)
		var after = bag.snapshot()
		world.collect(bag,i)
		assert(not world.last_success and after == bag.snapshot())
		if i == 0: saved = world.snapshot()
	world.restore(bytes_to_var(var_to_bytes(saved)))
	assert(not world.new_day(0))
	assert(world.nearby(approaches[0]) == -1 and world.nearby(approaches[1]) == 1)
	assert(world.new_day(1) and world.nearby(approaches[0]) == 0)
	world.restore(saved)
	assert(world.nearby(approaches[0]) == -1)

func failed_attempts():
	var world = Supplies.new()
	var bag = Bag.new()
	world.collect(bag,0)
	assert(not world.last_success and world.nearby(world.POINTS[0]) == 0)
	bag.equip(bag.find_slot(Bag.AXE))
	bag.wear(Bag.AXE,Bag.USES)
	var before = bag.snapshot()
	world.collect(bag,0)
	assert(not world.last_success and bag.snapshot() == before)
	bag.equip(bag.find_slot(Bag.BASKET))
	assert(bag.give(Bag.MEAL,20*bag.backpack.count(-1)))
	before = bag.snapshot()
	world.collect(bag,3)
	assert(not world.last_success and bag.snapshot() == before)
	assert(bag.take(Bag.MEAL,20))
	world.collect(bag,3)
	assert(world.last_success and bag.items[Bag.FEED] == 1)

func upgraded_yields():
	var world = Supplies.new()
	var bag = Bag.new()
	for level in [1,2]:
		var before = bag.stock
		var feed = bag.items[Bag.FEED]
		for i in 4:
			var tool = Bag.GATHER_TOOLS[i]
			bag.tool_level[tool] = level
			bag.equip(bag.find_slot(tool))
			world.collect(bag,i)
		assert(bag.stock-before == Bag.YIELD+Vector3i(6,4,2)*level)
		assert(bag.items[Bag.FEED]-feed == 1+level)
		world.new_day(level)
