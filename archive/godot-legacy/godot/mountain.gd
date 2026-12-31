extends RefCounted

const Sites = preload('res://precinct.gd')
const TILE = 16
const HAMLETS = [Vector3(13,4,-36),Vector3(-3,-10,35)]
# Inclusive shore-to-shore spans, north to south, from z = -5.
const POOL = [Vector2i(23,25),Vector2i(22,26),Vector2i(21,26),Vector2i(21,27),Vector2i(21,28),Vector2i(22,28),Vector2i(22,27),Vector2i(23,26),Vector2i(25,26)]
const WATERLINE = -.85

static func reserved(x: float,z: float) -> bool:
	if x>=11 and x<=30 and z>=-15 and z<=5: return true
	for v in HAMLETS:
		if absf(x-v.x)<=7 and z>=v.z-5 and z<=v.z+6: return true
	return false

static func pool(x: int,z: int) -> bool:
	return z>=-5 and z<=3 and x>=POOL[z+5].x and x<=POOL[z+5].y
# Survey points are in world coordinates. The eastern cloister bypasses the hall.
const MAIN = [
	Vector3(0,-16,69),Vector3(0,-16,63),Vector3(0,-13,56),Vector3(10,-13,56),
	Vector3(15,-13,51),Vector3(18,-10,44),Vector3(10,-10,41),Vector3(-11,-10,41),
	Vector3(-19,-10,39),Vector3(-22,-6,30),Vector3(-16,-6,24),Vector3(-7,-6,24),
	# Finish the diagonal before the court. The flat turn must fit the entire
	# stone shoulder, not just the centre line, south of the first axial riser.
	Vector3(0,-3,20),Vector3(0,-3,17),Vector3.ZERO,Vector3(12,0,0),Vector3(12,0,-16),
	Vector3(0,0,-16),Vector3(0,4,-26),Vector3(7,4,-30),Vector3(20,4,-30),
	Vector3(26,4,-33),Vector3(29,9,-44),Vector3(21,9,-48),Vector3(6,9,-48),
	Vector3(-4,13,-45),Vector3(-10,13,-50),Vector3(-9,17,-59),Vector3(0,17,-59),
	Vector3(0,20,-65),Vector3(0,20,-69)]
const BRANCHES = {
	'南石灯':[Vector3(10,-13,56),Vector3(19,-13,61),Vector3(25,-13,61),Vector3(31,-13,55),Vector3(39,-13,56)],
	'松风坪':[Vector3(-11,-10,41),Vector3(-23,-11,49),Vector3(-31,-11,49),Vector3(-37,-11,54),Vector3(-45,-11,49),Vector3(-53,-11,49)],
	'西风铃':[Vector3(-22,-6,30),Vector3(-31,-6,23),Vector3(-40,-6,24),Vector3(-47,-6,28),Vector3(-56,-6,28)],
	'东月井':[Vector3(26,4,-33),Vector3(37,7,-35),Vector3(46,8,-28),Vector3(56,8,-28)],
	'月见台':[Vector3(29,9,-44),Vector3(36,12,-52),Vector3(41,13,-49),Vector3(49,13,-49)],
	'北祭坛':[Vector3(-9,17,-59),Vector3(-16,17,-59),Vector3(-24,17,-59)]}
# Traverse the rim instead of backtracking through the valley after each seal.
const RIMS = [
	[BRANCHES['松风坪'][-1],Vector3(-48,-11,48),Vector3(-45,-11,42),Vector3(-45,-6,32),BRANCHES['西风铃'][-1]],
	[BRANCHES['东月井'][-1],Vector3(60,8,-28),Vector3(62,8,-35),Vector3(62,13,-46),BRANCHES['月见台'][-1]]]
const EDGE = 80
const SIZE = EDGE*2+1
static var heights := PackedFloat32Array()
static var margins := PackedFloat32Array()
static var roads := PackedByteArray()
var tiles = {}
var center = Vector2i.MAX
var levels := {}

func sync_levels(next: Dictionary,other: bool):
	if levels == next: return
	var changed = {}
	for source in [levels,next]:
		for k in source:
			if k.y != int(other) or levels.get(k) == next.get(k): continue
			# The normal at the next vertex also samples the edited height.
			for x in [k.x-2,k.x+1]:
				for z in [k.z-2,k.z+1]: changed[Vector2i(x>>4,z>>4)] = true
	levels = next.duplicate()
	for c in changed:
		if c in tiles: tiles[c].mesh = terrain(c*TILE,other)

# Top, near and far edges of the landing, foot. Keep all four cuts on
# mesh vertices so both the entry at z=4 and the gate approach are level.
const COURT_RUNS = [Vector4(3,4,6,7),Vector4(12,14,16,17)]

static func _descent(z: float,run: Vector4) -> float:
	return (clampf(z-run.x,0,run.y-run.x)+clampf(z-run.z,0,run.w-run.z))/(run.y-run.x+run.w-run.z)

static func court(x: float,z: float) -> float:
	var axis = -1.2*_descent(z,COURT_RUNS[0])-1.8*_descent(z,COURT_RUNS[1])
	if absf(x)<=3: return axis
	# The side gardens keep their original grades under the two shelters,
	# spring, orchard and pasture; only the central procession is stepped.
	var rise = 1.2-.6*smoothstep(2,5,x)
	var side = smoothstep(2.1,5,absf(x))
	var garden = -rise*clampf((z-3+side)/(4-side),0,1)-(3-rise)*clampf((z-12)/5,0,1)
	return lerpf(axis,garden,smoothstep(3,5,absf(x)))

# Survey points describe junctions, not individual flights. Use the same
# straight-line distances for cutting the terrain and laying the stonework.
static func landing_span(length: float) -> float:
	return minf(4,length-4) if length>=6 else 0.

static func has_steps(a: Vector3,b: Vector3) -> bool:
	return b.y-a.y > .29*Vector2(b.x-a.x,b.z-a.z).length()

static func _base(x: float,z: float) -> float:
	# Layer a pair of buttresses behind the shrine and a second, broken
	# ridgeline behind the outer trails. Cut a saddle below each traverse.
	var fold = x+4.8*sin(z*.12)+2.2*cos(z*.27+x*.08)
	var rim = absf(fold)
	var near = smoothstep(12,22,rim)*(1.-smoothstep(25,38,rim))
	var far = smoothstep(37,49,rim)*(1.-smoothstep(52,64,rim))
	var saddle = absf(z+38+2.4*sin(x*.21))
	var glen = absf(z-48+2.8*cos(x*.16))
	var contour = -z*.26 + near*(4.4+2.5*cos(z*.16)) + far*(5.6+2.8*sin(z*.2))
	contour -= 6.2*(1.-smoothstep(1,10,saddle)) + 4.3*(1.-smoothstep(1,9,glen))
	contour += 5.2*smoothstep(58,74,-z)*smoothstep(5,20,rim)
	# Knife ridges fan out behind the hall and fold back towards the pass.
	# Break the crest into teeth, leaving saddles between neighbouring spurs.
	if x> -55 and x<60:
		var spur = absf(fold+.29*z-3.2*sin(.16*z))
		var crest = 1.-smoothstep(.6,6.8,absf(spur-29.))
		var teeth = 4.6+1.7*sin(.45*z+.14*x)+1.1*cos(.78*z)
		contour += crest*teeth*smoothstep(0,7,minf(x+55,60-x))
	contour += 1.5*sin(fold*.21+z*.11)+1.1*cos(z*.24-x*.09)+.27*sin(x*.74+z*.48)
	# Long shelves of tilted bedrock, with a short exposed face at each lip.
	var strata = contour+.065*fold
	var shelf = floorf(strata/3.6)+smoothstep(2.45,3.56,fposmod(strata,3.6))
	return contour+(shelf*3.6-strata)*.78

static func river_x(z: int) -> int:
	return -68+roundi(1.4*sin(z*.082)+.6*sin(z*.17))

static func _index(x: int,z: int) -> int:
	return (z+EDGE)*SIZE+x+EDGE

# Stamp only the strip surrounding each segment. The signed distance to the
# shoulder also drives tree clearance, stone colours and route planning.
static func _strip(a: Vector3,b: Vector3,width: float,kind: int,stair_core = false):
	var start = Vector2(a.x,a.z)
	var delta = Vector2(b.x,b.z)-start
	var length = delta.length()
	var dir = delta/length if length else Vector2.ZERO
	var rest = landing_span(length) if kind==1 and a.y!=b.y else 0.
	var run = length-rest
	var pad = ceili(width) if stair_core else ceili(width)+11
	for z in range(maxi(-EDGE,mini(a.z,b.z)-pad),mini(EDGE,maxi(a.z,b.z)+pad)+1):
		for x in range(maxi(-EDGE,mini(a.x,b.x)-pad),mini(EDGE,maxi(a.x,b.x)+pad)+1):
			var i = _index(x,z)
			var v = Vector2(x,z)-start
			var along = clampf(v.dot(dir),0,length)
			var d = (v-dir*along).length()-width
			if stair_core:
				if d>0 or along<=0 or along>=length: continue
			else:
				if d >= margins[i]: continue
				margins[i] = d
				roads[i] = kind
			if a.y==b.y:
				heights[i] = a.y
			else:
				var climb = along-clampf(along-run*.5,0,rest)
				heights[i] = lerpf(a.y,b.y,climb/run)

static func _prepare():
	heights.resize(SIZE*SIZE)
	margins.resize(SIZE*SIZE)
	margins.fill(INF)
	roads.resize(SIZE*SIZE)
	for i in range(1,MAIN.size()): _strip(MAIN[i-1],MAIN[i],3,1)
	# Widen the level stretches between flights, not the stair treads. Keep
	# each disk back from the incline so its flat projection ends at the rise.
	for i in range(1,MAIN.size()-1):
		var turn = MAIN[i]
		if absf(turn.z)<=17 or turn.y==MAIN.front().y or turn.y==MAIN.back().y: continue
		var before = MAIN[i-1]
		var after = MAIN[i+1]
		if before.y==after.y: continue
		var flat = before if before.y==turn.y else after
		var landing = turn+turn.direction_to(flat)*2.8
		_strip(landing,landing,4.4,1)
	for name in BRANCHES:
		var path = BRANCHES[name]
		for i in range(1,path.size()): _strip(path[i-1],path[i],1.6,2)
		_strip(path.back(),path.back(),8 if name not in Sites.TRAILS else 6,3)
	for path in RIMS:
		for i in range(1,path.size()): _strip(path[i-1],path[i],1.6,2)
	_strip(MAIN.back(),MAIN.back(),4,1)
	_strip(MAIN.front(),MAIN.front(),5,1)
	# A flat turn's wider apron must not overwrite the inside half of a flight.
	for i in range(1,MAIN.size()):
		var a = MAIN[i-1]
		var b = MAIN[i]
		if has_steps(a,b): _strip(a,b,3,1,true)
	for path in RIMS:
		for i in range(1,path.size()):
			if has_steps(path[i-1],path[i]): _strip(path[i-1],path[i],1.6,2,true)
	for z in range(-EDGE,EDGE+1):
		for x in range(-EDGE,EDGE+1):
			var i = _index(x,z)
			var d = margins[i]
			var h = heights[i]
			if d > .85:
				var natural = _base(x,z)
				# Retain the downhill edge with a quick drop; let the uphill
				# bank rise more gently so the next flight remains visible.
				h = lerpf(h,natural,smoothstep(.85,4.9 if natural<h else 6.8,d))
			# Level shoulders for orchards and pasture beside the courtyard.
			var yard = maxf(absf(x)-13,maxf(-16-z,z-17))
			if z>=-2 and z<=20 and absf(x)>13:
				# Include the outer vertex ring of plots up to x = ±31.
				var meadow = maxf(absf(x)-32,maxf(4-z,z-14))
				yard = minf(yard,meadow)
			# Outside the courtyard, blend its verge, never the stairs themselves.
			if yard < 6:
				var weight = 1.-smoothstep(0,6,yard)
				if z< -16 or z>17: weight *= smoothstep(0,3,d)
				h = lerpf(h,court(x,z),weight)
			var bank = absi(x-river_x(z))
			if bank <= 3 and z == -70: h = -z*.22
			if bank <= 8 and z>=-69 and not (roads[i]==3 and d<=0):
				var waterline = -z*.22
				var bed = waterline-1.1 if bank<=2 else (waterline-.65 if bank==3 else waterline+.35*(bank-3))
				h = lerpf(bed,h,smoothstep(5,9,bank))
			heights[i] = h
	# Smooth the watershed between competing road projections, keeping the
	# walking surface, courtyard, orchard plots and river cross-section intact.
	for pass_index in 2:
		var source = heights.duplicate()
		for z in range(-EDGE+1,EDGE):
			for x in range(-EDGE+1,EDGE):
				var i = _index(x,z)
				if margins[i]<=0 or absi(x-river_x(z))<=4: continue
				if absi(x)<=13 and z>=-16 and z<=17: continue
				if absi(x)<=32 and z>=4 and z<=14: continue
				var mean = (source[i-1]+source[i+1]+source[i-SIZE]+source[i+SIZE])*.25
				heights[i] = lerpf(source[i],mean,.75)
	# The upper and lower villages each sit on a shelf cut back into the ridge.
	for v in HAMLETS:
		for z in range(v.z-9,v.z+7):
			for x in range(v.x-10,v.x+11):
				var i = _index(x,z)
				var edge = maxf(absf(x-v.x)-6,v.z-4-z)
				heights[i] = lerpf(v.y,heights[i],smoothstep(0,4,edge))
	for z in range(-17,6):
		for x in range(13,35):
			var i = _index(x,z)
			var lip = -6.8+.65*sin(x*.84)
			var bluff = smoothstep(19,23,x)*(3.6*smoothstep(0,1.65,lip-z)+2.2*smoothstep(3,4.5,lip-z))
			var bank = court(x,z)+bluff+smoothstep(27,31,x)*smoothstep(4,0,z)*2.8
			heights[i] = lerpf(bank,heights[i],smoothstep(0,4,maxf(x-30,-13-z)))
			if pool(x,z): heights[i] = WATERLINE-.36

static func _vertex(x: int,z: int) -> float:
	if heights.is_empty(): _prepare()
	if absi(x)>EDGE or absi(z)>EDGE: return _base(x,z)
	return heights[_index(x,z)]

static func height(x: float,z: float) -> float:
	var i = floori(x)
	var j = floori(z)
	var u = x-i
	var v = z-j
	if u == 0 and v == 0: return _vertex(i,j)
	if u+v <= 1: return (1-u-v)*_vertex(i,j)+u*_vertex(i+1,j)+v*_vertex(i,j+1)
	return (u+v-1)*_vertex(i+1,j+1)+(1-v)*_vertex(i+1,j)+(1-u)*_vertex(i,j+1)

static func footing(p: Vector2) -> float:
	return height(p.x,p.y)

# The two triangles in a tile can have different grades.
static func walkable(p: Vector2) -> bool:
	var x = floori(p.x)
	var z = floori(p.y)
	if pool(roundi(p.x),roundi(p.y)): return false
	var h = _vertex(x,z) if p.x-x+p.y-z <= 1 else _vertex(x+1,z+1)
	var dx = _vertex(x+1,z)-h
	var dz = _vertex(x,z+1)-h
	return dx*dx+dz*dz <= .81

static func trail(x: float,z: float,margin = 0.0) -> bool:
	if heights.is_empty(): _prepare()
	if absf(x)>EDGE or absf(z)>EDGE: return false
	return margins[_index(roundi(x),roundi(z))] <= margin

func setup(world,precinct):
	tiles.clear()
	center = Vector2i.MAX
	world.finish()
	update(world,precinct)

func update(world,precinct):
	var next = Vector2i((precinct.pos/TILE).floor())
	if center == next: return
	center = next
	for key in tiles.keys():
		if maxi(abs(key.x-center.x),abs(key.y-center.y)) > 2:
			tiles[key].free()
			tiles.erase(key)
	for j in range(-2,3):
		for i in range(-2,3):
			var key = center+Vector2i(i,j)
			if key in tiles: continue
			var node = MeshInstance3D.new()
			node.mesh = terrain(key*TILE,precinct.other)
			node.material_override = world.sight
			world.add_child(node)
			tiles[key] = node

func _elevation(x: int,z: int,layer: int) -> float:
	var k = Vector3i(x,layer,z)
	return levels[k] if k in levels else _vertex(x,z)

func terrain(origin: Vector2i,other: bool) -> ArrayMesh:
	var mesh = SurfaceTool.new()
	mesh.begin(Mesh.PRIMITIVE_TRIANGLES)
	var palette = [Color('404970'),Color('b1abc5'),Color('967d97'),Color('817ea7')] if other else [Color('809048'),Color('d5c19c'),Color('ca9e69'),Color('b59461')]
	for j in TILE+1:
		for i in TILE+1:
			var x = origin.x+i
			var z = origin.y+j
			var layer = int(other)
			var h = _elevation(x,z,layer)
			var dx = _elevation(x-1,z,layer)-_elevation(x+1,z,layer)
			var dz = _elevation(x,z-1,layer)-_elevation(x,z+1,layer)
			mesh.set_normal(Vector3(dx,2,dz).normalized())
			var id = _index(x,z)
			var margin = margins[id] if absi(x)<=EDGE and absi(z)<=EDGE else 10.
			var kind = roads[id] if margin<=0 else 0
			var color = palette[kind]
			if not kind:
				var woods = .5+.25*sin(.32*x+.14*z)+.25*cos(.25*z-.19*x)
				color = color.lerp(Color('20203d' if other else '163830'),woods*.88)
				var exposure = smoothstep(1.4,5.2,dx*dx+dz*dz)
				if exposure>0:
					var stone = Color('353451' if other else '45403c').lightened(.055*fposmod(floorf(h*1.5),3))
					color = color.lerp(stone,exposure)
			# Terrain shares the sightline material with buildings. Reserve a UV band
			# outside primitive UVs for ground and interpolate the paved shoulder.
			mesh.set_uv(Vector2(1 if kind == 1 else 0,2))
			mesh.set_uv2(Vector2(clampf(-margin,-2,3),float(kind==2 or kind==3)))
			mesh.set_color(color.darkened(.025*posmod(hash(Vector2i(x,z)),6)))
			mesh.add_vertex(Vector3(x,h,z))
	for j in TILE:
		for i in TILE:
			var a = j*(TILE+1)+i
			var b = a+TILE+1
			mesh.add_index(a)
			mesh.add_index(a+1)
			mesh.add_index(b)
			mesh.add_index(b)
			mesh.add_index(a+1)
			mesh.add_index(b+1)
	return mesh.commit()
