extends 'res://foundation/resource_area.gd'

const LOOSE = 6
const VEINS = 8
const TOTAL = LOOSE+VEINS
const FLOOR = Rect2(-5.7,-4.6,11.4,9.2)
const ENTRY = Vector2(0,-3.7)

func mount():
	bounds = FLOOR
	portal = Vector2(0,-4.35)
	spawn = ENTRY
	material_id = 'stone'
	tool_id = 'pick'
	loose_count = LOOSE
	box(0,-.18,0,70,.24,70,'211e2a')
	box(0,-.09,0,13,.18,11,'645b60')
	for i in 210:
		patch(rng.randf_range(-6,6),.002,rng.randf_range(-5,5),rng.randf_range(.12,.7),rng.randf_range(.09,.32),['524e59','776965','584e56'])
	for side in [-1,1]:
		for x in range(-6,7):
			if side == -1 and abs(x) <= 1: continue
			_wall(x,side*5.4)
		for z in range(-4,5): _wall(side*6.45,z)
		for z in [-2.8,2.8]:
			box(side*6,1,z,.22,2,.26,'82523a')
			box(side*5.79,1.52,z,.24,.34,.24,'ffbd62')
			glow(side*5.65,1.52,z,'ffb65c',2.8)
	box(0,1.1,-5.32,3,2.2,.52,'211d26')
	passage(-4.95,'回北山')
	finish()
	wood_sight.shader = sight.shader
	for i in TOTAL:
		var rock = Art.new()
		rock.cube = cube
		rock.sight = sight
		add_child(rock)
		nodes.append(rock)
		if i < LOOSE:
			draw_stone(rock)
		else:
			rock.box(0,.24,0,1.05,.48,.82,'464557')
			rock.box(-.08,.56,0,.77,.3,.66,'77788b')
			rock.box(.41,.21,.24,.46,.42,.51,'626279')
			for j in 3:
				rock.box(-.26+j*.22,.73-j*.07,.12+j*.12,.14,.19,.19,'9fd8dc')
		rock.finish()
	layout()

func _wall(x: float,z: float):
	var h := rng.randf_range(1.25,2.3)
	box(x,h*.5,z,1.26,h,1.25,pick(['443e50','393746','50495a']))
	box(x,h,z,1.06,.22,1.1,'625968')

func layout():
	# One deposit per cell; keep the track and a walking gap clear even at maximum jitter.
	var cells: Array[Vector2] = []
	for row in 4:
		for col in 5:
			if not row and col == 2: continue
			cells.append(Vector2((col-2)*2.25,(row-1.5)*2.15))
	points.clear()
	for i in TOTAL:
		var p: Vector2 = cells.pop_at(rng.randi_range(0,cells.size()-1))
		p += Vector2(rng.randf_range(-.18,.18),rng.randf_range(-.18,.18))
		points.append(p)
		nodes[i].position = Vector3(p.x,0,p.y)
		nodes[i].rotation.y = rng.randf_range(-PI,PI)
	refresh()
