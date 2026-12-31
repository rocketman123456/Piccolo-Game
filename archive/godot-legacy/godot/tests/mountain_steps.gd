extends SceneTree

const Mountain = preload('res://mountain.gd')
const Sacred = preload('res://sacred_art.gd')

# Inspect the actual courses sent to the mesh, including both coping stones.
class Courses extends Sacred.Stonework:
	var cells := {}
	var origin: Vector2
	var direction: Vector2
	var width: float
	var previous := -INF
	var landing := Vector2.ZERO
	var platform := -INF

	func slab(p: Vector3,right: Vector3,half: float,depth: float,_tone: Color):
		var center = Vector2(p.x,p.z)
		var offset = center-origin
		var along = direction.dot(offset)
		if absf(direction.cross(offset))<width:
			assert(p.y >= previous-.001,str('Descending stone at ',p))
			previous = p.y
			if along>landing.x and along<landing.y:
				if platform == -INF: platform = p.y
				assert(absf(p.y-platform)<.001,str('Uneven platform at ',p))
		var u = Vector2(right.x,right.z)*half
		var v = direction*depth
		var corners = PackedVector2Array([center-u-v,center+u-v,center+u+v,center-u+v])
		var radius = u.abs()+v.abs()
		var bounds = Rect2(center-radius,radius*2)
		for z in range(floori(bounds.position.y),ceili(bounds.end.y)):
			for x in range(floori(bounds.position.x),ceili(bounds.end.x)):
				var bucket = cells.get_or_add(Vector2i(x,z),[])
				for tile in bucket:
					if bounds.intersects(tile[0]):
						assert(Geometry2D.intersect_polygons(corners,tile[1]).is_empty(),str('Overlapping steps at ',center))
				bucket.append([bounds,corners])

var art = Sacred.new()
var stone = Courses.new(false)

func check(start: Vector2,dir: Vector2,length: float,width: float,first: float,rest: float):
	stone.origin = start
	stone.direction = dir
	stone.width = width
	stone.landing = Vector2(first,first+rest)
	stone.platform = -INF
	stone.previous = -INF
	art._stairs(stone,start,dir,length,width,first,rest)
	assert(stone.previous > Mountain.footing(start+dir*length))
	if rest>0: assert(is_finite(stone.platform))

func _initialize():
	art.gold = 'e7aa51'
	art.flame = 'ffbd5922'
	for run in Mountain.COURT_RUNS:
		check(Vector2(0,run.w),Vector2.UP,run.w-run.x,2.24,run.w-run.z,run.z-run.y)
	for path in [Mountain.MAIN]+Mountain.RIMS+Mountain.BRANCHES.values():
		for i in range(1,path.size()):
			var a = path[i-1]
			var b = path[i]
			if not Mountain.has_steps(a,b): continue
			var start = Vector2(a.x,a.z)
			var end = Vector2(b.x,b.z)
			var length = start.distance_to(end)
			var main = path == Mountain.MAIN
			var rest = Mountain.landing_span(length) if main else 0.
			check(start,start.direction_to(end),length,(3. if main else 1.6)*.76,(length-rest)*.5,rest)
	for j in 41:
		var p = Vector2(0,17+j*.075)
		assert(Mountain.walkable(p) and Mountain.trail(p.x,p.y) and is_equal_approx(Mountain.footing(p),-3.),str(p))
	print('Mountain stairs: clear footprints, level landings and walkable court turn OK')
	quit()
