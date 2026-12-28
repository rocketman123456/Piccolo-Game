extends RefCounted

const Supplies = preload('res://supplies.gd')

func run():
	var town = preload('res://town.tscn').instantiate()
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
	# Visit every bank, including points outside the walkable bounds. Each
	# arrival must select that exact resource rather than a nearer neighbour.
	for kind in Supplies.LABELS.size():
		var label = Supplies.LABELS[kind]
		var tool = bag.GATHER_TOOLS[kind]
		bag.equip(bag.find_slot(tool))
		for count in range(Supplies.KINDS.count(kind),0,-1):
			atlas.open()
			var row = atlas.labels.find(label)
			assert(not atlas.choices[row].disabled and world.remaining(kind) == count)
			var i = Supplies.POINTS.find(map.points[label])
			assert(Supplies.KINDS[i] == kind and not world.depleted.has(Supplies.POINTS[i]))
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
	assert(atlas.labels[atlas.selected] == '储物')
	atlas.choose(atlas.labels.find('饲料'))
	assert(atlas.visible and not map.route)
	var regrown = world.new_day(day)
	assert(not regrown and not map.points.has('木材'))
	regrown = world.new_day(day+1)
	assert(regrown)
	for label in Supplies.LABELS:
		assert(map.points.has(label) and not atlas.choices[atlas.labels.find(label)].disabled)
	assert(map.objective in Supplies.LABELS and atlas.labels[atlas.selected] == map.objective)
	atlas.close()
	town.load_area(true)
	town.story.wait_next()
	map.refresh()
	for label in ['源叔','秋']:
		assert(map.points[label] == town.story.point(label))
		map.guide(label,map.points[label])
		map.advance(30.0)
		assert(town.story.target(town.player) == label)
	town.free()
