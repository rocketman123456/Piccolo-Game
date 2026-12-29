extends RefCounted

const Bag = preload('res://bag.gd')
const Cabin = preload('res://cabin.gd')

func run():
	var town = preload('res://tests/fixture.gd').new()
	town.persistence = false
	Engine.get_main_loop().root.add_child(town)
	town.set_process(false)
	town.set_physics_process(false)
	var life = town.life
	var bag = town.bag
	var plan = life.planner
	var old = life.snapshot()
	for k in ['planner','visits','banquet','archive_solved']: old.erase(k)
	life.restore(old)
	var original = bag.snapshot()
	original.erase('flow')
	bag.restore(original)
	assert(plan.reports.is_empty() and bag.flow == Vector2i.ZERO)
	town.key(town.controls.TODAY)
	assert(town.commands.heading.text.contains('今日概览'))
	town.commands.list.get_child(7).pressed.emit()
	for i in 7: assert(town.commands.entries[i].contains(town.weather(i)))
	town.key(KEY_ESCAPE)
	town.key(KEY_ESCAPE)
	plan.track(town,1)
	assert(bag.give(Bag.CARROT,1,0) and bag.give(Bag.CARROT,1,2))
	var special
	for s in bag.carried.stacks:
		if s and s.id == Bag.CARROT and s.quality == 2: special = s
	special.locked = true
	var coins = bag.coins
	life._premium(town,Bag.CARROT,1,200)
	assert(bag.coins == coins and not life.completed.has(6))
	special.locked = false
	assert(bag.give(Bag.CARROT,1,1))
	for i in 2: town.run_option(life._premium.bind(town,Bag.CARROT,1,200))
	town.step(0)
	assert(town.hud.mission.text.contains('1 / 5'))
	assert(bag.coins == coins+200 and bag.carried.available(Bag.CARROT,2) == 1 and bag.carried.available(Bag.CARROT) >= 2)
	bag.earn(-30,'种苗')
	town.advance(7*1440)
	assert(plan.reports.size() == 7 and plan.reports[6].flow == Vector2i(200,30))
	assert(plan.reports[6].orders == 1 and plan.reports[0].flow == Vector2i.ZERO and bag.flow == Vector2i.ZERO)
	preload('res://tests/kitchen.gd').build_stove(town)
	for id in [Bag.DRIED,Bag.PICKLES,Bag.EGG]: assert(bag.fridge.add(id,1))
	bag.fridge.stacks[0].locked = true
	life.kitchen.menu(town)
	town.key(KEY_ENTER)
	assert(bag.items[Bag.MEAL] == 0 and bag.fridge.available(Bag.EGG) == 1)
	bag.fridge.stacks[0].locked = false
	town.key(KEY_ENTER)
	assert(bag.items[Bag.MEAL] == 3 and bag.fridge.available(Bag.EGG) == 0)
	town.key(KEY_ESCAPE)
	assert(bag.give(Bag.HONEY,2))
	life.feast(town)
	life.feast(town)
	assert(life.friendship == [1,1,1])
	town.load_area(true)
	for i in 3:
		town.player = town.story.point(town.story.NAMES[i])
		life.visit(town,i)
		life.visit(town,i)
		assert(life.visits[i] == 1)
		life.friendship[i] = 3
		life.visit(town,i)
	town.story.state = 'home'
	town.load_area(false)
	var lamp = Cabin.Piece.new(Cabin.LAMP,Vector2i.ZERO)
	town.cabin.parts.append(lamp)
	lamp.opened = true
	life.develop(town)
	assert(not life.archive_solved)
	lamp.opened = false
	coins = bag.coins
	life.develop(town)
	life.restore(bytes_to_var(var_to_bytes(life.snapshot())))
	life.develop(town)
	assert(life.archive_solved and bag.coins == coins+600 and plan.goal == 1 and plan.reports.size() == 7)
	assert(town.story.clues.back().contains('分校合影'))
	town.free()
