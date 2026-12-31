extends RefCounted

# Survey coordinates stay north-up. Only roofs and crowns rise above their footprints.
const Mountain = preload('res://mountain.gd')
const Valley = preload('res://valley.gd')
const Street = preload('res://street.gd')
const Plan = Street.Plan
const Town = Street.Honmachi
const Paths = Street.Paths
const INK = Color('283340')
const TILE = {'shop':Color('b35639'),'villa':Color('536c94'),'flat':Color('36726a'),'civic':Color('80536b')}
const CHERRY = [Color('583e50'),Color('9c5764'),Color('d27982'),Color('ffb2aa'),Color('ffe2c7')]
const BORDER = Vector2(28,21)
var image: Image
var offset: Vector2
var unit: int
var rng = RandomNumberGenerator.new()
var trees = Valley.Grove.Growth.DAY

func _init(bounds: Rect2,density: int,other := false):
	unit = density
	offset = BORDER-bounds.position
	image = Image.create(ceili((bounds.size.x+BORDER.x*2)*unit),ceili((bounds.size.y+BORDER.y*2)*unit),false,Image.FORMAT_RGBA8)
	rng.seed = 1996
	if other: trees = Valley.Grove.Growth.MOON
	image.fill(Color('263956') if other else Color('304c48'))
	# A shaded tree line outside the playable edge, also visible when following the player.
	for y in range(0,image.get_height(),10):
		for x in range(0,image.get_width(),12):
			var p = Vector2(x,y)/unit-offset
			if not bounds.has_point(p):
				var species = 1 if rng.randi()%12 else rng.randi_range(0,2)
				_tree(p+Vector2(rng.randf_range(-1,1),rng.randf_range(-1,1)),trees[species],rng.randi_range(6,11))

func _at(p: Vector2) -> Vector2i:
	return Vector2i(((p+offset)*unit).round())

func _rect(r: Rect2) -> Rect2i:
	var a = _at(r.position)
	return Rect2i(a,(_at(r.end)-a).max(Vector2i.ONE))

func _bar(x: int,y: int,w: int,h: int,c: Color):
	image.fill_rect(Rect2i(x,y,w,h),c)

func _ground(r: Rect2,c: Color):
	var box = _rect(r)
	image.fill_rect(box,c)
	var sun = c.lightened(.1)
	var shade = c.darkened(.09)
	for i in int(box.get_area()/32):
		var x = rng.randi_range(box.position.x,box.end.x-1)
		var y = rng.randi_range(box.position.y,box.end.y-1)
		_bar(x,y,mini(box.end.x-x,rng.randi_range(1,4)),1,sun if i%3 else shade)

func _tree(p: Vector2,palette: Array,r: int):
	var foot = _at(p)
	var x = foot.x
	var y = foot.y
	_bar(x-r/2,y-1,r*2,3,palette[0])
	_bar(x-1,y-r,2,r,Color('533936'))
	var pine = palette == trees[1]
	for i in 3:
		var w = maxi(2,r-i*r/4) if pine else maxi(2,r*2/3)
		var u = x if pine else x+[-1,1,0][i]*r/2
		var v = y-r-i*r/2 if pine else y-r-(r/2 if i==2 else 0)
		for j in range(-w,w/2+1):
			var span = (j+w)*2/3 if pine else roundi(sqrt(w*w-j*j))
			var left = u-span-rng.randi_range(0,1)
			_bar(left,v+j,u+span+2-left,1,palette[1 if j<w/3 else 0])
			if span<1: continue
			_bar(left,v+j,span+1,1,palette[2 if j>=0 else 3])
			if j<0 and rng.randi()%3: _bar(left,v+j,mini(3,span),1,palette[4])

func _water(r: Rect2):
	var b = _rect(r)
	image.fill_rect(b.grow(1),Color('594e49'))
	image.fill_rect(b,Color('76c5b3'))
	image.fill_rect(b.grow(-1),Color('317b87'))
	image.fill_rect(b.grow(-2),Color('459ea2'))
	for i in int(b.get_area()/26):
		var x = rng.randi_range(b.position.x+1,b.end.x-3)
		_bar(x,rng.randi_range(b.position.y+1,b.end.y-2),mini(5,b.end.x-x),1,Color('b3ebd7') if i%4==0 else Color('68beb4'))

func _deck(r: Rect2):
	var b = _rect(r)
	image.fill_rect(b,Color('603e37'))
	for y in range(b.position.y,b.end.y,3):
		_bar(b.position.x+1,y,b.size.x-2,2,Color('ce8953'))
		_bar(b.position.x+1,y,b.size.x-2,1,Color('efbd81'))

func _house(r: Rect2,tile: Color,levels := 1):
	var b = _rect(r)
	var x = b.position.x
	var y = b.position.y
	var w = b.size.x
	var h = b.size.y
	var wall = mini(h/2,4+levels*4)
	var eave = b.end.y-wall
	var ridge = y+(h-wall)/3
	_bar(x+2,y+3,w,h,Color('4b4948'))
	image.fill_rect(b,INK)
	_bar(x+1,eave,w-3,wall-1,Color('cb9562'))
	for row in range(eave+2,b.end.y-2,5):
		_bar(x+1,row,w-3,3,Color('6b4037'))
		for u in range(x+2,b.end.x-3,4):
			_bar(u,row,2,2,Color('ffda82') if rng.randi()%3 else Color('8cbdba'))
	_bar(x+w/2-2,b.end.y-5,4,5,Color('473238'))
	var lit = tile.lightened(.27)
	var dark = tile.darkened(.36)
	for j in range(y,eave):
		var inset = mini(w/5,absi(eave-j)/4)
		_bar(x+inset,j,w-2*inset,1,lit if j<ridge else (dark if (j-ridge)%4==0 else tile))
		_bar(b.end.x-inset-3,j,3,1,dark)
	for u in range(x+3,b.end.x-3,4): _bar(u,ridge+1,1,eave-ridge-1,tile.lightened(.12))
	_bar(x+1,ridge-1,w-2,2,INK)
	_bar(x+1,ridge-1,w-3,1,Color('ffdda0'))
	_bar(x,eave-1,w,2,INK)
	_bar(x,eave-2,w-1,1,lit)
	for u in [x,b.end.x-2]: _bar(u,eave-3,2,2,INK)

func _trail(path: Array,main: bool):
	var radius = 6 if main else 3
	for pass_id in 2:
		var r = radius+1-pass_id
		for i in range(1,path.size()):
			var a = _at(Vector2(path[i-1].x,path[i-1].z))
			var b = _at(Vector2(path[i].x,path[i].z))
			var length = ceili(a.distance_to(b))
			var stairs = Mountain.has_steps(path[i-1],path[i])
			for j in range(length+1):
				var p = a+(b-a)*j/length
				var color = Color('725c42')
				if pass_id:
					color = Color('fff1ce') if main else Color('dcae71')
					if j%(3 if stairs else 9)==0: color = color.darkened(.2)
				_bar(p.x-r,p.y-r,r*2+1,r*2+1,color)

func mountain(bounds: Rect2,wild: bool):
	var moon = trees == Valley.Grove.Growth.MOON
	var stone = Valley.SHALE if moon else Valley.BASALT
	var turf = [Color('304160'),Color('45567b'),Color('697b99'),Color('98a2b4')] if moon else [Color('3a5843'),Color('60814e'),Color('91a657'),Color('bec572')]
	for z in range(int(bounds.position.y),int(bounds.end.y)):
		for x in range(int(bounds.position.x),int(bounds.end.x)):
			var p = Vector2(x,z)
			var a = _at(p)
			var h = Mountain.height(x,z)
			var slope = Mountain.height(x+1,z)+Mountain.height(x,z+1)-2*h
			var ramp = turf if Mountain.walkable(p) else stone
			var k = clampi(roundi(1.45+slope+sin(h*1.8)*.5+rng.randf_range(-.26,.26)),0,3)
			_bar(a.x,a.y,unit,unit,ramp[k])
			_bar(a.x,a.y,3,1,ramp[mini(3,k+1)])
			if wild and z>=-69 and absi(x-Mountain.river_x(z))<=2 or Mountain.pool(x,z):
				_bar(a.x,a.y,unit,unit,Color('317a88') if rng.randi()%4 else Color('459aa3'))
				if rng.randi()%4==0: _bar(a.x,a.y,4,1,Color('88ddcf'))
	for z in range(-74,75,2):
		for x in range(-74,75,2):
			var p = Vector2(x+rng.randf()*2,z+rng.randf()*2)
			if absf(p.x)<12 and absf(p.y)<19 or Mountain.reserved(p.x,p.y) or Mountain.trail(p.x,p.y,1.5): continue
			if wild and absf(p.x-Mountain.river_x(z))<4: continue
			if rng.randf()>.52+.23*sin(x*.31+z*.09) or not Mountain.walkable(p): continue
			var kind = 1 if rng.randi()%9 else (0 if x<0 else 2)
			_tree(p,trees[kind],rng.randi_range(5,9))
	for path in Mountain.BRANCHES.values(): _trail(path,false)
	for path in Mountain.RIMS: _trail(path,false)
	_trail(Mountain.MAIN,true)
	if wild:
		_water(Rect2(-8,11,5,3))
		_water(Rect2(-11,29,7,3))
	_ground(Rect2(5,2,15,3),Color('c4b197'))
	_ground(Rect2(19,-8,2,10),Color('c4b197'))
	for v in Mountain.HAMLETS:
		_ground(Rect2(v.x-4,v.z+2,8,3),Color('cdaf83'))
		for side in [-1,1]: _house(Rect2(v.x+side*2.6-2,v.z-3,4,4),TILE['shop' if side==1 else 'villa'])
	_house(Rect2(13.9,-4,5,5),TILE.shop,2)
	for lane in 8:
		var a = _at(Vector2(23,-10))
		_bar(a.x+lane,a.y,1,20+rng.randi_range(0,4),Color('b7f1e3') if lane%3 else Color('65baca'))
	for v in Valley.TREES: _tree(Vector2(v.x,v.y),trees[int(v.z)],roundi(v.w*7))
	_ground(Rect2(-11,-14,22,14),Color('b2926b'))
	_house(Rect2(-10,-13,20,13),Color('435265'),2)
	_house(Rect2(-4,-10,8,10),Color('596978'))
	for x in [-8,8]: _house(Rect2(x-1.75,4,3.5,3),TILE.shop)
	for z in [16,66,-64]:
		var a = _at(Vector2(0,z))
		for x in [-7,6]: _bar(a.x+x,a.y-11,3,12,Color('a33424'))
		_bar(a.x-10,a.y-9,21,2,Color('dc4825'))
		_bar(a.x-11,a.y-13,23,3,INK)
		_bar(a.x-10,a.y-11,21,1,Color('fc823c'))

func street(section: int,boardwalk: Rect2,piano: Rect2):
	if section==0:
		_ground(Street.WEST,Color('889455'))
		_ground(Rect2(-16,-3.5,32,8.5),Color('777580'))
		for z in [-3.5,3]: _ground(Rect2(-16,z,32,2),Color('bca891'))
		for x in range(-15,16,3): image.fill_rect(_rect(Rect2(x,.6,1.5,.18)),Color('f0cc81'))
		_water(Street.CANAL)
		_deck(Street.BRIDGE)
		_deck(boardwalk)
		image.fill_rect(_rect(piano),INK)
		for x in [-14,-10,-6,-3,3,6,10,14]: _tree(Vector2(x,8.4),CHERRY if x%3 else trees[1],10)
	elif section==Plan.HONMACHI:
		_ground(Plan.TOWN,Color('99a665'))
		_ground(Town.TRACKS,Color('675857'))
		var track = _at(Vector2(Plan.TOWN.position.x,Town.Rail.TRACK))
		var width = int(Plan.TOWN.size.x*unit)
		for x in range(0,width,4): _bar(track.x+x,track.y-6,2,13,Color('45343b'))
		for y in [-3,3]: _bar(track.x,track.y+y,width,1,Color('dbccaa'))
		for road in Town.STREETS: _ground(road,Color('797986'))
		for x in range(-123,-17,4): image.fill_rect(_rect(Rect2(x,.5,2,.25)),Color('ffdf93'))
		_ground(Town.FIELD,Color('d3aa73'))
		var field = _rect(Town.FIELD).grow(-5)
		image.fill_rect(field,Color('fff4cc'))
		image.fill_rect(field.grow(-1),Color('c69961'))
		_bar(field.get_center().x,field.position.y,1,field.size.y,Color('fff4cc'))
		_ground(Rect2(Plan.TOWN.position.x,12,Plan.TOWN.size.x,16),Color('c6b797'))
		var bank = Plan.TOWN.position.x
		for reach in Town.River.REACHES:
			if reach.position.x>bank: _deck(Rect2(bank,16,reach.position.x-bank,8))
			_water(reach)
			bank = reach.end.x
		for rice in Town.River.PADDIES:
			_water(rice)
			var b = _rect(rice)
			for x in range(b.position.x+2,b.end.x,4): _bar(x,b.position.y+1,2,b.size.y-2,Color('aac667'))
		for p in Town.TREES: _tree(p,trees[1],9)
		for r in Town.River.PEARS: _tree(r.get_center(),trees[1],7)
		for r in Town.River.CHERRIES: _tree(r.get_center(),CHERRY,10)
	else:
		_ground(Plan.ESTATE,Color('c2b297'))
		for axis in [Vector2.RIGHT,Vector2.DOWN]:
			var across = axis.orthogonal().abs()
			for i in [-1,0,1]:
				var mid = Plan.ESTATE.get_center()+across*(Plan.PITCH-1)*i
				var size = axis*Plan.PITCH*2+across*(2 if i else 3)
				_ground(Rect2(mid-size*.5,size),Color(Paths.ASPHALT))
				for j in range(-84,85,4): image.fill_rect(_rect(Rect2(mid+axis*j,axis*2+across*.2)),Color(Paths.PAINT))
		for i in range(1,Plan.CENTERS.size()): _court(i)
		for blocks in [Street.Yard.BLOCKS,Street.Parks.BLOCKS]:
			for block in blocks: image.fill_rect(_rect(block),Color('77604a') if block.size.y<1 else Color('588050'))
		_water(Street.Parks.POND)
		_deck(Street.Parks.BRIDGE)
	for lot in Plan.lots():
		if lot.section!=section and not (section==1 and 1<lot.section and lot.section<Plan.HONMACHI): continue
		_house(lot.bounds,TILE[lot.kind].lightened((lot.id%4)*.045),lot.floors)
		if lot.kind=='shop': _shopfront(lot)

func _shopfront(lot: Dictionary):
	var b = _rect(lot.bounds)
	var x = b.position.x+2
	var y = b.end.y-6
	var width = b.size.x-4
	var cloth = preload('res://region_panorama.gd').AWNING[lot.id%5]
	_bar(x,y,width,6,INK)
	for u in range(x+1,x+width-2,4): _bar(u,y+1,2,4,Color('ffca70') if (u-x)%8==1 else Color('88b7af'))
	for j in range(0,width,3):
		_bar(x+j,y-2,mini(3,width-j),3,cloth if j%2 else Color('ffe7ac'))
	if lot.section==0:
		_bar(x+width-5,y-15,6,13,INK)
		_bar(x+width-4,y-14,4,11,cloth)
		for j in 3: _bar(x+width-3,y-13+3*j,2,2,Color('fff7db'))

func _court(i: int):
	var c: Vector2 = Plan.CENTERS[i]
	var palette = Paths.PALETTES[i]
	_ground(Rect2(c-Vector2.ONE*Plan.HALF,Vector2.ONE*Plan.HALF*2),Color(palette[3]).lightened(.26))
	_ground(Rect2(c-Vector2(23,8.5),Vector2(46,17)),Color('c6b695'))
	for path in Paths.walks[i]: _ground(Rect2(c+path.position,path.size),Color(palette[2]))
	for s in Paths.SIDES.size():
		var axis: Vector2 = Paths.SIDES[s]
		var along = axis.orthogonal().abs()
		var wall = c+axis*Plan.HALF
		var ends: Array = Paths.walls[s]
		for j in range(ends.size()-1):
			var mid = (ends[j]+ends[j+1])*.5
			var depth = (Plan.HALF if mid==0 else 7) if j%2 else .8
			var size = axis.abs()*depth+along*(ends[j+1]-ends[j])
			var b = _rect(Rect2(wall+along*mid-axis*depth*.5-size*.5,size))
			image.fill_rect(b,Color('998f82') if j%2 else INK)
			if j%2==0: image.fill_rect(b.grow(-1),Color(palette[1]))
		for bed in Paths.TREE_BEDS:
			_tree(c+bed*Vector2(axis.x+axis.y,axis.x-axis.y),CHERRY if i==4 else trees[1],10)
