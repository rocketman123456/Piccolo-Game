extends RefCounted

# One indexed surface per streamed patch. Negative UV bands distinguish stone
# and foliage from the shared architectural material without extra draw calls.
const Mountain = preload('res://mountain.gd')
const BASALT = [Color('3b3933'),Color('585548'),Color('756c55'),Color('978665')]
const SHALE = [Color('2b2e47'),Color('454864'),Color('596481'),Color('8485a1')]
const BLOSSOMS = [Color('fff1ba'),Color('ffc469'),Color('ffaaa0'),Color('f2e6ff')]
const MOONBELLS = [Color('85f6ffc2'),Color('bdcbffd6'),Color('8ebaffc9'),Color('caeeffd8')]
var mesh := SurfaceTool.new()
var count := 0
var other: bool

func _init(layer: bool):
	other = layer
	mesh.begin(Mesh.PRIMITIVE_TRIANGLES)

func finish(a):
	if not count: return
	var node = MeshInstance3D.new()
	node.mesh = mesh.commit()
	node.material_override = a.sight
	a.add_child(node)

func _face(a: Vector3,b: Vector3,c: Vector3,color: Color,band: float,d = null):
	mesh.set_normal((c-a).cross(b-a).normalized())
	mesh.set_uv(Vector2(0,band))
	mesh.set_color(color)
	mesh.add_vertex(a)
	mesh.add_vertex(b)
	mesh.add_vertex(c)
	mesh.add_index(count)
	mesh.add_index(count+1)
	mesh.add_index(count+2)
	if d!=null:
		mesh.add_vertex(d)
		mesh.add_index(count)
		mesh.add_index(count+2)
		mesh.add_index(count+3)
		count += 1
	count += 3

# Broken ledges with clipped corners and an off-centre upper lip.
func rock(p: Vector3,radius: Vector2,h: float,yaw: float,seed_index: int,moss: bool):
	var shades = SHALE if other else BASALT
	var shade = shades[seed_index%3]
	var cap = Color('507685' if other else '657637') if moss else shades[1+seed_index%3]
	var frame = Basis(Vector3.UP,yaw)
	var crown = p+Vector3.UP*h
	var foot = PackedVector3Array()
	var rim = PackedVector3Array()
	var top = PackedVector3Array()
	for i in 7:
		var angle = i*TAU/7+.11*sin(seed_index+i*3.4)
		var r = frame*Vector3(cos(angle)*radius.x,0,sin(angle)*radius.y)*(.92+.12*cos(i*7.8+seed_index))
		foot.append(p+r*.87-Vector3.UP*h*1.28)
		rim.append(p+r+Vector3.UP*h*(.48+.17*sin(angle*3+seed_index)))
		top.append(crown+r*.76+frame.x*radius.x*.1-Vector3.UP*h*(.10+.08*cos(angle*2)))
	for i in 7:
		var j = (i+1)%7
		_face(foot[i],foot[j],rim[j],shade,-2,rim[i])
		_face(rim[i],rim[j],top[j],cap if moss and (i+seed_index)%3==0 else shades[1+seed_index%3],-2,top[i])
		_face(top[i],top[j],crown,cap,-2)

# Coursed stone embedded into the slope. The back and underside are buried;
# a recessed joint and staggered, chipped noses separate the visible courses.
func _revetment(p: Vector3,grad: Vector2,grade: float,seed_index: int):
	var shades = SHALE if other else BASALT
	var moss = Color('538591' if other else '849344')
	var uphill = Vector3(grad.x,0,grad.y)/grade
	var along = Vector3(uphill.z,0,-uphill.x)
	var rise = clampf(grade*.48,.4,.68)
	for layer in 2:
		var pick = (seed_index+layer*7)%13
		var edge = p+uphill*(layer*.36-.68)+Vector3.UP*((layer-1)*rise+.16)
		edge += along*(.036*(pick-6))
		var half_span = along*(.53+pick*.021)
		var left = edge-half_span
		var right = edge+half_span
		var down = Vector3.DOWN*(rise+.07)
		var lip = Vector3.UP*.085+uphill*.105
		var a = left+lip+along*.07
		var b = right+lip-along*.09
		var back = uphill*.82
		var foot = down+uphill*.075
		var shade = shades[pick%3]
		var cap = moss if layer==1 and pick%4!=0 else shades[2+pick%2]
		_face(left+foot,right+foot,right,shade,-2,left)
		_face(left,right,b,shades[1+pick%3],-2,a)
		_face(a,b,b+back,cap,-2,a+back)
		_face(left+foot+back,left+foot,a,shades[0],-2,a+back)
		_face(right+foot,right+foot+back,b+back,shades[0],-2,b)
		# Bronze weep holes follow the batter of the retaining wall.
		if layer==1 and pick%4==0:
			var center = edge+foot*.44-uphill*.018
			var u = along*.134
			var v = -foot*.23
			_face(center-u-v,center+u-v,center+u+v,Color('7197aa' if other else '65776a'),-2,center-u+v)
			center -= uphill*.009
			u *= .78
			v *= .75
			_face(center-u-v,center+u-v,center+u+v,shades[0].darkened(.64),-2,center-u+v)
			for slot in [-1,0,1]:
				var bar = center+u*(slot*.55)-uphill*.008
				var half_bar = along*.012
				_face(bar-half_bar-v,bar+half_bar-v,bar+half_bar+v,shades[2],-2,bar-half_bar+v)
			var stain = center+foot*.55
			_face(stain-u*.76,stain+u*.38,center+u-v,moss.darkened(.57),-2,center-u-v)
		if layer==1 and pick%4!=0:
			_face(a,left+down*.38-uphill*.05,a+along*.37,moss.darkened(.24),-2)
			if pick%3==1: spray(edge+lip,.29,seed_index,false,false)

# A tilted seam of split columns. The high tooth stands behind two shorter
# fins, with pale fracture lines and trailing vines on the exposed lip.
func _crag(p: Vector3,grad: Vector2,grade: float,seed_index: int):
	var stone = SHALE if other else BASALT
	var moss = Color('528898' if other else '718238')
	var back = Vector3(grad.x,0,grad.y)/grade
	var across = Vector3(back.z,0,-back.x)
	var height = minf(3.5,1.3+grade*.62+.13*(seed_index%5))
	var lean = across*(.21 if seed_index%2==0 else -.21)
	for j in range(-1,2):
		var foot = p+across*(j*.55)-back*(.26*absi(j))
		var h = height*(1.-absi(j)*(.27+.09*posmod(seed_index+j,4)))
		var crown = foot+Vector3.UP*h+lean*h
		var low = foot-Vector3.UP*maxf(1.2,grade)
		var capped = posmod(seed_index+j,3)!=0
		var color = moss if capped else stone[3]
		for i in 5:
			var a = (i+.12*j)*TAU/5
			var b = a+TAU/5
			var u = across*(.39*cos(a))+back*(.57*sin(a))
			var v = across*(.39*cos(b))+back*(.57*sin(b))
			var top_a = crown+u-Vector3.UP*(.12+.11*cos(a))
			var top_b = crown+v-Vector3.UP*(.12+.11*cos(b))
			var base_a = low+u*1.32
			var base_b = low+v*1.32
			var crack = base_a.lerp(top_a,.74)
			_face(base_a,base_b,top_b,stone[(seed_index+i)%3],-2,top_a)
			_face(top_a,top_b,crown,color,-2)
			_face(crack+u*.025,top_b+v*.025,crack+u*.025+Vector3.UP*.064,stone[3],-2)
		if not capped: continue
		spray(crown,.4,seed_index+j,false,false)
		var vine = crown-back*.49-Vector3.UP*.11
		for n in 5+posmod(seed_index+j,6):
			var side = across*(1 if n%2==0 else -1)
			var tail = vine+Vector3.DOWN*.12-back*.034-lean*.12
			var tip = tail+side*.145-back*.04
			var leaf = moss.lightened(.22) if n%3==0 else moss.darkened(.14)
			_face(vine,tail,tip,leaf,-3)
			_face(vine,tip,tail,leaf,-3)
			vine = tail

# A patch shares a petal colour, with short and long stems on opposite sides.
func _flowers(p: Vector3,size: float,seed_index: int,patch: int):
	var petal = MOONBELLS[patch] if other else BLOSSOMS[patch]
	var heart = Color('e3fffba6' if other else 'f99c36')
	var stem = Color('497484' if other else '68803c')
	for i in 3:
		var angle = seed_index+i*2.4
		var lean = Vector3(cos(angle),0,sin(angle))
		var head = p+(Vector3.UP*(.78+.16*i)+lean*.4)*size
		var span = lean.cross(Vector3.UP)*.018
		_face(p-span,p+span,head,stem,-3)
		_face(p+span,p-span,head,stem,-3)
		var u = lean*(.2*size)
		var v = Vector3(-u.z,0,u.x)
		var rim = head+Vector3.UP*.035
		for j in 4:
			var tip = rim+u
			_face(head,tip-v*.56,tip+v*.56,petal,-3)
			u = v
			v = Vector3(-u.z,0,u.x)
		_face(rim-u*.4,rim-v*.4,rim+u*.4,heart,-3,rim+v*.4)

# Bent, folded leaves show a lit ridge and a shaded half at every camera angle.
func spray(p: Vector3,size: float,seed_index: int,reeds: bool,dry: bool):
	var dark = Color('385570' if other else ('806440' if dry else '2d5131'))
	var light = Color('80b5bf' if other else ('d8ae64' if dry else '89a84e'))
	for i in (5 if size<.46 else 7):
		var angle = seed_index*.74+i*2.4
		var radial = Vector3(cos(angle),0,sin(angle))
		var scale = size*(.75+.25*sin(angle*4.1))
		var out = radial*scale*(.39 if reeds else .94)
		var up = Vector3.UP*scale
		var width = radial.cross(Vector3.UP)*scale*(.052 if reeds else .144)
		var bend = p+out*.46+up*(.77 if reeds else .55)
		var tip = p+out+up*(1.4 if reeds else .43+.25*sin(angle))
		var mid = dark.lerp(light,.47+.18*sin(angle))
		var ridge = bend+up*.075
		for s in [-1,1]:
			var edge = bend+width*s
			var first = edge if s<0 else ridge
			var last = ridge if s<0 else edge
			_face(p,first,last,dark,-3)
			_face(tip,last,first,mid if s<0 else light,-3)
			_face(p,last,first,dark,-3)
			_face(tip,first,last,mid,-3)

func hillside(origin: Vector2,w=null):
	var rng = RandomNumberGenerator.new()
	var season = w.season if w else '春'
	var autumn = season in ['秋','冬']
	for j in Mountain.TILE:
		for i in Mountain.TILE:
			var p = origin+Vector2(i,j)
			var x = int(p.x)
			var z = int(p.y)
			if abs(x)>79 or abs(z)>79 or abs(x-Mountain.river_x(z))<4: continue
			var elevation = Mountain.height(x,z)
			var id = Mountain._index(x,z)
			var margin = Mountain.margins[id]
			if margin<-.45 or (abs(x)<13 and z>=-16 and z<=17) or Mountain.reserved(x,z): continue
			var k = Vector3i(x,int(other),z)
			if w and (w.build.in_yard(k) or w.trials.reserved(k) or k in w.water.data.levels or k in w.water.data.tiles or w.build.occupied(w,k) or k in w.mines.data.floor or k in w.mines.data.nodes or k in w.mines.data.pits or k in w.flora.data.cells): continue
			# Paving a cell must not move the remaining plants and rocks in its chunk.
			var cell_seed = hash(Vector2i(x,z))
			rng.seed = cell_seed
			var seed_index = posmod(cell_seed,997)
			var grad = Vector2(Mountain.heights[id+1]-Mountain.heights[id-1],Mountain.heights[id+Mountain.SIZE]-Mountain.heights[id-Mountain.SIZE])*.5
			var grade = grad.length()
			var border = maxi(absi(x),absi(z))>75
			var point = Vector3(x,elevation,z)
			if not border and grade>.66 and margin>1.1 and margin<4.7 and Mountain.roads[id]==1:
				_revetment(point,grad,grade,seed_index)
				continue
			if not border and grade>1.04 and margin>3 and seed_index%9==0 and abs(x-Mountain.river_x(z))>7:
				_crag(point,grad,grade,seed_index)
				continue
			if border or (grade>.82 and margin>1.3):
				if not border and seed_index%3==0: continue
				var h = (.52+.42*sin(x*.51+z*.86)+.54*rng.randf()) if border else minf(.85,.26+grade*.23)
				var yaw = PI*.5-grad.angle()+rng.randf_range(-.24,.24)
				rock(point,Vector2(.71+rng.randf()*.48,.46+rng.randf()*.22),h,yaw,seed_index,seed_index%4==0)
				if seed_index%5==0: spray(point+Vector3.UP*h*.94,.48,seed_index,false,false)
				continue
			var thicket = sin(x*.64+sin(z*.29)*2.)+cos(z*.71+x*.25)
			if grade>.68 or (margin>1.6 and thicket<.72 and seed_index%7!=0) or seed_index%3==0: continue
			var dry = autumn or (z>34 and thicket<.35)
			var flowers = (other or season!='冬') and thicket>.35 and margin>.12
			for n in 2+seed_index%2:
				var q = p+Vector2(rng.randf_range(-.41,.41),rng.randf_range(-.41,.41))
				var base = Vector3(q.x,w.terrain_height(q) if w else Mountain.footing(q),q.y)
				if n==0 and flowers:
					var patch = posmod(hash(Vector2i(x>>3,z>>3)),4)
					_flowers(base,rng.randf_range(.32,.52),seed_index,patch)
				elif n==0:
					var r = rng.randf_range(.09,.24)
					rock(base,Vector2(r,r*.68),r*.47,seed_index,seed_index,not dry)
				else:
					var size = rng.randf_range(.16,.38)+maxf(0,thicket)*.12
					spray(base-Vector3.UP*.025,size,seed_index+n,z< -23,dry)
