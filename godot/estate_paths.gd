extends RefCounted

const Plan = preload('res://estate_plan.gd')
const ASPHALT = '515864'
const PAINT = 'f1ecd5'
# Enamel, masonry, footpath, leaf, flower and lantern colours.
const PALETTES = [[],
	['a34431','b47a57','d8bc95','637e43','ffbf55','ffbb72'],
	['23574c','a69d84','ccc9ae','417049','f9f4cf','ffda96'],
	['28587b','86949c','bbc9c8','42776a','a7bcff','bfe9ff'],
	['853e53','b89587','dec3b5','728747','ffb3c1','ffbfab']]
const SIDES = [Vector2.UP,Vector2.RIGHT,Vector2.DOWN,Vector2.LEFT]
const SIGNS = [-1,1]
const TREE_BEDS = [Vector2(4.25,18),Vector2(4.25,35),Vector2(4.25,52),
	Vector2(65,18),Vector2(65,35)]
const WALKS = [10.0,27.0,44.0,62.5]
const SPINES = [7.0,61.0]

# Walls and their open intervals are shared by rendering and movement. Each
# local span is measured along the wall, in increasing world x or z order.
static var walls: Array = []
static var side_gate: float

static func _static_init():
	var center: Vector2 = Plan.CENTERS[1]
	var gates = Plan.gates(1)
	side_gate = gates['东小门'].y-center.y
	for normal in SIDES:
		var along = normal.orthogonal().abs()
		var ends = [-float(Plan.HALF),float(Plan.HALF)]
		for gate in gates.values():
			var offset: Vector2 = gate-center
			if offset.dot(normal) != Plan.HALF: continue
			var mid = offset.dot(along)
			var half = 3.0 if mid == 0 else 1.25
			ends.append(mid-half)
			ends.append(mid+half)
		ends.sort()
		walls.append(ends)

static func surface(p: Vector2) -> String:
	var delta: Vector2 = p-Plan.CENTERS[Plan.zone(p)]
	var q = delta.abs()
	if maxf(q.x,q.y) >= Plan.HALF or minf(q.x,q.y) <= 3: return 'stone'
	if q.x <= 23 and q.y <= 8.5: return 'stone'
	if q.x >= 61 and absf(delta.y-signf(delta.x)*side_gate) <= 1.25: return 'stone'
	for x in SPINES:
		if absf(q.x-x) <= 1.5 and q.y <= 64: return 'stone'
	for z in WALKS:
		if absf(q.y-z) <= 1.5 and q.x <= 61:
			if z == 62.5 and delta.y > 0 and delta.x > 56: return 'grass'
			return 'stone'
	if q.x >= 10 and q.x <= 58:
		for z in [13,30,47]:
			if q.y >= z-1.5 and q.y <= z+10: return 'stone'
	return 'grass'

static func blocked(p: Vector2) -> bool:
	var zone = Plan.zone(p)
	if not zone: return false
	var local: Vector2 = p-Plan.CENTERS[zone]
	var q = local.abs()
	if q.y < 9 and q.x < Plan.HALF-.55: return false
	for bed in TREE_BEDS:
		var gap = (q-bed).abs()
		var half = 2.1 if bed.x > 20 else .72
		if gap.x <= half and gap.y <= half: return true
	if absf(q.x-Plan.HALF) <= .55 and q.y <= Plan.HALF+.3:
		if _on_wall(1 if local.x > 0 else 3,local.y): return true
	if absf(q.y-Plan.HALF) <= .55 and q.x <= Plan.HALF+.3:
		return _on_wall(2 if local.y > 0 else 0,local.x)
	return false

static func _on_wall(side: int,t: float) -> bool:
	var ends: Array = walls[side]
	for i in range(1,ends.size()-1,2):
		if t > ends[i]+.16 and t < ends[i+1]-.16: return false
	return true

static func draw(a):
	# Keep the mirror sampler off the geometry rendered by the reflection camera.
	var road = preload('res://art.gd').new()
	road.sight = a.shops.road
	a.add_child(road)
	var center = Plan.ESTATE.get_center()
	road.box(center.x,-.005,center.y,Plan.ESTATE.size.x,.024,Plan.ESTATE.size.y,'b3ada2')
	for axis in 2:
		var along = Vector2.RIGHT if axis == 0 else Vector2.DOWN
		var across = along.orthogonal().abs()
		# Shared streets have two lanes; the perimeter has one inward sidewalk.
		var edge = Plan.ESTATE.size.dot(across)*.5-2.
		for index in 3:
			var origin = center+across*edge*(index-1)
			_strip(road,origin,along,.012+axis*.003,Plan.ESTATE.size.dot(along),.012,6 if index == 1 else 4,ASPHALT)
			for direction in SIGNS:
				_avenue(road,origin+along*direction*Plan.PITCH*.5,along,index-1)
			road.finish()
	for section in range(1,Plan.CENTERS.size()):
		var c: Vector2 = Plan.CENTERS[section]
		var palette: Array = PALETTES[section]
		_court(road,c,palette)
		for side in 4:
			_wall(a,c,side,palette)
		var gates = Plan.gates(section)
		for label in gates:
			_gate(a,road,c,gates[label],section,label,palette)
		road.finish()
		for sx in SIGNS:
			for sz in SIGNS:
				var corner = Vector2(sx,sz)
				_parking(a,c,corner)
				for bed in TREE_BEDS:
					_garden(a,c+corner*bed,bed.x > 20,section,palette)
		a.finish()

static func _strip(a,p: Vector2,along: Vector2,y: float,length: float,h: float,width: float,tone: String):
	var size = along.abs()*length+along.orthogonal().abs()*width
	a.box(p.x,y,p.y,size.x,h,size.y,tone)

static func _avenue(a,p: Vector2,along: Vector2,outer: int):
	var across = along.orthogonal().abs()
	var radius = 2.0 if outer else 3.0
	var half = Plan.PITCH*.5-6
	var crossings = [-half+2,0,half-2]
	if along.y:
		if outer <= 0: crossings.append(-side_gate)
		if outer >= 0: crossings.append(side_gate)
	for distance in crossings:
		var count = 6 if outer else 9
		for j in count:
			_strip(a,p+along*distance+across*((j-(count-1)*.5)*.6),along,.026,2.25,.01,.31,PAINT)
	for direction in SIGNS:
		if not outer:
			for i in 17:
				var distance = 4+i*4
				if along.y and absf(distance-side_gate) <= 2: continue
				_strip(a,p+along*direction*distance,along,.024,1.95,.009,.105,'e9ae51')
		_strip(a,p+along*direction*(half-4),along,.024,.23,.009,radius*2-.85,PAINT)
		var edge = p+across*direction*(radius-.22)
		_strip(a,edge,along,.024,half*2,.01,.1,PAINT)
		_strip(a,edge+across*direction*.15,along,.023,half*2,.008,.14,'343c49')
		if direction == outer: continue
		var walk = p+across*direction*radius*1.5
		_strip(a,walk,along,.01,half*2,.016,radius,'c4bdb1')
		_strip(a,walk-across*direction*(radius*.5-.62),along,.021,half*2,.008,.24,'dbad55')
		for distance in crossings:
			var curb = walk+along*distance-across*direction*(radius*.5-.62)
			_strip(a,curb,along,.026,1.76,.009,.55,'efbd54')
			for mark in 7:
				_strip(a,curb+along*((mark-3)*.24),along,.032,.066,.007,.43,'ffe198')
			for side in SIGNS:
				var stud = curb+along*side*1.24-across*direction*.54
				_strip(a,stud,along,.03,.22,.024,.119,'434e5a')
				_strip(a,stud,along,.046,.148,.012,.079,'ffd88036')
		for offset in [-6.4,38.0]:
			_cover(a,p+along*offset+across*direction*radius*.51,along)
		for i in range(-25,26):
			var joint = walk+along*i*3
			_strip(a,joint,along,.018,.025,.004,radius-.05,'98978e')
			if i%4 == 0:
				var drain = joint-across*direction*(radius*.5+.07)
				for k in 6:
					_strip(a,drain+along*(k*.082),along,.028,.041,.006,.138,'85888b')

# Stepped, cast-iron inspection covers with a pair of lifting slots.
static func _cover(a,p: Vector2,along: Vector2):
	var across = along.orthogonal()
	for i in 5:
		var panel = p+across*((i-2)*.14)
		var span = [.42,.61,.7,.61,.42][i]
		_strip(a,panel,along,.023,span,.011,.14,'343d46')
		_strip(a,panel,along,.03,span-.09,.006,.119,'727981' if i%2 else '61676c')
	for side in SIGNS: _strip(a,p+along*side*.22,along,.035,.048,.006,.094,'262f38')

static func _court(a,c: Vector2,palette: Array):
	var span = Plan.HALF*2
	a.box(c.x,.009,c.y,46,.008,17,'c6b695')
	for side in SIGNS:
		for x in SPINES:
			# The playgrounds occupy the space beside the central crossing.
			var gap = 8.5 if x == 7 else 3.0
			for direction in SIGNS:
				a.box(c.x+side*x,.011,c.y+direction*(64+gap)*.5,3,.01,64-gap,'aba79e')
		for z in WALKS:
			# The southeast lane runs up to the west-facing villa door.
			var right = 46 if side > 0 and z == 62.5 else 61
			var mid = c.x+(right-61)*.5
			a.box(mid,.013,c.y+side*z,right+61,.01,3,palette[2])
			for i in range(-60,right,3):
				a.box(c.x+i,.018,c.y+side*z,.028,.004,3,'958b80')
			if z == 62.5: continue
			for direction in SIGNS:
				# Aprons touch every unit's front threshold.
				a.box(c.x+direction*34,.012,c.y+side*(z+2.25),48,.01,1.5,'c5bfb4')
				for x in [18,34,50]:
					a.box(c.x+direction*x,.018,c.y+side*(z+2.25),2.3,.006,1.5,palette[2])
		for direction in SIGNS:
			for along in [Vector2.RIGHT,Vector2.DOWN]:
				var edge = c+along*side*(Plan.HALF+3)*.5+along.orthogonal()*direction*2.85
				_strip(a,edge,along,.025,Plan.HALF-3,.006,.22,palette[2])
	a.box(c.x,.015,c.y,span,.012,6,'938e85')
	a.box(c.x,.017,c.y,6,.012,span,'938e85')
	for along in [Vector2.RIGHT,Vector2.DOWN]:
		for side in SIGNS:
			for i in 17:
				_strip(a,c+along*side*(4.8+i*3.7),along,.026,1.45,.006,.085,PAINT)

static func _wall(a,c: Vector2,side: int,palette: Array):
	var normal: Vector2 = SIDES[side]
	var along = normal.orthogonal().abs()
	var origin = c+normal*Plan.HALF
	var ends: Array = walls[side]
	for i in range(0,ends.size(),2):
		var span: float = ends[i+1]-ends[i]
		var mid = origin+along*((ends[i+1]+ends[i])*.5)
		_strip(a,mid,along,.245,span,.49,.32,palette[1])
		_strip(a,mid,along,.49,span,.07,.36,'d5cbbc')
		for y in [.64,1.17]: _strip(a,mid,along,y,span,.063,.075,palette[0])
		var bays = ceili(span/2.35)
		var pitch = span/bays
		for j in bays:
			var post = origin+along*(ends[i]+j*pitch)
			_strip(a,post,along,.87,.086,.75,.1,palette[0])
			var hedge = post+along*pitch*.5-normal*.21
			if (j+side)%3:
				var h = .84+.075*(j%4)
				_strip(a,hedge,along,h*.5,pitch-.03,h,.38,palette[3])
				_strip(a,hedge,along,h,pitch-.15,.12,.31,'88a954')
			else:
				for k in range(1,6): _strip(a,post+along*(pitch*k/6.0),along,.88,.036,.54,.043,palette[0])

static func _gate(a,road,c: Vector2,p: Vector2,section: int,label: String,palette: Array):
	var title = Plan.ZONES[section]+'・'+label
	var delta = p-c
	var normal = Vector2(signf(delta.x),0) if absf(delta.x) == Plan.HALF else Vector2(0,signf(delta.y))
	var along = normal.orthogonal().abs()
	var small = delta.dot(along) != 0
	var width = 2.5 if small else 6.0
	var height = 2.36 if small else 3.25
	var inside = Plan.HALF-61 if small else 0
	_strip(road,p+normal*(8-inside)*.5,along,.017,width,.013,8+inside,palette[2])
	for side in SIGNS:
		var pier = p+along*(side*(width*.5+.27))
		_strip(a,pier,along,height*.5,.53,height,.74,palette[1])
		_strip(a,pier,along,.21,.54,.42,.82,'585b60')
		_strip(a,pier,along,height-.12,.65,.14,.87,'ded5be')
		var lamp = pier+normal*.43
		_strip(a,lamp,along,1.72,.3,.58,.2,'37414a')
		_strip(a,lamp+normal*.05,along,1.72,.23,.43,.21,palette[5]+'10')
		for dy in [-.155,.155]: _strip(a,lamp+normal*.06,along,1.72+dy,.252,.022,.218,'925f38')
		_strip(a,lamp+normal*.16,along,1.72,.023,.43,.022,'695440')
		if not small:
			if side == -1 or (section == 1 and normal == Vector2.DOWN): a.glow(lamp.x,1.72,lamp.y,palette[5],2.45)
			for i in 6: _strip(a,pier,along,.48+i*.427,.546,.022,.755,'8c827a')
			var call_box = pier+normal*.397
			_strip(a,call_box,along,1.024,.283,.346,.075,'424c50')
			_strip(a,call_box+normal*.043,along,1.094,.212,.075,.016,'b8eacd50')
			for k in 3: _strip(a,call_box+normal*.045,along,.914+k*.035,.161,.012,.018,'91988d')
		# Folded sliding leaves sit behind the jambs, not in the opening.
		for i in 4:
			var leaf = pier+along*side*(.34+i*.115)-normal*.25
			_strip(a,leaf,along,.79,.069,1.43,.25,palette[0])
	_strip(a,p,along,height,width+1.32,.19,1.03,palette[0])
	_strip(a,p,along,height+.15,width+1.51,.13,1.24,'3e4850')
	_strip(a,p,along,height-.3,width*.78,.55,.24,palette[0])
	if not small:
		# A folded metal canopy with standing seams and a recessed fluorescent wash.
		_strip(a,p,along,height+.257,7.1,.116,.86,palette[0])
		_strip(a,p,along,height+.332,6.78,.055,.31,'546370')
		for i in range(-10,11): _strip(a,p+along*i*.35,along,height+.311,.038,.064,.92,'657078')
		for side in SIGNS:
			_strip(a,p+normal*side*.584,along,height+.059,7.46,.065,.107,'cea162')
			_strip(a,p+normal*side*.486,along,height-.107,4.54,.049,.115,palette[5]+'20')
			_strip(a,p+normal*side*.123,along,height-.552,4.73,.042,.041,'deb672')
			var brace = p+along*side*2.86
			for i in 3: _strip(a,brace,along,height-.16-i*.13,.91-i*.27,.139,.54,palette[1])
			var margin = p+along*side*2.72
			_strip(a,margin+normal*4,along,.027,.28,.013,7.93,'695e58')
			for i in 8:
				var inset = margin+normal*(i+.5)
				_strip(a,inset,along,.034,.194,.01,.948,palette[1])
				if i%2: _strip(a,inset,along,.041,.118,.01,.151,palette[5]+'38')
		for i in range(1,8): _strip(a,p+normal*i,along,.025,5.14,.007,.021,'968c80')
		if normal == Vector2.DOWN: _south_portal(a,p,section,palette)
	for face in SIGNS:
		var text = p+normal*(face*.132)
		a.sign_text(title,Vector3(text.x,height-.3,text.y),.2 if small else .34,atan2(normal.x*face,normal.y*face))
		_strip(a,p+normal*(face*.46),along,.027,width,.008,.056,'575a59')

# South entrance directories and district crests mount to the solid wall.
static func _south_portal(a,p: Vector2,section: int,palette: Array):
	var z = p.y
	var x = p.x+5.55
	for side in SIGNS:
		var u = p.x+side*5.55
		a.box(u,.012,z+4.21,3.9,.013,7.53,palette[2])
		for row in 10:
			var v = z+.55+row*.75
			a.box(u,.02,v,3.9,.006,.023,'877d71')
			for col in 3:
				a.box(u+(col-1)*1.17+(.29 if row%2 else -.29),.02,v+.375,.024,.006,.743,'998b7d')
		a.box(u-side*2.25,.014,z+4, .6,.014,8,'777677')
		for k in 9: a.box(u-side*2.25,.024,z+.44+k*.89,.48,.009,.842,'b5a999')
		a.box(u,1.42,z+.16,3.18,1.89,.39,palette[0])
		a.box(u,2.41,z+.13,3.48,.114,.792,'344753')
		a.box(u,2.48,z+.13,3.29,.063,.595,'62747a')
		a.box(u,2.332,z+.45,2.91,.045,.09,'ffedbd16')
		a.box(u,.57,z+.391,3.25,.096,.25,'cea36f')
		for dx in [-1.53,1.53]: a.box(u+dx,1.49,z+.356,.074,1.72,.086,'c9975d')
	a.box(x,1.336,z+.367,2.887,1.322,.036,'e4dabb70')
	a.sign_text(Plan.ZONES[section]+'　案内図',Vector3(x,2.17,z+.378),.2)
	# Map the six rows and four stair wings around the central garden.
	for side in SIGNS:
		for row in 6:
			var v = 1.336+(row-2.5)*.174+(.082 if row>=3 else -.082)
			a.box(x+side*.63,v,z+.393,.864,.094,.023,palette[0])
		a.box(x+side*.63,1.336,z+.394,.87,.134,.024,palette[3])
		a.box(x+side*1.245,1.336,z+.392,.128,1.154,.021,palette[1])
	a.box(x,.79,z+.407,.134,.134,.038,'e132210e')
	if section == 1: a.glow(x,1.46,z+.42,'ffe3a9',1.82)
	x = p.x-5.55
	a.box(x,1.426,z+.371,2.88,1.454,.05,'334a50')
	for side in SIGNS:
		var u = x+side*.986
		a.box(u,1.434,z+.408,.696,1.155,.037,'fff1cc91')
		a.box(u,1.859,z+.432,.534,.118,.018,palette[0])
		for j in 5: a.box(u,1.613-j*.118,z+.431,.455 if j%2 else .547,.036,.024,'6d7878')
	for i in 7:
		var w = [.547,.898,1.063,1.118,1.063,.898,.547][i]
		a.box(x,1.477+(i-3)*.151,z+.416,w,.151,.064,'fff3c652')
	var ink = palette[0]+'76'
	match section:
		1:
			for i in 4: a.box(x,1.41+i*.065,z+.466,.51-i*i*.031,.066,.024,ink)
			for i in 7:
				var t = PI*i/6
				a.box(x+.405*cos(t),1.409+.405*sin(t),z+.468,.071,.071,.028,ink)
			for i in 3: a.box(x,1.315-i*.088,z+.466,.711-i*.134,.046,.024,ink)
		2:
			for i in 7:
				a.box(x+(i-3)*.064,1.497+(i-3)*.093,z+.469,.446-.04*(i-3)*(i-3),.098,.023,ink)
				a.box(x+(i-4)*.064,1.43+(i-3)*.093,z+.491,.063,.102,.024,'eddf9f55')
		3:
			for row in 3:
				for i in 11: a.box(x+(i-5)*.072,1.31+row*.161+.055*sin(i*.92),z+.466,.073,.078,.023,ink)
		4:
			for i in 5:
				var t = TAU*i/5
				a.box(x+.253*sin(t),1.477+.253*cos(t),z+.466,.207,.213,.024,ink)
			a.box(x,1.477,z+.466,.154,.154,.024,'df934034')

static func _parking(a,c: Vector2,corner: Vector2):
	var p = c+corner*Vector2(22.5,Plan.HALF+3.9)
	a.box(p.x,.013,p.y,8.4,.013,6.1,'6d7279')
	for i in 4: a.box(p.x+(i-1.5)*2.6,.02,p.y,.09,.009,5.05,PAINT)
	a.box(p.x,.02,p.y-corner.y*2.55,7.89,.009,.09,PAINT)
	for i in 3:
		var x = p.x+(i-1)*2.6
		for side in SIGNS:
			a.box(x+side*.68,.062,p.y-corner.y*1.85,.55,.1,.17,'c5c2b7')
			a.box(x+side*.68,.116,p.y-corner.y*1.85,.2,.012,.125,'e8ad3c')
		# Stencilled P on the tarmac at the front of each stall.
		var z = p.y+corner.y*1.69
		a.box(x-.18,.02,z,.08,.009,.71,PAINT)
		a.box(x+.18,.02,z-.17,.08,.009,.36,PAINT)
		for dz in [-.32,0]: a.box(x,.02,z+dz,.28,.009,.08,PAINT)

static func _garden(a,p: Vector2,large: bool,section: int,palette: Array):
	var width = 3.9 if large else 1.18
	a.box(p.x,.12,p.y,width,.24,width,palette[1])
	a.box(p.x,.25,p.y,width-.14,.055,width-.14,palette[3])
	for side in SIGNS:
		a.box(p.x+side*(width-.08)*.5,.265,p.y,.095,.069,width,'cebea4')
		a.box(p.x,.265,p.y+side*(width-.08)*.5,width-.16,.069,.095,'cebea4')
		a.box(p.x,.14,p.y+side*width*.5,.37,.12,.031,'505355')
		a.box(p.x,.14,p.y+side*(width*.5+.019),.284,.046,.014,palette[5]+'22')
	a.tree(p.x,p.y,5.7 if large else 4.15,section == 4 or (large and section == 1))
	# Inset a reading seat into the planted edge nearest the lane.
	var lane = Vector2(signf(Plan.CENTERS[section].x-p.x),0)
	if large: _garden_seat(a,p,lane,section,palette)
	for i in (16 if large else 6):
		var angle = TAU*i/(16 if large else 6)
		var radial = Vector2(cos(angle),sin(angle))
		if large and radial.dot(lane) > .9: continue
		var pos = p+radial*width*.34
		var h = .37+.045*(i%3)
		var spread = .58 if large else .21
		a.box(pos.x,h,pos.y,spread,.33,spread,palette[3] if i%2 else '7fa14f')
		a.box(pos.x,h+.17,pos.y,.14,.09,.15,palette[4])
		if large: a.box(pos.x+.11,h+.2,pos.y-.12,.11,.06,.12,'fff3cf')

static func _garden_seat(a,p: Vector2,lane: Vector2,section: int,palette: Array):
	var x = p.x+lane.x*1.64
	var wood = ['ac6041','ae8551','738b96','b97261'][section-1]
	for side in SIGNS:
		var z = p.y+side*.66
		a.box(x,.359,z,.562,.124,.083,'424c56')
		a.box(x-lane.x*.294,.636,z,.065,.596,.071,palette[0])
		a.box(x+lane.x*.157,.556,z,.054,.291,.053,palette[0])
		a.box(x-lane.x*.062,.712,z,.503,.048,.083,wood)
	for i in 4:
		a.box(x+(i-1.5)*.133,.451,p.y,.121,.062,1.598,wood)
	for i in 3:
		a.box(x-lane.x*.245,.617+i*.131,p.y,.051,.112,1.605,wood)
	# Hooded path lantern beside the seat, inside the bed's collision footprint.
	var u = p.x+lane.x*1.75
	var v = p.y+1.236
	a.box(u,.707,v,.097,.876,.096,'45525b')
	a.box(u,1.148,v,.314,.073,.311,palette[0])
	a.box(u,1.321,v,.252,.276,.253,palette[5]+'24')
	for s in SIGNS: a.box(u,1.321,v+s*.124,.267,.294,.026,palette[0])
	a.box(u,1.47,v,.381,.066,.376,'3d474f')
	a.box(u,1.534,v,.234,.065,.231,palette[0])
	match section:
		1: # Lattice guard.
			for i in 3: a.box(u,1.235+i*.085,v,.262,.019,.251,'875134')
		2: # Stepped copper cap.
			a.box(u,1.59,v,.141,.048,.144,'649180')
			a.box(u,1.651,v,.05,.083,.047,'ba9a61')
		3: # Frosted light well with a vertical baffle.
			a.box(u,1.32,v,.278,.279,.039,'3d5467')
			a.box(u,1.294,v,.291,.028,.265,'688d9e')
		4: # Hanging tassels under the eaves.
			for s in SIGNS:
				a.box(u,1.33,v+s*.17,.018,.233,.018,'c09f64')
				a.box(u,1.188,v+s*.17,.05,.093,.049,palette[0])
