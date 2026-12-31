extends RefCounted

const DIRECTIONS = [Vector2.RIGHT,Vector2.DOWN,Vector2.LEFT,Vector2.UP]

static func blocked(w,side: int,p: Vector2,next: Vector2) -> bool:
	if w.space.ground_blocked(w,next,bool(side)): return true
	# A diagonal probe must not slip through two touching fence corners.
	if roundi(p.x)==roundi(next.x) or roundi(p.y)==roundi(next.y): return false
	return w.space.ground_blocked(w,Vector2(next.x,p.y),bool(side)) and w.space.ground_blocked(w,Vector2(p.x,next.y),bool(side))

static func clear(w,side: int,start: Vector2,end: Vector2) -> bool:
	var p = start
	while p!=end:
		var next = p.move_toward(end,.2)
		if blocked(w,side,p,next): return false
		p = next
	return true

# A trough occupies its own tile; approach its near face, never its solid centre.
static func _approach(p: Vector2,target: Vector2,station: bool) -> Vector2:
	if not station: return target
	var d = p-target
	var span = maxf(absf(d.x),absf(d.y))
	return target+d*(.51/span) if span>.51 else p

static func within_reach(w,a,target: Vector2,station: bool) -> bool:
	return a.p.distance_squared_to(target)<=(1.56 if station else 1.) and clear(w,a.side,a.p,_approach(a.p,target,station))

# Return the first waypoint, or null if the trip cannot be made. A straight
# segment is the common case. Search at most one maximum-sized pen otherwise.
static func waypoint(w,a,target: Vector2,area: Rect2i,station: bool):
	var bounded = area.has_area()
	if bounded and not area.has_point(Vector2i(target.round())): return null
	var end = _approach(a.p,target,station)
	if clear(w,a.side,a.p,end): return end
	var start = a.p.round()
	var queue = [start]
	var first = {start:start}
	var cursor = 0
	while cursor<queue.size() and cursor<400:
		var at = queue[cursor]
		cursor += 1
		if at!=start and at.distance_squared_to(target)<=1. and clear(w,a.side,at,_approach(at,target,station)):
			return first[at]
		for dir in DIRECTIONS:
			var next = at+dir
			if next in first: continue
			if bounded and area.has_point(Vector2i(at)) and not area.has_point(Vector2i(next)): continue
			if not clear(w,a.side,a.p if at==start else at,next): continue
			first[next] = next if at==start else first[at]
			queue.append(next)
	return null
