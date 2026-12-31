extends RefCounted

const Supplies = preload('res://tests/field_supplies.gd')

func stair_corridor(town,turn):
	var c = town.cabin
	var outside = Vector2.ZERO
	var origin = Vector2i(8,8)
	var uphill = c.UPHILL[turn]
	var side = uphill.orthogonal()
	var center = c.ORIGIN+Vector2(12,12)*c.CELL
	var foot = center-uphill*1.125
	var head = center+uphill*1.125
	c.bag.give(c.bag.WOOD,40)
	c.key(KEY_B,outside,0)
	for layer in 2:
		for x in range(4,20,4):
			for y in range(4,20,4):
				if layer and x in [8,12] and y in [8,12]: continue
				assert(c.place(c.Piece.new(c.BOARD,Vector2i(x,y),0,layer),outside) == '')
		if layer:
			for wrong in [c.Piece.new(c.STAIRS,origin,(turn+2)%4,1),c.Piece.new(c.STAIRS,origin,turn,1,Vector2i(4,8)),c.Piece.new(c.STAIRS,origin+Vector2i(4,0),turn,1)]:
				assert(c.geometry_error(wrong,outside) != '')
		assert(c.place(c.Piece.new(c.STAIRS,origin,turn,layer),outside) == '')
	var lower = c.index.find_kind(origin,0,c.STAIRS)
	assert(c.demolition(lower,outside).error == '先拆除上层楼梯')
	assert(c.covers_exit(lower.exit_strip(true),1) and c.covers_exit(lower.exit_strip(false),1))
	assert(c.place(c.Piece.new(c.BOARD,c.cell_at(head)/4*4,0,2),outside) == '')
	c.key(KEY_B,outside,0)
	for hz in [30,60,120]:
		town.player = foot
		c.update_view(foot)
		var frames = ceili(2.25*hz/town.WALK_SPEED)
		for frame in frames: town.walk(uphill,2.25/(town.WALK_SPEED*frames))
		assert(c.storey==1 and not c.ramp and town.player.distance_to(head)<.001)
		town.minimap.guide('标记点',foot)
		for frame in 10*hz:
			if not town.minimap.route: break
			town.minimap.advance(1.0/hz)
		assert(not town.minimap.route and c.storey==0 and town.player.distance_to(foot)<.23)
	town.player = foot
	c.update_view(foot)
	for layer in 2:
		town.walk(uphill,2.25/town.WALK_SPEED)
		assert(c.storey == layer+1 and not c.ramp and town.player.is_equal_approx(head))
		if not layer:
			town.walk(side,1.375/town.WALK_SPEED)
			town.walk(-uphill,2.25/town.WALK_SPEED)
			town.walk(-side,1.375/town.WALK_SPEED)
			assert(c.storey == 1 and town.player.is_equal_approx(foot))
	town.minimap.guide('标记点',foot)
	town.minimap.advance(30.0)
	assert(c.storey == 0 and not c.ramp and town.player.distance_to(foot) < .23)

func run():
	for turn in 4:
		var scene = preload('res://tests/fixture.gd').new()
		scene.persistence = false
		Engine.get_main_loop().root.add_child(scene)
		stair_corridor(scene,turn)
		scene.free()
	var town = preload('res://tests/fixture.gd').new()
	town.persistence = false
	Engine.get_main_loop().root.add_child(town)
	var map = town.minimap
	var atlas = town.atlas
	var world = town.supplies
	var bag = town.bag
	var day = world.day
	var start = town.player
	assert(map.objective == '木材')
	# An interrupted trip must not leave the recommendation pinned to its start.
	atlas.open()
	atlas.key(KEY_ENTER)
	assert(map.route and map.target == '木材')
	atlas.open()
	atlas.key(KEY_X)
	assert(not map.route and not atlas.visible)
	town.player = Vector2(7.3,-5.2)
	map.sync(false)
	assert(map.points['木材'] == Supplies.POINTS[5] and map.objective == '木材')
	town.player = start
	map.sync(false)
	for label in town.OUTDOORS:
		atlas.open()
		atlas.choose(atlas.labels.find(label))
		map.advance(30.0)
		assert(town.player.distance_to(map.points[label]) <= .85)
		if label == '神社': assert(town.shrine.near(town.player))
	assert(not town.passable(Vector2(0,-7.1),town.player,town.cabin))
	assert(not town.passable(Vector2(5,5.5),town.player,town.cabin))
	# Every resource is directly selectable, even when another of its kind is closer.
	var click = InputEventMouseButton.new()
	click.button_index = MOUSE_BUTTON_LEFT
	click.pressed = true
	for i in Supplies.POINTS.size():
		var point = Supplies.POINTS[i]
		assert(town.FARM_BOUNDS.has_point(point))
		map.sync(false)
		if not map.window.get_rect().has_point(map.pixel(point)): atlas.open()
		click.position = map.pixel(point)
		map._gui_input(click)
		map.advance(30.0)
		assert(world.nearby(town.player) == i)
	# The atlas routes to the closest remaining source of each material.
	for kind in Supplies.LABELS.size():
		var label = Supplies.LABELS[kind]
		var tool = bag.GATHER_TOOLS[kind]
		bag.equip(bag.find_slot(tool))
		for count in range(Supplies.KINDS.count(kind),0,-1):
			atlas.open()
			var row = atlas.labels.find(label)
			assert(not atlas.choices[row].disabled and world.remaining(kind) == count)
			var i = Supplies.POINTS.find(map.points[label])
			assert(world.type_at(i) == kind and world.available(i))
			atlas.choose(row)
			map.advance(30.0)
			assert(not map.route and world.nearby(town.player) == i)
			town.collect(i)
			assert(world.last_success and world.remaining(kind) == count-1)
			if count > 1: assert(map.points[label] != Supplies.POINTS[i])
		assert(not map.points.has(label) and map.objective != label)
	atlas.open()
	assert(map.objective == map.home_label)
	atlas.key(KEY_DOWN)
	assert(atlas.labels[atlas.selected] == '西林')
	atlas.key(KEY_DOWN)
	atlas.key(KEY_DOWN)
	assert(atlas.labels[atlas.selected] == '旧窑')
	atlas.key(KEY_DOWN)
	assert(atlas.labels[atlas.selected] == '工作台')
	atlas.key(KEY_DOWN)
	assert(atlas.labels[atlas.selected] == '储物')
	atlas.choose(atlas.labels.find('饲料'))
	assert(atlas.visible and not map.route)
	var regrown = world.new_day(day)
	assert(not regrown and not map.points.has('木材'))
	regrown = world.new_day(day+1)
	assert(regrown and not map.points.has('木材') and atlas.choices[atlas.labels.find('木材')].disabled)
	world.rng.seed = 1996
	world.new_day(day+7)
	for label in Supplies.LABELS:
		assert(map.points.has(label) and not atlas.choices[atlas.labels.find(label)].disabled)
	assert(map.objective in Supplies.LABELS and atlas.labels[atlas.selected] == map.objective)
	atlas.close()
	var seedling = Supplies.POINTS.size()
	if not map.window.get_rect().has_point(map.pixel(world.points[seedling])): atlas.open()
	click.position = map.pixel(world.points[seedling])
	map._gui_input(click)
	map.advance(30.0)
	assert(world.nearby(town.player) == seedling)
	bag.equip(bag.find_slot(bag.AXE))
	town.collect(seedling)
	assert(world.last_success and map.points['木材'] != world.points[seedling])
	town.load_area(true)
	town.story.wait_next()
	map.refresh()
	for label in ['源叔','秋']+town.Street.SIGHTS.keys():
		assert(map.points[label] == town.story.point(label))
		map.guide(label,map.points[label])
		map.advance(30.0)
		assert(town.story.target(town.player) == label)
	town.free()
