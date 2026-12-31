extends RefCounted

const Detail = preload('res://mountain_detail.gd')
const MAPLE = 0
const PINE = 1
const GINKGO = 2

# One local surface per tree, so crowns outside the frustum can be culled.
static func tree(a,p: Vector3,kind: int,seed_index: int,other: bool,scale_factor: float):
	var growth = Growth.new(other)
	growth.grow(p,kind,seed_index,scale_factor)
	var node = MeshInstance3D.new()
	node.mesh = growth.mesh.commit()
	node.material_override = a._surface()
	node.position = p
	node.scale = Vector3.ONE*scale_factor
	a.add_child(node)

class Growth extends Detail:
	# Underside, recess, outer leaves, sunlit face and the tips against the sky.
	const DAY = [
		[Color('522236'),Color('902332'),Color('c73824'),Color('ea5823'),Color('ffad42')],
		[Color('10292c'),Color('164139'),Color('29604c'),Color('528451'),Color('a8bc68')],
		[Color('663c2b'),Color('ac5c1b'),Color('db8c19'),Color('ffca32'),Color('fff188')]]
	const MOON = [
		[Color('352450'),Color('6f376e'),Color('ad5080'),Color('e087a2'),Color('ffd4b2')],
		[Color('141f3b'),Color('1f3851'),Color('22576c'),Color('39858b'),Color('93dcc2')],
		[Color('34305b'),Color('585588'),Color('888fc9'),Color('c6c4ed'),Color('fff2c9')]]
	const BARK = [Color('33242a'),Color('4b332c'),Color('674333'),Color('926144')]
	const ASH = [Color('222139'),Color('373049'),Color('504159'),Color('775e79')]
	var rng := RandomNumberGenerator.new()
	var species: int
	var leaves: Array
	var wood: Array

	func _dir(angle: float) -> Vector3:
		return Vector3(cos(angle),0,sin(angle))

	# Cross sections meet on the bisector of a crook. Carry the same bark
	# ridges across it instead of ending each limb with a cylinder cap.
	func _limb(path: Array[Vector3],radii: Array[float],sides: int):
		var axis = path[0].direction_to(path[1])
		var across = Vector3.RIGHT if absf(axis.x)<.8 else Vector3.BACK
		var prev := PackedVector3Array()
		var ring := PackedVector3Array()
		prev.resize(sides)
		ring.resize(sides)
		var phase = rng.randi_range(0,3)
		for j in path.size():
			var next = path[j].direction_to(path[j+1]) if j+1<path.size() else axis
			var normal = (axis+next).normalized()
			across = across.slide(normal).normalized()
			var along = across.cross(normal)
			for i in sides:
				var angle = TAU*i/sides+.09*j
				var r = radii[j]*(1.09 if i%2 else .94)
				ring[i] = path[j]+(across*cos(angle)+along*sin(angle))*r
			if j:
				for i in sides:
					var shade = (i*3+phase)%4
					_face(prev[i-1],prev[i],ring[i],wood[shade],-3,ring[i-1])
					if sides<8 or shade==0: continue
					var base = prev[i-1].lerp(prev[i],.33)
					var tip = base.lerp(ring[i-1],rng.randf_range(.42,.97))
					var relief = (base-path[j-1]).normalized()*.009
					_face(base+relief,base.lerp(prev[i],.32)+relief,tip+relief,wood[shade-1],-3)
			var swap = prev
			prev = ring
			ring = swap
			axis = next

	# A fan of long, fine needles, a split ginkgo blade or a pointed maple spray.
	func _sprig(p: Vector3,radial: Vector3,length: float,drop: float,tone: int):
		var stem = (radial+Vector3.DOWN*drop)*length
		var side = radial.cross(Vector3.UP)*length
		var tip = p+stem
		var lit: Color = leaves[tone]
		var mid: Color = leaves[tone-1]
		if species==PINE:
			for i in range(-1,2):
				var point = tip+side*(i*.39)+Vector3.UP*(length*rng.randf_range(.15,.55))
				_face(p-side*.15,point,p+side*.15,lit if i==0 else mid,-3)
		elif species==GINKGO:
			var split = p+stem*.75
			_face(p,tip-side*.56,split,mid,-3)
			_face(p,split,tip+side*.56,lit,-3)
		else:
			var fork = p+stem*.62
			_face(p,fork-side*.54,tip,mid,-3)
			_face(p,tip,fork+side*.54,lit,-3)
			_face(p,p+stem*.25-side*.68,fork+side*.24,lit,-3)

	# Lobed boughs: a deep shaded skirt under a ragged shelf, with little
	# sprays rooted on the upper facets as well as breaking the silhouette.
	func _pad(p: Vector3,r: float,heading: Vector3,high: bool):
		var h = r*(.35 if species==PINE else (.87 if species==GINKGO else .62))
		var crown = p+Vector3.UP*h-heading*r*.21
		var base = p-Vector3.UP*h*.54
		var phase = rng.randf_range(0,TAU)
		var outer := PackedVector3Array()
		var inner := PackedVector3Array()
		var tone = 3 if high or rng.randf()<.38 else 2
		for i in 10:
			var u = _dir(phase+i*TAU/10)
			var offset = (u-heading*u.dot(heading)*.19)*r
			outer.append(p+offset*rng.randf_range(.76,1.09)+Vector3.UP*h*rng.randf_range(-.26,.16))
			inner.append(p+offset*rng.randf_range(.4,.7)+Vector3.UP*h*rng.randf_range(.42,.89))
		for i in 10:
			var lip = outer[i]
			var u = Vector3(lip.x-p.x,0,lip.z-p.z).normalized()
			var sun = tone if rng.randf()<.75 else tone-1
			_face(base,lip,outer[i-1],leaves[rng.randi_range(0,1)],-3)
			_face(outer[i-1],lip,inner[i],leaves[sun-1],-3,inner[i-1])
			_face(inner[i-1],inner[i],crown,leaves[sun],-3)
			var droop = rng.randf_range(.24,1.08) if species!=PINE else .12
			_sprig(lip.lerp(inner[i],.19),u,r*rng.randf_range(.25,.49),droop,sun)
			var bud = inner[i].lerp(crown,rng.randf_range(.0,.54))
			_sprig(bud,u,r*rng.randf_range(.28,.53),rng.randf_range(-.37,.21),sun+1)
			if species==MAPLE and droop>.83:
				var tail = lip+u*.11+Vector3.DOWN*rng.randf_range(.27,.52)
				var width = u.cross(Vector3.UP)*.018
				_face(lip-width,tail,lip+width,wood[1],-3)
				for j in 4:
					var side = u.rotated(Vector3.UP,1.12 if j%2 else -1.12)
					_sprig(lip.lerp(tail,j*.28),side,.16,.62,rng.randi_range(2,3))

	func _branch(start: Vector3,u: Vector3,level: float):
		var side = u.cross(Vector3.UP)
		var length = rng.randf_range(1.26,1.65)
		var lift = rng.randf_range(.75,1.13)
		if species==PINE:
			length *= 1.-.5*level
			lift = rng.randf_range(.21,.44)
		elif species==GINKGO:
			length *= .86-.24*level
			lift += .59
		else:
			length *= 1.-.29*level
		var bend = start+u*length*.46+side*rng.randf_range(-.22,.22)+Vector3.UP*lift*.32
		var fork = start+u*length*.76+Vector3.UP*lift*.56
		var end = start+u*length+Vector3.UP*lift
		var thick = .145-.07*level
		_limb([start,bend,fork,end],[thick,thick*.67,thick*.4,.019],5)
		var radius = rng.randf_range(.69,.87)*(1.-.19*level)
		_pad(end,radius,u,level>.71)
		for j in 2:
			var outward = side if j==0 else -side
			var elbow = bend if j==0 else fork
			var reach = elbow+outward*radius*.46+u*.12
			var bud = reach+outward*radius*.36+Vector3.UP*(.19 if species==PINE else .44)
			_limb([elbow,reach,bud],[thick*.46,.035,.012],4)
			_pad(bud,radius*rng.randf_range(.57,.83),outward,level>.8)

	func _roots(origin: Vector3,factor: float,phase: float):
		var ground = Mountain.height(origin.x,origin.z)
		for i in 8:
			var angle = phase+i*TAU/8+rng.randf_range(-.19,.19)
			var u = _dir(angle)
			var side = u.cross(Vector3.UP)
			var toe = u*rng.randf_range(.68,1.17)
			var world = origin+toe*factor
			toe.y = (Mountain.height(world.x,world.z)-ground)/factor
			var knee = toe*.54+side*.1+Vector3.UP*.11
			_limb([Vector3.UP*rng.randf_range(.22,.51),knee,toe-Vector3.UP*.09],[.177,.124,.035],5)
			# Broken moss cushions follow raised root knuckles on shaded slopes.
			if u.z < .4:
				var crest = knee+Vector3.UP*.137
				var moss := Color('466678') if other else Color('627639')
				var dew := Color('83b6b3') if other else Color('abb455')
				var along = (toe-knee).normalized()
				for j in range(-1,2):
					var tip = crest+side*(.062*j)-Vector3.UP*(.018*absf(j))
					var lip = tip+along*(.154+.039*j)-Vector3.UP*.034
					_face(tip-side*.052,tip+side*.052,lip,moss,-3)
					_face(tip-side*.036,tip+Vector3.UP*.038,lip,dew,-3)
			if i%2==0:
				var r = rng.randf_range(.17,.36)
				rock(toe-side*.18,Vector2(r,r*.73),r*.72,angle,i,true)
			spray(toe+side*.16-Vector3.UP*.04,rng.randf_range(.18,.43),i,false,i%3==1)
			for j in 5:
				var foot = toe*rng.randf_range(.82,1.6)+side*rng.randf_range(-.34,.34)
				world = origin+foot*factor
				foot.y = .024+(Mountain.height(world.x,world.z)-ground)/factor
				_sprig(foot,_dir(rng.randf_range(0,TAU)),rng.randf_range(.075,.15),-.06,rng.randi_range(1,3))

	func grow(origin: Vector3,kind: int,seed_index: int,factor: float):
		rng.seed = seed_index
		species = kind
		leaves = MOON[kind] if other else DAY[kind]
		wood = ASH if other else BARK
		var phase = rng.randf_range(0,TAU)
		_roots(origin,factor,phase)
		var lean = _dir(phase)*(.46 if species==PINE else (.11 if species==GINKGO else .28))
		var top = 4.95 if species==PINE else (5.16 if species==GINKGO else 4.37)
		var spine: Array[Vector3] = [Vector3.DOWN*.29,Vector3.UP*.32,Vector3.UP*1.14+lean*.54]
		var girth: Array[float] = [.52,.32,.245]
		var branches = 10 if species==PINE else 12
		for j in branches:
			var level = float(j)/(branches-1)
			var height = lerpf(1.67 if species==PINE else 1.31,top-(.42 if species==PINE else 1.23),level)
			var crook = lean*sin(.84*j+1.4)+lean.cross(Vector3.UP)*sin(j*.52)*.44
			var start = Vector3.UP*height+crook
			spine.append(start)
			girth.append(lerpf(.22,.077,level))
			var u = _dir(phase+2.4*j+rng.randf_range(-.29,.29))
			_branch(start,u,level)
		var leader = Vector3.UP*top+lean*.64
		spine.append(leader)
		girth.append(.025)
		_limb(spine,girth,10)
		_pad(leader,.91,_dir(phase),true)
