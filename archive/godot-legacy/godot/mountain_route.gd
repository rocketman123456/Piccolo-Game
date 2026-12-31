extends RefCounted

const Mountain = preload('res://mountain.gd')
const DIRECTIONS = [Vector2.LEFT,Vector2.RIGHT,Vector2.UP,Vector2.DOWN]
var town
var goal: Vector2
var prefer_trail: bool
var radius: float
var buckets := {}
var pending := 0
var priority := 0

# Keep edges axial, like town.walk, and pass each accepted foot position on
# to the next collision query. Probe only when an edge reaches the front.
func clear(a: Vector2,b: Vector2) -> bool:
	var count = ceili(a.distance_to(b)/.08)
	var prev = a
	for i in range(1,count+1):
		var p = a.lerp(b,float(i)/count)
		if not town.passable(p,prev,town.cabin): return false
		prev = p
	return true

func offer(a: Vector2,b: Vector2,depth: int,step: float):
	var d = (goal-b).abs()
	var score = depth+roundi(2*(d.x+d.y)/step)
	if prefer_trail and not Rect2(-32,0,64,17).has_point(b) and not Mountain.trail(b.x,b.y,-.35):
		score += roundi(90/step)
	if not buckets.has(score): buckets[score] = []
	buckets[score].append([a,b,depth])
	priority = mini(priority,score) if pending else score
	pending += 1

func search(world,end: Vector2,route: PackedVector2Array,road: bool,tolerance: float) -> bool:
	town = world
	goal = end
	prefer_trail = road
	radius = tolerance
	if town.player.distance_to(goal) <= radius: return true
	# World-aligned metres hit the centres of gates and pickup cells. Quarter
	# cells also fit between offset trunks or through a narrow building exit.
	return grid(route,1.,5000) or grid(route,.25,12000)

func grid(route: PackedVector2Array,step: float,budget: int) -> bool:
	var start: Vector2 = town.player
	var base = (start/step).floor()*step
	var parent = {}
	buckets.clear()
	pending = 0
	# Join the lattice from either side, using both possible axis orders.
	var limit = (start/step).ceil()*step
	for x in [base.x,limit.x] if base.x != limit.x else [base.x]:
		for y in [base.y,limit.y] if base.y != limit.y else [base.y]:
			var seed = Vector2(x,y)
			for corner in [Vector2(x,start.y),Vector2(start.x,y)]:
				if not clear(start,corner): continue
				offer(corner,seed,0,step)
				if corner == seed: break
	while pending and parent.size()<budget:
		while buckets[priority].is_empty():
			priority += 1
			while not buckets.has(priority): priority += 1
		var edge = buckets[priority].pop_back()
		pending -= 1
		var p: Vector2 = edge[1]
		if parent.has(p) or not clear(edge[0],p): continue
		parent[p] = edge[0] if edge[0] != p else start
		if p.distance_to(goal) <= radius:
			var direction = Vector2.ZERO
			while p != start:
				# Only the initial off-grid corner has no lattice parent.
				var prev: Vector2 = parent.get(p,start)
				var dir = (p-prev).sign()
				if dir != direction: route.append(p)
				direction = dir
				p = prev
			return true
		for dir in DIRECTIONS:
			var q = p+dir*step
			if not parent.has(q): offer(p,q,edge[2]+1,step)
	return false
