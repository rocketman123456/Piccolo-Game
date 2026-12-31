extends 'res://mountain_detail.gd'

const Grove = preload('res://valley_grove.gd')
const Inn = preload('res://valley_inn.gd')
# x, z, species, scale. Leave a gap between the tea eaves and the falls.
const TREES = [
	Vector4(11.1,1.85,0,.92),Vector4(20.1,1.1,0,.82),Vector4(20.3,-4.6,1,1.07),
	Vector4(21.9,-7.8,0,.89),Vector4(26.8,-9.4,1,1.25),Vector4(29.2,-3,0,1.14),
	Vector4(28.6,2.9,2,.95),Vector4(22,4.8,1,.7),Vector4(20.9,-12,2,1.15),
	Vector4(15,-14.2,1,1.2),Vector4(18.9,-14.6,0,.88),Vector4(6.9,-35,2,1.2),
	Vector4(7.5,-39,0,.92),Vector4(11.2,-40.2,1,1.24),Vector4(16,-40,2,1.12),
	Vector4(19,-38.9,2,.81),Vector4(18.7,-33.6,2,1.16),Vector4(8.1,-33,0,.74),
	Vector4(-9,36,1,1.24),Vector4(-8.5,32,0,.79),Vector4(-5.3,30.8,1,1.17),
	Vector4(-2,30.5,1,1.36),Vector4(2.1,32.2,2,.94),Vector4(3.2,36.9,0,.98),Vector4(.3,38.7,1,.72)]

func _init(layer: bool):
	super(layer)

func _point(x: float,z: float) -> Vector3:
	return Vector3(x,Mountain.height(x,z)+.035,z)

func _street(left: int,right: int,start: int,end: int,band: float):
	for z in range(start,end):
		for x in range(left,right):
			var a = _point(x,z)
			var b = _point(x+1,z)
			var c = _point(x,z+1)
			var d = _point(x+1,z+1)
			var tint = Color('85829a') if other else Color('948d7d')
			_face(a,b,c,tint,band)
			_face(c,b,d,tint,band)

# Water volumes have an open, buried base. The darker flanks keep the steps
# readable from the tea street, which looks across rather than up the falls.
func _water_block(corner: Vector3,size: Vector3,tint: Color,band: float):
	var across = Vector3.RIGHT*size.x
	var run = Vector3.BACK*size.z
	var down = Vector3.DOWN*size.y
	var lip = corner+run
	var side = tint.darkened(.16)
	_face(corner,corner+across,lip+across,tint.lightened(.12),band,lip)
	_face(lip,lip+across,lip+across+down,tint,band,lip+down)
	_face(corner,lip,lip+down,side,band,corner+down)
	_face(lip+across,corner+across,corner+across+down,side,band,lip+across+down)
	_face(corner+across,corner,corner+down,side,band,corner+across+down)

func _falls(art):
	# The head disappears into the next rise. Each apron starts inside the
	# drop above it; stagger the lips without leaving gaps between channels.
	var crest = Mountain.height(24,-9)+.14
	var shelf = Mountain.height(25,-7)+.43
	var apron = Mountain.height(24,-6)+.32
	var levels = [crest,shelf,apron,Mountain.WATERLINE]
	var edges = [-10.6,-7.1,-6.15,-4.78]
	var water = Color('559cc9' if other else '409fad')
	var foam = Color('d5f8ff' if other else 'dcfff5')
	for tier in 3:
		var width = .6+tier*.1
		for lane in range(-1,2):
			var x = 24+(lane-.5)*width
			var start = edges[tier]-.34
			var end_z = edges[tier+1]+(.16 if lane==0 else .09*lane)
			var top = levels[tier]+.054*(1-lane)
			var base = levels[tier+1]
			var tint = water.lightened(.09*(1+lane))
			_water_block(Vector3(x,top,start),Vector3(width,top-base+.14,end_z-start),tint,-6)
			# Broken whitewater across the impact, then smaller flecks out on the pool.
			for j in 4:
				var seed_index = tier*12+(lane+1)*4+j
				var h = .16+.09*sin(seed_index*2.4)
				var p = Vector3(x+j*width*.25,base+h,end_z-.06)
				_water_block(p,Vector3(width*.25,h+.04,.31+.11*cos(seed_index)),foam,-8)
				if tier==2:
					var fleck = Vector3(p.x,base+.035,end_z+.42+.28*sin(seed_index*4.))
					_water_block(fleck,Vector3(.15,.06,.17+.08*cos(seed_index)),foam,-8)
	# Keep the solid curtains out of the walking surface without blocking the banks.
	for z in range(-10,-5):
		for lane in range(-1,2):
			art.obstacle(Vector2(24+lane*.68,z),.62)
	for i in 24:
		var angle = i*TAU/24.
		var dir = Vector2(cos(angle),sin(angle))
		var shore = Vector2(24.7,-1.1)
		while Mountain.pool(roundi(shore.x),roundi(shore.y)): shore += dir*.16
		if shore.y < -4.5: continue
		var p = _point(shore.x,shore.y)
		p.y = maxf(p.y,Mountain.WATERLINE)-.1
		rock(p,Vector2(.43,.29),.24+.15*cos(i*2.4),angle,i,true)
		if i%3: spray(p,.56,i,true,false)
	for i in 42:
		var side = -1 if i%2 else 1
		# Leave the west bank open between the inn and the first cascade.
		var x = 24+side*(1.25+fmod(i*.63,2.0 if side<0 else 3.6))
		var z = -6.2-.8*sin(i*1.8)-.58*(i%4)
		var p = _point(x,z)
		rock(p,Vector2(.62+.31*cos(i),.72),.6+.67*absf(sin(i*2.)),i*.73,i,i%3!=0)
		if i%3==0: spray(p,.64,i,true,false)
		art.obstacle(Vector2(x,z),.47)

func draw(a,art):
	Inn.draw(a,other,Vector3(9,0,0),art._lot)
	_street(5,20,2,5,-7)
	_street(13,20,1,2,-7)
	_street(13,19,5,6,-7)
	_street(19,21,-8,1,-7)
	_street(15,19,-9,-4,-7)
	_street(11,13,-16,1,-7)
	_street(13,15,-10,-7,-7)
	for p in [Vector2(12.4,2.6),Vector2(19.35,2.9)]:
		art._light(a,p,int(other))
		a.glow(p.x,Mountain.footing(p)+1,p.y,'73ebff' if other else 'ffad55',2.2)
	for v in Mountain.HAMLETS:
		Inn.hamlet(a,other,v,art._lot)
		_street(v.x-4,v.x+4,v.z+2,v.z+5,-7)
		_street(v.x-1,v.x+1,v.z,v.z+2,-7)
		for side in [-1,1]:
			var p = Vector2(v.x+side*4.6,v.z+3.4)
			art._light(a,p,int(other))
			a.glow(p.x,v.y+1,p.y,'72deef' if other else 'ffc66c',1.8)
		for i in 18:
			var p = _point(v.x-6+i*.7,v.z-4.08-.38*sin(i))
			rock(p,Vector2(.57,.53),.52+.34*cos(i*2.),i*2.31,i,true)
			if i%2: spray(p,.55,i,false,v.y<0)
	for i in TREES.size():
		var v = TREES[i]
		var p = _point(v.x,v.y)
		Grove.tree(a,p,int(v.z),73+i*17,other,v.w)
		art.obstacle(Vector2(v.x,v.y),.31*v.w+.13)
		for j in 4:
			var q = Vector2(v.x,v.y)+Vector2.RIGHT.rotated(j*2.4+i)*.65
			spray(_point(q.x,q.y),.48,i*4+j,false,false)
	_falls(art)
	if not art.managed:
		for j in Mountain.POOL.size():
			var span = Mountain.POOL[j]
			var p = Vector3(span.x-.5,Mountain.WATERLINE,j-5.5)
			var side = Vector3.RIGHT*(span.y-span.x+1)
			_face(p,p+side,p+side+Vector3.BACK,Color('55988f'),-4,p+Vector3.BACK)
	finish(a)
	a.finish()
