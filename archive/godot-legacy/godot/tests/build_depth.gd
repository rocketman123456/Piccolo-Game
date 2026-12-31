extends RefCounted

const Art = preload('res://art.gd')
const Build = preload('res://wild_build.gd')
const Detail = preload('res://mountain_detail.gd')
const CUBE = AABB(Vector3(-.5,-.5,-.5),Vector3.ONE)
const EPS = .0001

# Flush butt joints are fine. Two outward faces occupying the same patch are not.
func _check(art,id) -> Array[AABB]:
	assert(not art.transforms.is_empty(),id)
	var boxes: Array[AABB] = []
	for t in art.transforms: boxes.append(t*CUBE)
	art.transforms.clear()
	art.colors.clear()
	for i in boxes.size():
		var box = boxes[i]
		for j in i:
			var other = boxes[j]
			var overlap = box.intersection(other).size
			if overlap[overlap.min_axis_index()]<EPS: continue
			for axis in 3:
				assert(absf(box.position[axis]-other.position[axis])>EPS,str(id,box,other))
				assert(absf(box.end[axis]-other.end[axis])>EPS,str(id,box,other))
	return boxes

func _deck(w,b,art,k,id,turn):
	var y = w.height(k)+2.
	b.data.heights[k] = y
	b.data.floors[k] = id
	b.data.turns[k] = [turn,0,0]
	b.draw(w,art,Vector2i(1,0))
	var boxes = _check(art,id)
	var supported = 0
	for box in boxes:
		if box.position.y<y-1.:
			assert(box.end.y<y-EPS,id)
			supported += 1
	assert(supported==4,id)
	if id not in Build.STAIRS: return
	for i in 5:
		var p = w.pos(k)+Vector2(Build.DIR[turn].x,Build.DIR[turn].z)*(.4-.2*i)
		var top = -INF
		for box in boxes:
			if box.has_point(Vector3(p.x,box.get_center().y,p.y)): top = maxf(top,box.end.y)
		assert(absf(top-b.ground(p,w.other))<EPS,str(id,p,top))

func _stable_detail():
	# Both patches end at the mountain boundary. Skipping the first row must
	# leave every vertex of the shared rows in exactly the same place.
	var full = Detail.new(false)
	var cropped = Detail.new(false)
	full.hillside(Vector2(76,76))
	cropped.hillside(Vector2(76,77))
	var a = full.mesh.commit_to_arrays()[Mesh.ARRAY_VERTEX]
	var b = cropped.mesh.commit_to_arrays()[Mesh.ARRAY_VERTEX]
	assert(a.size()>b.size() and not b.is_empty())
	assert(a.slice(a.size()-b.size())==b)

func run(w):
	var b = Build.new()
	var art = Art.new()
	var k = Vector3i(21,int(w.other),9)
	for turn in 4:
		for id in Build.FLOORS: _deck(w,b,art,k,id,turn)
		for id in Build.PLACES+['剖墙','梯口','鸡窝','干草堆','饲料槽','饮水槽','稻草人','鸡舍','牛棚','马厩','宠物窝','蜂箱','孵化箱']:
			if id in Build.FLOORS or id in Build.ROOFS: continue
			b.carpentry.draw(art,k,0.,id,turn,false,true)
			_check(art,id)
		for id in Build.DOORS:
			b.carpentry.draw(art,k,0.,id,turn,true)
			_check(art,id)
		for roof in Build.ROOFS:
			b.carpentry.draw(art,k,0.,'木墙',turn)
			b.carpentry.draw(art,k,0.,roof,turn)
			_check(art,roof)
	art.free()
	_stable_detail()
