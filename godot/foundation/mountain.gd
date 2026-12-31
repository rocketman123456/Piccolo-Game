extends 'res://foundation/resource_area.gd'
const BOUNDS = Rect2(-14,-11,28,22)
const WOODS = [Vector2(-8.5,2.4),Vector2(-9.5,-3),Vector2(8.5,4.8),Vector2(4.7,-5.7),
	Vector2(-6.5,-5.5),Vector2(-10.5,6.5),Vector2(9.5,-4.5),Vector2(10.5,.5),
	# The first eight entries retain their legacy save order.
	Vector2(-11.2,-7),Vector2(-11.2,-1),Vector2(-11.2,4),
	Vector2(11.2,-7),Vector2(11.2,-2),Vector2(11.2,6),
	Vector2(-8,-8.5),Vector2(-3,-8.5),Vector2(2,-8.5),Vector2(7,-8.5)]
const ACCESS = Rect2(-1.25,-11,2.5,1.75)
const ENTRANCE = Vector2(0,-10.65)
const LOOSE = [Vector2(-.25,1.42),Vector2(.23,2.13),Vector2(-.28,2.87),Vector2(.31,3.42),
	Vector2(-.6,4.2),Vector2(.08,4.9),Vector2(-1.26,5.8),Vector2(-2.6,6.14),
	Vector2(-3.5,5.8),Vector2(-5,6.62),Vector2(-5.8,5.68),Vector2(-6.8,6.3),
	Vector2(-.22,-.42),Vector2(.33,-1.35),Vector2(-.34,-2.49),Vector2(.06,-3.33),
	Vector2(1.14,-4.24),Vector2(-1.5,-5.83),Vector2(-2.5,-6.28),Vector2(3.12,-4.05),
	Vector2(4,4.1),Vector2(5.25,3.7),Vector2(6.5,4.25),Vector2(7.6,3.86)]
const MAX_TREES = 30
const MATURE = 5
var forest: Dictionary = {}
var timber: ArrayMesh

var piles: Dictionary[Vector2,String]
var models := {}

func resource(i: int) -> String:
	return 'stone' if i < loose_count and nodes[i].multimesh == models.stone else 'twig'

func sync_ground():
	# Reuse the two pile meshes. Only the range before the trees changes size.
	while loose_count > piles.size():
		loose_count -= 1
		nodes[loose_count].free()
		nodes.remove_at(loose_count)
	while loose_count < piles.size():
		var layer := MultiMeshInstance3D.new()
		add_child(layer)
		nodes.insert(loose_count,layer)
		loose_count += 1
	points.assign(piles.keys())
	for i in loose_count:
		var p := points[i]
		var layer := nodes[i] as MultiMeshInstance3D
		layer.multimesh = models[piles[p]]
		layer.position = Vector3(p.x,0,p.y)
		layer.rotation.y = (hash(p)%240)*.01
		layer.show()
	sync_trees()

func sync_trees():
	points.resize(loose_count)
	points.append_array(forest.keys())
	while nodes.size() > points.size(): nodes.pop_back().free()
	for i in range(loose_count,points.size()):
		if i == nodes.size():
			var tree := MeshInstance3D.new()
			tree.mesh = timber
			add_child(tree)
			nodes.append(tree)
		var p := point(i)
		var wood := nodes[i]
		wood.position = Vector3(p.x,0,p.y)
		var variation := hash(p)
		wood.rotation.y = (variation%30)*2.4
		wood.scale = Vector3.ONE*(.92+.045*(variation%5))*float(forest[p])/MATURE
		wood.show()

func mount():
	bounds = BOUNDS
	portal = ENTRANCE
	tool_id = 'axe'
	prepare_trees()
	_draw_outskirts(BOUNDS)
	for i in 1280:
		var x = rng.randf_range(bounds.position.x,bounds.end.x)
		var z = rng.randf_range(bounds.position.y,bounds.end.y)
		patch(x,-.011,z,rng.randf_range(.1,.7),rng.randf_range(.07,.35),['93ac62','94ae68','779a59','86a15b'])
		if i%12 == 0 and (absf(x)>7.6 or absf(z)>6.8): wildflowers(x,z)
	path(0,0,1.35,bounds.size.y)
	path(-4.5,6,8,1.05)
	box(4,.011,.5,6.04,.022,5.04,'80523d')
	for side in [-1,1]:
		box(side*2.5,1.32,bounds.position.y-1.35,2.7,2.64,2.6,'544e56')
		box(side*2.3,2.83,bounds.position.y-1.7,2.5,.6,2.64,'777466')
	box(0,1.2,bounds.position.y-1.12,2.5,2.4,1.3,'221e29')
	box(0,2.89,bounds.position.y-1.3,3.4,.9,2.4,'6a6461')
	passage(bounds.position.y-.15,'旧矿洞')
	finish()
	# Keep the player cutout on solid trees independent of the building silhouette.
	wood_sight.shader = sight.shader
	timber = _timber_mesh()
	var layer = Art.new()
	layer.sight = sight
	layer.cube = cube
	draw_stone(layer)
	layer.finish()
	models.stone = layer.get_child(0).multimesh
	layer.box(0,.083,0,.52,.09,.085,'784027')
	layer.box(0,.134,0,.5,.018,.055,'d9954f')
	layer.box(.26,.084,0,.024,.079,.081,'f0ce85')
	layer.box(.06,.085,.09,.075,.082,.22,'935836')
	layer.box(.13,.122,.19,.14,.046,.084,'cfdb64')
	layer.finish()
	models.twig = layer.get_child(1).multimesh
	layer.free()
	sync_ground()

# Model in Orchard pixels, with the ground at zero and depth along Z.
const TREE_PIXEL := 4.4/120.0
const BARK_TONES := [1,2,3,2,1,3,4,2,1,2]

func _timber_mesh() -> ArrayMesh:
	var mesh := SurfaceTool.new()
	mesh.begin(Mesh.PRIMITIVE_TRIANGLES)
	mesh.set_material(wood_sight)
	var knee := Vector3(-3,28,1)
	var fork := Vector3(4,47,-2)
	_limb(mesh,Vector3(0,-2,0),knee,7,5.5)
	_limb(mesh,knee,fork,5.5,4.5)
	_limb(mesh,fork,Vector3(-3,83,1),4.5,2)
	for i in 5:
		var out := Vector3.RIGHT.rotated(Vector3.UP,i*TAU/5+.3)
		_limb(mesh,Vector3(-1,12,0),out*16-Vector3.UP*2,5,1.5)
	for i in 4:
		var out := Vector3.RIGHT.rotated(Vector3.UP,i*PI*.5+.15)
		var start := knee.lerp(fork,.12+.18*i)
		var elbow := out*21+Vector3.UP*(44+i*2)
		_limb(mesh,start,elbow,4,2.6)
		_limb(mesh,elbow,out*38+Vector3.UP*59,2.6,1)
		_limb(mesh,elbow,out*24+Vector3.UP*76,2.4,1)
		var spur := out.rotated(Vector3.UP,.55)*32+Vector3.UP*(55+i*3)
		_limb(mesh,elbow,spur,2.1,.85)
		_limb(mesh,spur,spur+out*6+Vector3.UP*9,1.1,.45)
	# Spread the painted sprays around the trunk instead of stacking flat layers.
	_sprays(mesh,Orchard.BACK,[-10,-12,-24,-4,2,-34])
	_sprays(mesh,Orchard.FRONT,[-6,-5,0,12,20,11,21,15,13,12,31])
	return mesh.commit()

func _limb(mesh: SurfaceTool,start: Vector3,tip: Vector3,base: float,end: float):
	var axis := (tip-start).normalized()
	var radial := axis.cross(Vector3.BACK).normalized()
	var lower := start-axis*base*.35
	var upper := tip+axis*end*.35
	var prev := radial
	var sides := BARK_TONES.size()
	for i in sides:
		var next := radial.rotated(axis,-TAU*(i+1)/sides) if i+1<sides else radial
		var shade: int = BARK_TONES[i]
		_panel(mesh,lower+prev*base,lower+next*base,upper+next*end,upper+prev*end,Orchard.BARK[shade])
		_panel(mesh,lower,lower,lower+next*base,lower+prev*base,Orchard.BARK[1])
		_panel(mesh,upper,upper,upper+prev*end,upper+next*end,Orchard.BARK[1])
		prev = next

func _sprays(mesh: SurfaceTool,boughs: Array,depths: Array):
	const SIDES := 22
	var lower := PackedVector3Array()
	var upper := PackedVector3Array()
	lower.resize(SIDES)
	upper.resize(SIDES)
	for k in boughs.size():
		var b: Array = boughs[k]
		var center := Vector3(b[0]-56,120-b[1],depths[k])
		var reach := Vector3(b[2],b[3],b[2]*.92)
		lower.fill(center-Vector3.UP*reach.y)
		for row in range(1,9):
			var angle := PI*(row/8.0-.5)
			for i in SIDES:
				var phase := TAU*(i+.35*(row%2))/SIDES
				var radius: float = 0.0 if row == 8 else cos(angle)*rng.randf_range(.9,1.15)
				upper[i] = center+reach*Vector3(cos(phase)*radius,sin(angle),sin(phase)*radius)
			for i in SIDES:
				var j := (i+1)%SIDES
				var tone := clampi(b[4]+roundi((row-4.5)*.55)+rng.randi_range(-1,1),0,6)
				_panel(mesh,lower[i],lower[j],upper[j],upper[i],Orchard.LEAF[tone])
				if row in [4,5,6] and (i+row+k)%4 == 0:
					var stem := lower[i].lerp(upper[j],.5)
					var tip := stem+(stem-center).normalized()*3.5+Vector3.UP*1.8
					var edge := (upper[j]-upper[i]).normalized()*1.6
					_panel(mesh,stem,stem.lerp(tip,.45)-edge,tip,stem.lerp(tip,.45)+edge,Orchard.LEAF[mini(6,tone+1)])
			var swap := lower
			lower = upper
			upper = swap

# Adjacent facets share exact edges. Omit the collapsed triangle at each pole.
func _panel(mesh: SurfaceTool,a: Vector3,b: Vector3,c: Vector3,d: Vector3,color: Color):
	mesh.set_color(color)
	mesh.set_normal((d-b).cross(c-a).normalized())
	if a != b:
		mesh.add_vertex(a*TREE_PIXEL)
		mesh.add_vertex(b*TREE_PIXEL)
		mesh.add_vertex(c*TREE_PIXEL)
	if c != d:
		mesh.add_vertex(a*TREE_PIXEL)
		mesh.add_vertex(c*TREE_PIXEL)
		mesh.add_vertex(d*TREE_PIXEL)

