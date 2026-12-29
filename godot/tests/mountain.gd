extends RefCounted

const Journal = preload('res://core/save/journal.gd')
const Mountain = preload('res://mountain.gd')
var town
func choose(part: String):
	var menu = town.commands
	assert(menu.visible)
	for i in menu.entries.size():
		if part in menu.entries[menu.index]:
			town.key(KEY_ENTER)
			return
		town.key(KEY_DOWN)
	assert(false,part)

func walk_to(p: Vector2):
	var v = p-town.player
	town.walk(v,v.length()/town.RUN_SPEED,true)
	town.step(0)
	assert(town.player.distance_to(p)<.05,str(town.player,' → ',p))

func travel(site: String):
	var other = town.precinct.other
	var loaded = town.world
	town.key(KEY_M)
	choose(site)
	assert(town.world == loaded and town.precinct.other == other and town.precinct.nearby() == site)

# Probe the actual triangular surface, including both sides of the stairs.
# A continuous ramp with a decorative flat slab on top must not pass.
func _check_landing(start: Vector2,end: Vector2,center: Vector2,half: float):
	var dir = start.direction_to(end)
	var right = Vector2(-dir.y,dir.x)
	var h = Mountain.footing(center)
	assert(Mountain.footing(start)<h and h<Mountain.footing(end),str(start,end))
	for side in [-1,0,1]:
		for j in [-1,0,1]:
			var p = center+dir*(j*half)+right*side
			assert(absf(Mountain.footing(p)-h)<.001,str(p,h,Mountain.footing(p)))
			assert(Mountain.trail(p.x,p.y) and Mountain.walkable(p))

func test_landings():
	_check_landing(Vector2(0,7),Vector2(0,3),Vector2(0,5),1)
	_check_landing(Vector2(0,17),Vector2(0,12),Vector2(0,15),1)
	_check_landing(Vector2(0,63),Vector2(0,56),Vector2(0,59.5),1.5)
	_check_landing(Vector2(0,-16),Vector2(0,-26),Vector2(0,-21),2)
	_check_landing(Vector2(0,-59),Vector2(0,-65),Vector2(0,-62),1)
	for i in range(1,Mountain.MAIN.size()):
		var a = Mountain.MAIN[i-1]
		var b = Mountain.MAIN[i]
		if a.y==b.y or a.z==17: continue
		var start = Vector2(a.x,a.z)
		var end = Vector2(b.x,b.z)
		var center = (start+end)*.5
		assert(is_equal_approx(Mountain.footing(center),(a.y+b.y)*.5),str(start,end))
		if start.x!=end.x: _check_landing(start,end,center,.5)

func test_relief():
	var p = town.precinct
	test_landings()
	assert(Mountain.footing(p.SPAWN) < Mountain.height(0,0) and Mountain.footing(p.GROUNDS['御神镜'])>0)
	var cliff = Vector2(44,-60)
	while cliff.y < 70 and Mountain.walkable(cliff): cliff.y += 1
	assert(not Mountain.walkable(cliff))
	assert(not town.passable(cliff,cliff-Vector2.ONE,town.cabin))
	p.pos = cliff
	town.refresh_precinct()
	assert(town.player!=cliff and town.passable(town.player,town.player,town.cabin))
	assert(town.minimap.mountain_path(p.GROUNDS['正殿'],false))
	town.minimap.stop()
	travel('北山山道')
	for site in Mountain.BRANCHES:
		var pos: Vector2 = p.GROUNDS[site]
		var h = Mountain.height(pos.x,pos.y)
		for corner in [Vector2(-4,-4),Vector2(4,4),Vector2(-4,4),Vector2(4,-4)]:
			assert(is_equal_approx(h,Mountain.height(pos.x+corner.x,pos.y+corner.y)),str(site,corner,h,Mountain.height(pos.x+corner.x,pos.y+corner.y)))
	# Both halves of a non-planar, off-trail mesh cell must support the feet.
	var origin = Vector2i(-64,-16)
	var mesh = town.mountain.terrain(origin,false)
	var arrays = mesh.surface_get_arrays(0)
	var vertices = arrays[Mesh.ARRAY_VERTEX]
	var indices = arrays[Mesh.ARRAY_INDEX]
	# Independent chunk meshes must light the shared rim identically.
	var neighbour = town.mountain.terrain(origin+Vector2i.RIGHT*Mountain.TILE,false).surface_get_arrays(0)
	for j in Mountain.TILE+1:
		var row = j*(Mountain.TILE+1)
		assert(arrays[Mesh.ARRAY_NORMAL][row+Mountain.TILE].dot(neighbour[Mesh.ARRAY_NORMAL][row])>.9999)
	for i in range(0,indices.size(),3):
		var center = (vertices[indices[i]]+vertices[indices[i+1]]+vertices[indices[i+2]])/3.0
		assert(absf(Mountain.footing(Vector2(center.x,center.z))-center.y) < .001)

func follow(first: int,last: int):
	for i in range(first,last+1):
		var v = Mountain.MAIN[i]
		walk_to(Vector2(v.x,v.z))
		for name in Mountain.BRANCHES:
			var path = Mountain.BRANCHES[name]
			if path[0]!=v: continue
			for node in path: walk_to(Vector2(node.x,node.z))
			assert(town.precinct.nearby()==name)
			if name=='松风坪':
				var b = town.bag
				var before = b.items[b.MEAL]
				assert(b.give(b.RADISH,1) and b.give(b.CARROT,1))
				town.key(KEY_F)
				choose(b.NAMES[b.RADISH])
				assert(b.items[b.MEAL]==before+1)
				town.key(KEY_ESCAPE)
			if name=='月见台':
				town.key(KEY_F)
				choose('北祭坛')
				assert(town.minimap.route)
				town.minimap.stop()
			for j in range(path.size()-2,-1,-1): walk_to(Vector2(path[j].x,path[j].z))

func run():
	var prefix = 'user://mountain-%d-%d-' % [OS.get_process_id(),Time.get_ticks_usec()]
	town = preload('res://tests/fixture.gd').new()
	town.journal = Journal.new(prefix)
	Engine.get_main_loop().root.add_child(town)
	choose('继续游戏')
	var p = town.precinct
	var bag = town.bag
	assert(p.active and not p.inside and not p.other and town.player == Vector2(0,4))
	travel('北山山道')
	town.key(KEY_F)
	assert(not p.active)
	var old = town.journal.capture(town)
	town.player = town.shrine.GATE
	town.key(KEY_F)
	assert(p.active and p.bounds().size == Vector2(150,150) and town.player == p.SPAWN)
	assert(not town.passable(Vector2(75,0),town.player,town.cabin))
	test_relief()
	var foot = town.feet[0].y
	town.key(KEY_M)
	choose('御神道大地图')
	assert(town.atlas.visible)
	town.atlas.choose(town.atlas.labels.find('月见台'))
	assert(town.minimap.route and not town.atlas.visible)
	town.minimap.advance(900)
	assert(p.nearby()=='月见台',str(town.player,town.minimap.status))
	travel('北山山道')
	for path in Mountain.RIMS:
		p.pos = Vector2(path[0].x,path[0].z)
		town.refresh_precinct()
		for node in path: walk_to(Vector2(node.x,node.z))
		assert(p.nearby() in ['西风铃','月见台'])
	travel('北山山道')
	follow(1,Mountain.MAIN.find(Vector3.ZERO)-1)
	walk_to(Vector2(0,7))
	assert(Mountain.height(-8,7) < Mountain.height(8,7) and Mountain.height(8,7) < Mountain.height(0,0))
	walk_to(Vector2.ZERO)
	var court = town.feet[0].y
	var world = town.world
	var c = town.cabin
	assert(c != town.residence and c.bag == bag and town.pack.cabin == c)
	var door = c.nearby(town.player)
	assert(door.kind == c.DOOR and door.opened)
	town.key(KEY_F)
	town.step(.4)
	assert(not door.opened and c.blocked(door.bounds().get_center()))
	town.key(KEY_F)
	town.step(.4)
	walk_to(p.HALL['正门'])
	assert(p.inside and not p.other and town.world == world and town.feet[0].y == c.DECK)
	assert(not (c.renderer.view_mode(c,0) & c.renderer.SOLID))
	assert(c.geometry_error(c.piece(c.WALL,c.cell_at(Vector2(0,-5))),town.player) == c.RESERVED)
	assert(town.minimap.find_path(p.HALL['神乐殿'],.85))
	town.minimap.stop()
	town.pad_button(JOY_BUTTON_X)
	assert(c.editing and town.hotbar.stage)
	town.key(KEY_B)
	town.life.crafting._place(town,bag.CHAIR)
	c.point(Vector2i(33,32))
	var seat = c.preview().bounds().get_center()
	assert(not c.blocked(seat))
	town.key(KEY_F)
	assert(c.blocked(seat))
	town.key(KEY_Z)
	assert(not c.blocked(seat))
	town.key(KEY_Y)
	town.key(KEY_B)
	assert(not c.editing and c.blocked(seat) and town.residence.parts.is_empty())
	bag.stock = Vector3i(90,40,13)
	for i in p.ROOMS.size():
		var room = p.HALL[p.ROOMS[i]]
		walk_to(Vector2(0,room.y))
		walk_to(room)
		var wood = bag.stock.x
		town.key(KEY_F)
		choose('修缮')
		assert(p.stage == i+1 and bag.stock.x == wood-p.COSTS[i][bag.WOOD])
		assert(c.is_protected(c.stations[i]) and c.blocked(c.stations[i].bounds().get_center()))
		if p.ROOMS[i] == '御厨房':
			var before = bag.items[bag.OFFERING]
			for id in [bag.SOUP,bag.OMELET,bag.PICKLES]: assert(bag.give(id,1))
			town.key(KEY_F)
			choose(bag.NAMES[bag.SOUP])
			assert(bag.items[bag.OFFERING] == before+1)
			town.key(KEY_ESCAPE)
		walk_to(Vector2(0,room.y))
	walk_to(Vector2(0,-6))
	town.key(KEY_F)
	assert(p.inside and not p.other)
	walk_to(p.HALL['正门'])
	walk_to(Vector2.ZERO)
	assert(not p.inside and town.world == world and c.renderer.view_mode(c,0) & c.renderer.SOLID)
	follow(Mountain.MAIN.find(Vector3.ZERO)+1,Mountain.MAIN.size()-1)
	assert(town.feet[0].y>court and court>foot and is_equal_approx(town.feet[0].y-foot,Mountain.MAIN.back().y-Mountain.MAIN.front().y),str(foot,",",court,",",town.feet[0].y))
	town.key(KEY_F)
	assert(p.other and p.nearby() == '御神镜')
	travel('北山山道')
	town.key(KEY_F)
	town.key(KEY_TAB)
	assert(p.active and p.other and not town.mystery)
	for site in p.TRAILS:
		travel(site)
		town.key(KEY_F)
		choose('「'+p.TRAILS[site][1]+'」')
		assert(site in p.seals)
	bag.earn(127,'参拜')
	assert(town.saves.save_manual() == '已手动保存')
	town.save_menu()
	choose('从头开始')
	choose('1996')
	assert(town.journal.book == 2 and p.active and town.player == Vector2(0,4) and not p.inside and not p.other)
	assert(not p.stage and not p.seals and bag.coins == old.bag.coins)
	assert(not town.journal.load_slot('manual'))
	bag.earn(12,'第二册')
	town.saves.autosave()
	var resumed = Journal.new(prefix)
	assert(resumed.resume().bag.coins == old.bag.coins+12 and resumed.book == 2)
	town.saves._books()
	choose('01 册')
	choose('读取手动档')
	choose('读取手动档')
	assert(p.other and p.stage == 4 and p.seals.size() == 4 and bag.coins == old.bag.coins+127)
	assert(town.cabin.blocked(seat) and town.cabin.parts.size() == c.parts.size())
	travel('正殿')
	walk_to(Vector2(0,-10))
	walk_to(p.HALL['神乐殿'])
	var honey = bag.items[bag.HONEY]
	town.key(KEY_F)
	choose('四印神乐')
	town.key(KEY_F)
	assert(not town.commands.visible and bag.items[bag.HONEY] == honey+1)
	walk_to(Vector2(0,-10))
	walk_to(Vector2.ZERO)
	travel('御神镜')
	town.key(KEY_F)
	assert(not p.other and p.nearby() == '御神镜')
	travel('北山山道')
	town.key(KEY_F)
	assert(not p.active and town.player == town.shrine.GATE)
	town.journal.restore(town,old)
	assert(not p.stage and not p.seals and not p.active)
	town.free()
	for file in DirAccess.get_files_at('user://'):
		if file.begins_with(prefix.get_file()): DirAccess.remove_absolute('user://'+file)
