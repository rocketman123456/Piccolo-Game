extends RefCounted

const Bag = preload('res://bag.gd')
const Supplies = preload('res://tests/field_supplies.gd')

func run():
	harvest_and_regrow()
	forest_cycle()
	failed_attempts()
	upgraded_yields()

func harvest_and_regrow():
	var world = Supplies.new()
	var bag = Bag.new()
	var saved
	for i in world.POINTS.size():
		var p = world.POINTS[i]
		assert(world.nearby(p) == i)
		if world.type_at(i) != Supplies.GRASS:
			assert(world.blocked(p,p+Vector2.RIGHT))
			assert(not world.blocked(p+Vector2.RIGHT*.08,p))
		var kind = world.type_at(i)
		var tool = Bag.GATHER_TOOLS[kind]
		var item = Bag.FEED if kind == 3 else Bag.MATERIALS[kind]
		bag.equip(bag.find_slot(tool))
		var uses = bag.items[tool]
		var before = bag.items[item]
		world.collect(bag,i)
		assert(world.last_success and world.nearby(p) == -1)
		assert(bag.items[item] == before+(1 if kind == 3 else Bag.YIELD[kind]))
		assert(bag.items[tool] == uses-1)
		var after = bag.snapshot()
		world.collect(bag,i)
		assert(not world.last_success and after == bag.snapshot())
		if i == 0: saved = world.snapshot()
	world.restore(bytes_to_var(var_to_bytes(saved)))
	assert(not world.new_day(0))
	assert(world.nearby(world.POINTS[0]) == -1 and world.nearby(world.POINTS[1]) == 1)
	assert(not world.new_day(1) and world.stage(0) == 0)
	assert(world.new_day(2) and world.stage(0) == world.SPROUT_DAY and not world.available(0))
	assert(world.new_day(4) and world.stage(0) == world.SAPLING_DAY and not world.available(0))
	assert(world.new_day(6) and world.nearby(world.POINTS[0]) == 0)
	world.restore(saved)
	assert(world.nearby(world.POINTS[0]) == -1)

func forest_cycle():
	var world = Supplies.new()
	world.rng.seed = 1996
	var bag = Bag.new()
	var p = world.points[0]
	var player = Vector2(-18,9)
	var initial = world.total(world.TREE)
	world.restore({day=1,depleted={p:true,world.points[1]:true}})
	world.new_day(2)
	assert(world.root_nearby(p) == 0 and not world.available(0) and world.available(1))
	world.uproot(bag,0)
	assert(not world.last_success and world.blocked(p,p+Vector2.RIGHT))
	bag.equip(bag.find_slot(Bag.AXE))
	world.uproot(bag,0)
	assert(world.last_success and not world.blocked(p,p+Vector2.RIGHT))
	assert(world.total(world.TREE) == initial-1)
	var i = world.points.size()
	world.new_day(3,player)
	var seedling = world.points[i]
	assert(world.stage(i) == world.SPROUT_DAY and not world.available(i))
	assert(seedling.distance_to(player) >= 2 and world.blocked(seedling,seedling+Vector2.RIGHT))
	for path in world.Field.TRAILS: assert(not path.grow(.7).has_point(seedling))
	for other in world.POINTS: assert(seedling.distance_to(other) >= 2)
	var saved = world.snapshot()
	world.new_day(7,player)
	assert(world.nearby(seedling) == i)
	world.collect(bag,i)
	assert(world.last_success)
	world.restore(bytes_to_var(var_to_bytes(saved)))
	assert(world.points[i] == seedling and not world.available(i) and world.root_nearby(seedling) == i)
	assert(not world.blocked(p,p+Vector2.RIGHT) and world.root_nearby(p) == -1)
	world.new_day(30,player)
	assert(world.total(world.TREE) == initial+2 and world.nearby(p) == -1)
	world.collect(bag,i)
	world.new_day(33,player)
	assert(world.total(world.TREE) == initial+2 and world.remaining(world.TREE) == initial+1)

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
		world.new_day(level*world.MATURE_DAY)
