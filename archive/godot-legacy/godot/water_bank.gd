extends 'res://mountain_detail.gd'

# Six triangles incident on a terrain vertex, in the same winding as Mountain.
const FAN = [Vector3i.RIGHT,Vector3i.BACK,Vector3i(-1,0,1),Vector3i.LEFT,Vector3i.FORWARD,Vector3i(1,0,-1)]
const SIDES = [Vector3i.RIGHT,Vector3i.BACK,Vector3i.LEFT,Vector3i.FORWARD]
const WET = [Color('374c43'),Color('363c59')]
const SHOAL = [Color('56aca1'),Color('698abc')]
const LACE = [Color('a7dacc'),Color('a0bde1')]
const STONE = [Color('96937b'),Color('777d9b')]
const EARTH = [Color('86704a'),Color('66597a')]

func _init(layer: bool):
	super(layer)

# The contour belongs to the edge, not the chunk. Intersect the bed with the
# water plane; stop short of a lower neighbour (outfall or player excavation).
func _crossing(w,k: Vector3i,n: Vector3i,h: float,slope: float) -> Vector3:
	var level = h+slope*(n.z-k.z)
	var depth = h-w.height(k)
	var limit = .5 if n in w.water.data.tiles else .9
	var t = minf(limit,depth/(depth+maxf(0.,w.height(n)-level)))
	return Vector3(k.x,h,k.z).lerp(Vector3(n.x,level,n.z),t)

func _strip(a: Vector3,b: Vector3,c: Vector3,d: Vector3,color: Color,band: float = -2.):
	_face(a,d,c,color,band,b)

func _shore(w,k: Vector3i,a: Vector3,b: Vector3,inside_a: Vector3,inside_b: Vector3,river: bool,bridge: bool):
	var layer = k.y
	var pick = posmod(hash(k)+hash(a.snapped(Vector3.ONE*.01)),97)
	var stone = w.water.data.tiles[k]=='神社泉池'
	var band = -5. if river else -4.
	var inner_a = a.lerp(inside_a,.24)
	var inner_b = b.lerp(inside_b,.24)
	var lip_a = a.lerp(inside_a,.065)
	var lip_b = b.lerp(inside_b,.065)
	_strip(inner_a,inner_b,lip_b,lip_a,SHOAL[layer],band)
	_strip(lip_a,lip_b,b,a,LACE[layer],band)
	var up = Vector3.UP*(.14 if stone else .08)
	var crest_a = a+up
	var crest_b = b+up
	var back_a = a.lerp(inside_a,-.22)
	var back_b = b.lerp(inside_b,-.22)
	var ground_a = w.terrain_height(Vector2(back_a.x,back_a.z),other)
	var ground_b = w.terrain_height(Vector2(back_b.x,back_b.z),other)
	back_a.y = maxf(crest_a.y,ground_a+.025)
	back_b.y = maxf(crest_b.y,ground_b+.025)
	var cap = STONE[layer] if stone else (SHALE if other else BASALT)[1+pick%3]
	_strip(a,b,crest_b,crest_a,WET[layer])
	_strip(crest_a,crest_b,back_b,back_a,cap)
	# Close the outside even where the next vertex is below the waterline.
	var foot_a = back_a
	var foot_b = back_b
	foot_a.y = ground_a-.05
	foot_b.y = ground_b-.05
	_strip(back_a,back_b,foot_b,foot_a,WET[layer])
	if bridge or a.distance_squared_to(b)<.09: return
	var mid = (a+b)*.5
	if stone:
		var joint = (b-a)*.022
		var top = (back_a+back_b)*.5
		var lift = Vector3.UP*.004
		_strip(mid+up-joint+lift,mid+up+joint+lift,top+joint+lift,top-joint+lift,WET[layer])
	elif pick%3!=0:
		var r = .15+.028*(pick%6)
		rock(mid,Vector2(r,r*.74),r*.77,pick,pick,pick%4==0)
	if pick%5==1: spray(a,.38+.05*(pick%6),pick,true,w.season in ['秋','冬'])

func natural(w,k: Vector3i,h: float,river: bool,bridge: bool):
	var water = w.water
	var slope = water.RIVER_SLOPE if river else 0.
	var color = Color('475f95' if other else '307c89') if river else Color('516e9c' if other else '408d92')
	var band = -5. if river else -4.
	var center = Vector3(k.x,h,k.z)
	var mask = 0
	for i in 6:
		var n = k+FAN[i]
		var kind = water.data.tiles.get(n)
		if kind not in water.WILD or (kind in water.RIVER)!=river: continue
		if absf(water.surface(w,n)-h-slope*FAN[i].z)<.0001: mask |= 1<<i
	for i in 6:
		var j = (i+1)%6
		var u = k+FAN[i]
		var v = k+FAN[j]
		var left = mask & (1<<i)
		var right = mask & (1<<j)
		# Each triangle is emitted by its lexicographically first wet vertex.
		if (left and u<k) or (right and v<k): continue
		var p = Vector3(u.x,water.surface(w,u) if left else h,u.z)
		var q = Vector3(v.x,water.surface(w,v) if right else h,v.z)
		if left and right:
			_face(center,p,q,color,band)
			continue
		var first = p if left else center
		var last = q if right else center
		var a = _crossing(w,u if left else k,v if left else u,first.y,slope)
		var b = _crossing(w,v if right else k,u if right else v,last.y,slope)
		var ia = a.lerp(first,.24)
		var ib = b.lerp(last,.24)
		if left: _face(center,p,ia,color,band,ib)
		elif right: _face(center,ia,ib,color,band,q)
		else: _face(center,ia,ib,color,band)
		var covered = bridge or (left and w.build.has_at(u,'木桥')) or (right and w.build.has_at(v,'木桥'))
		_shore(w,k,a,b,first,last,river,covered)

func _point(w,p: Vector2,rise: float) -> Vector3:
	return Vector3(p.x,w.terrain_height(p,other)+rise,p.y)

# Match the terrain's diagonal exactly, including the corners of dug ponds.
func basin(w,k: Vector3i,kind: String,flowing: bool,deep: bool,bridge: bool):
	var center = Vector2(k.x,k.z)
	var color = Color('4c669f' if other else ('246977' if deep else '408b98')) if flowing else Color('755b45')
	var rise = .065 if flowing else .015
	var band = -4. if flowing else -2.
	for i in 2:
		for j in 2:
			var p = center+Vector2(i-1,j-1)*.5
			var a = _point(w,p,rise)
			var b = _point(w,p+Vector2(.5,0),rise)
			var c = _point(w,p+Vector2(0,.5),rise)
			var d = _point(w,p+Vector2(.5,.5),rise)
			_face(a,b,c,color,band)
			_face(c,b,d,color,band)
	var tank = kind=='蓄水池'
	var cap = STONE[k.y] if tank else EARTH[k.y]
	var top = .26 if tank else (.095 if bridge else .13)
	var width = .115 if tank else .075
	var rims = 0
	for i in 4:
		var n = k+SIDES[i]
		if not tank and w.water.data.tiles.get(n)==kind and (n in w.water.data.flow)==flowing:
			if is_equal_approx(w.height(n),w.height(k)): continue
		rims |= 1<<i
	for i in 4:
		if not (rims & (1<<i)): continue
		var normal = Vector2(SIDES[i].x,SIDES[i].z)
		var along = Vector2(-normal.y,normal.x)
		var edge = center+normal*.5
		var up = Vector3.UP*(top-rise)
		for segment in 2:
			var start = edge+along*((segment-1)*.5)
			var end = edge+along*(segment*.5)
			var inner_a = start-normal*width
			var inner_b = end-normal*width
			if segment==0 and rims & (1<<((i+3)%4)): inner_a += along*width
			if segment==1 and rims & (1<<((i+1)%4)): inner_b -= along*width
			var a = _point(w,inner_a,rise)
			var b = _point(w,inner_b,rise)
			var c = _point(w,end,top)
			var d = _point(w,start,top)
			_strip(a,b,b+up,a+up,WET[k.y] if flowing else cap.darkened(.32))
			_strip(a+up,b+up,c,d,cap)
			_strip(d,c,c-Vector3.UP*top,d-Vector3.UP*top,cap.darkened(.25))
