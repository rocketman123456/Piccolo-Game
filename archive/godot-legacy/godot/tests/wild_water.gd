extends RefCounted

func _bank(w) -> Vector3i:
	for z in range(12,70):
		for x in range(13,68):
			var origin = Vector3i(x,0,z)
			var clear = true
			for i in 8:
				var cell = origin+Vector3i.RIGHT*i
				if not w.available(cell) or w.build.stores(cell):
					clear = false
					break
			if clear: return origin
	assert(false,'找不到测试河岸')
	return Vector3i.ZERO

func _waterways(w):
	var water = w.water
	for side in 2:
		var previous := INF
		for z in range(-69,75):
			var x = w.Mountain.river_x(z)
			var center = Vector3i(x,side,z)
			var level = water.surface(w,center)
			assert(level<previous)
			if z>-69: assert(water.pond(center+Vector3i.FORWARD))
			previous = level
			for dx in range(-2,3):
				var k = center+Vector3i.RIGHT*dx
				assert(w.valid(k) and water.pond(k) and not w.available(k))
				assert(is_equal_approx(water.surface(w,k),level))
				assert(level-w.height(k)>=.3 and level-w.height(k)<=.5)
			for dx in [-3,3]:
				var bank = center+Vector3i.RIGHT*dx
				assert(not water.pond(bank) and w.height(bank)>level)
		for kind in ['神社泉池','野塘','瀑见潭']:
			var level := INF
			for k in water.data.tiles:
				if k.y!=side or water.data.tiles[k]!=kind: continue
				if level==INF: level = water.surface(w,k)
				assert(water.pond(k) and is_equal_approx(level,water.surface(w,k)))
				for d in water.DIR:
					if not water.pond(k+d): assert(w.height(k+d)>level)
			assert(level!=INF)

# Collect actual water triangles from independently generated patches. Interior
# edges cancel; the remainder must be closed loops, not cracks or T-junctions.
func _seams(w):
	var water = w.water
	var patches = {}
	for k in water.data.tiles:
		var kind = water.data.tiles[k]
		if k.y or kind not in water.WILD: continue
		var c = w.chunk(k)
		if c not in patches: patches[c] = water.Bank.new(false)
		patches[c].natural(w,k,water.surface(w,k),kind in water.RIVER,false)
	var edges = {}
	for bank in patches.values():
		var arrays = bank.mesh.commit_to_arrays()
		var vertices = arrays[Mesh.ARRAY_VERTEX]
		var uv = arrays[Mesh.ARRAY_TEX_UV]
		var indices = arrays[Mesh.ARRAY_INDEX]
		for i in range(0,indices.size(),3):
			if uv[indices[i]].y > -3.5: continue
			for j in 3:
				var a: Vector3 = vertices[indices[i+j]]
				var b: Vector3 = vertices[indices[i+(j+1)%3]]
				if uv[indices[i]].y < -4.5:
					assert(absf(b.y-a.y-(b.z-a.z)*water.RIVER_SLOPE)<.00001)
				assert(a!=b)
				if not edges.erase([b,a]):
					assert([a,b] not in edges)
					edges[[a,b]] = true
	var next = {}
	for pair in edges:
		assert(pair[0] not in next)
		next[pair[0]] = pair[1]
	var loops = 0
	while not next.is_empty():
		var start = next.keys()[0]
		var point = start
		while true:
			assert(point in next)
			var dest = next[point]
			next.erase(point)
			point = dest
			if point==start: break
		loops += 1
	assert(loops==4,'河流、泉池、野塘和瀑见潭的水面应各自闭合')

# Read the exposed wet faces, so an internal dam across a level pond or an
# absent retaining wall at a step both fail even if the water itself is intact.
func _basin_edges(w):
	var water = w.water
	var root = Vector3i(31,0,9)
	var other = root+Vector3i.RIGHT
	var saved = water.data
	water.data = {tiles={root:'池塘',other:'池塘'},levels={root:0.,other:0.},flow={root:true,other:true}}
	for scenario in ['level','step','dry','tank']:
		water.data.levels[other] = -.25 if scenario=='step' else 0.
		if scenario=='dry': water.data.flow.erase(other)
		if scenario=='tank':
			water.data.tiles[root] = '蓄水池'
			water.data.tiles[other] = '蓄水池'
			water.data.flow[other] = true
		var bank = water.Bank.new(false)
		bank.basin(w,root,water.data.tiles[root],true,false,scenario=='step')
		var arrays = bank.mesh.commit_to_arrays()
		var vertices = arrays[Mesh.ARRAY_VERTEX]
		var normals = arrays[Mesh.ARRAY_NORMAL]
		var walls = {}
		for i in vertices.size():
			var p = vertices[i]-Vector3(root)
			if absf(normals[i].y)>.001 or absf(p.x)>=.5 or absf(p.z)>=.5: continue
			walls[Vector3i(-normals[i].round())] = true
		assert(walls.has(Vector3i.RIGHT)==(scenario!='level'))
		assert(walls.has(Vector3i.LEFT) and walls.has(Vector3i.FORWARD) and walls.has(Vector3i.BACK))
	water.data = saved

func run(w):
	var water = w.water
	_waterways(w)
	_seams(w)
	_basin_edges(w)
	var pool = Vector3i(-5,0,11)
	assert(water.pond(pool) and water.wet(pool) and not w.available(pool))
	water._draw_water(w)
	assert(w.count('清水')>0)
	var other = Vector3i(-5,1,11)
	assert('灵鱼' in water.data.stock[other] and not '灵鱼' in water.data.stock[pool])
	assert(water._biting(w,other,'月光鱼',23) and not water._biting(w,other,'月光鱼',10))
	var origin = _bank(w)
	var dir = Vector3i.RIGHT
	var gate = origin+dir*2
	var tank = origin+dir*3
	var mill = origin+dir*4
	var field = origin+dir*5
	var pond = origin+dir*6
	var high = origin+dir*7
	var ground = w.height(origin)
	var works = ['水井','竹制水渠','水闸','蓄水池','水车','水田','池塘','石制水渠']
	w.give('木铲')
	for i in works.size():
		w.town.player = w.pos(origin+dir*(i-1))
		var k = origin+dir*i
		water.data.levels[k] = ground+(1 if k==high else 0)
		if works[i] in water.WORKS: w.give(works[i])
		water._place(w,k,works[i])
	w.town.player = w.pos(field)
	assert(water.pond(pond) and not high in water.data.flow)
	assert(w.at('磨坊') and water.paddy(field) and water.wet(field) and w.available(field))
	assert(water.powered(mill-dir*3) and not water.powered(mill-dir*4))
	assert(not water.powered(mill+Vector3i.UP) and not water.powered(mill+Vector3i.BACK+dir*3))
	w.give('稻谷')
	var rice = w.forge.sources['稻米'][0]
	w.forge.craft(w,rice,mill)
	assert(w.forge.busy(mill) and not w.count('稻谷'))
	w.advance(rice[4]*.5)
	assert(w.count('稻米')==rice[1] and not w.forge.busy(mill))
	water._toggle(w,field)
	assert(not water.wet(field) and not water.pond(pond))
	water._toggle(w,field)
	water._toggle(w,gate)
	assert(water.milling(w) and water.data.storage[tank]==4)
	for i in 4: water.day(w)
	assert(not water.milling(w) and not water.wet(field))
	w.give('稻谷')
	w.forge.craft(w,rice,mill)
	assert(w.count('稻谷')==1 and not w.forge.busy(mill))
	water._toggle(w,gate)
	assert(water.pond(pond))
	w.give('水桶')
	w.give('鱼饵',2)
	var before = water.data.stock[pool]['锦鲤']
	for i in 2:
		water._bucket(w,pool,'锦鲤')
		assert(w.count('活鱼桶·锦鲤')==1 and not w.count('水桶'))
		water._release(w,pond,'锦鲤')
		assert(w.count('水桶')==1 and not w.count('活鱼桶·锦鲤'))
	assert(water.data.stock[pool]['锦鲤']==before-2)
	water._feed(w,pond)
	water.day(w)
	assert(water.data.stock[pond]['锦鲤']==3)
	w.give('鱼篓')
	water._trap(w,pond)
	water.day(w)
	water._trap(w,pond)
	assert(w.count('鱼篓')==1 and w.count('鱼')==1 and water.data.stock[pond]['锦鲤']==2)
	w.give('木钓竿')
	water._cast(w,pond,'钓竿')
	assert(w.count('鱼')==1)
	assert(w.town.session.motion=='rod')
	w.give('石钓竿')
	water._cast(w,pond,'钓竿')
	assert(w.count('鱼')==2 and water.data.stock[pond]['锦鲤']==1)
