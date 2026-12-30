extends RefCounted

const Mountain = preload('res://mountain.gd')
const Art = preload('res://art.gd')
const Orchard = preload('res://orchard.gd')
const Detail = preload('res://mountain_detail.gd')
const Blueprint = preload('res://blueprints.gd')
const TILE = 16
const RADIUS = 2
var chunks := {}
var center: Vector2i
var other: bool
var flame: String
var gold: String
var gilt: String
var lots := {}
var active: TrailLot
var deck: TrailLot
var obstacles := {}

func obstacle(p: Vector2,r: float):
	for z in range(floori(p.y-r),floori(p.y+r)+1):
		for x in range(floori(p.x-r),floori(p.x+r)+1):
			obstacles.get_or_add(Vector2i(x,z),[]).append(Vector3(p.x,p.y,r*r))

func draw(a,precinct):
	chunks.clear()
	other = precinct.other
	lots.clear()
	active = null
	deck = null
	obstacles.clear()
	flame = '78ffea11' if other else 'ffbd5922'
	gold = 'c7dafa' if other else 'e7aa51'
	gilt = '@'+gold
	if a.trees.is_empty():
		var orchard = Orchard.new()
		for i in 6: a.trees.append(orchard.paint(i>=4,71+i))
	for site in precinct.GROUNDS:
		if site == '正殿': continue
		_landmark(a,site,precinct.GROUNDS[site],site in precinct.seals)
		a.finish()
	_road(a)
	preload('res://valley.gd').new(other).draw(a,self)
	if not managed: update(a,precinct)

# Keep independent batches for the forest strips entering/leaving the view.
func update(a,precinct):
	if managed: return
	var next := Vector2i((precinct.pos/TILE).floor())
	if center == next and not chunks.is_empty(): return
	center = next
	for key in chunks.keys():
		var gap: Vector2i = (key-center).abs()
		if maxi(gap.x,gap.y) <= RADIUS: continue
		var old = chunks[key]
		for tree in old[1]:
			var i = a.grove.find(tree)
			a.tree_shadows[i].queue_free()
			a.tree_shadows.remove_at(i)
			a.grove.remove_at(i)
			tree.queue_free()
		old[0].queue_free()
		chunks.erase(key)
	for z in range(center.y-RADIUS,center.y+RADIUS+1):
		for x in range(center.x-RADIUS,center.x+RADIUS+1):
			var key := Vector2i(x,z)
			if not chunks.has(key): _forest(a,precinct,key)

var managed := false

func _forest(a,precinct,key: Vector2i):
	var patch = Art.new()
	patch.sight = a.sight
	patch.cube = a.cube
	a.add_child(patch)
	var grove := []
	chunks[key] = [patch,grove]
	var rng = a.rng
	rng.seed = hash(key)
	var origin := Vector2(key*TILE)
	var meadow := Rect2(-11,-14,22,31).grow(4)
	var rock = '555071' if other else '757969'
	var moss = '657ca1' if other else '88a258'
	var leaf = '424369' if other else '527549'
	var petal = '6bfff733' if other else ('ffe2a1' if key.x<0 else 'ffc3bc')
	# Managed patches rebuild undergrowth when the player edits the terrain.
	var detail = Detail.new(other)
	detail.hillside(origin)
	detail.finish(patch)
	for i in 54:
		var p = origin+Vector2(rng.randf(),rng.randf())*TILE
		# Give crowns, boulders and flowers different setbacks on both trails and terraces.
		var setback = 3.2 if i<5 else (1.5 if i<11 else .8)
		if meadow.has_point(p) or Mountain.reserved(p.x,p.y) or Mountain.trail(p.x,p.y,setback): continue
		var x: float = p.x
		var z: float = p.y
		var y = Mountain.height(x,z)
		if i<5:
			var h = rng.randf_range(4.2,7.3)
			a.tree(x,z,h,other or rng.randf()<(.38 if z>45 else .12))
			var tree = a.grove.back()
			tree.position.y += y-.18
			a.tree_shadows.back().position.y = y-.18
			if a.grove.size()>1: tree.modulate = Color(a.grove.front().modulate,1)
			grove.append(tree)
		elif i<11:
			var size = rng.randf_range(.32,1.2)
			patch.box(x,y,z,size,size*.68,size*.84,rock)
			patch.box(x-.06,y+size*.34,z,size*.73,size*.14,size*.64,moss)
			var toe = x+size*.51
			patch.box(toe,Mountain.height(toe,z+.08),z+.08,size*.36,size*.32,size*.58,rock)
		else:
			var h = rng.randf_range(.14,.4)
			patch.box(x,y+h*.4,z,.07,h*1.08,.07,leaf)
			patch.box(x-.1,y+h*.31,z,.16,.082,.06,moss)
			patch.box(x+.07,y+h*.46,z,.12,.09,.06,leaf)
			if i%3 == 0:
				patch.box(x,y+h*.88,z,.16,.08,.11,petal)
				patch.box(x,y+h*.88+.05,z,.066,.06,.07,gold)
				if other: patch.box(x+.12,y+h*3,z,.056,.09,.056,flame)
	patch.finish()

# Blueprints use a quarter-metre grid. Rotate that entire grid, including its
# lettering and collision queries, rather than snapping a gate to a cardinal axis.
class TrailLot:
	var plan = Blueprint.new()
	var frame: Transform3D
	var inverse: Transform2D
	var art
	var layers := {}
	var entrance: float

	func _layer(world,key: int):
		var batch = Art.new()
		batch.sight = world.sight
		batch.cube = world.cube
		world.add_child(batch)
		layers[key] = batch
		return batch

	# Hand-painted eaves, lettering and lights belong to the exterior too.
	func interior(porch := 0):
		entrance = plan.lot_bounds.end.y-porch*plan.CELL
		art = _layer(art,-1)

	func cutaway(inside: bool):
		for key in layers:
			layers[key].visible = not inside or (key >= 0 and key <= plan.visible_level)

	func _init(a,p: Vector2,yaw: float):
		art = a
		frame = Transform3D(Basis(Vector3.UP,yaw),Vector3(p.x,Mountain.height(p.x,p.y),p.y))
		inverse = Transform2D(-yaw,p).inverse()

	func box(x,y,z,w,h,d,color):
		art.transforms.append(frame*Transform3D(Basis.from_scale(Vector3(w,h,d)),Vector3(x,y,z)))
		art.colors.append(preload('res://art.gd').pigment(color))

	func sign_text(text,pos,size,yaw):
		art.sign_text(text,frame*pos,size,yaw+inverse.get_rotation())

	func render():
		if layers.is_empty():
			plan.renderer.structure(plan,self)
		else:
			var world = art.get_parent()
			plan.renderer.art = self
			for item in plan.parts:
				var facade = item.kind in [plan.WALL,plan.WINDOW,plan.DOOR] and item.bounds().end.y >= entrance and item.turn%2 == 0
				var key = -1 if facade or item.kind == plan.ROOF else item.level
				art = layers[key] if layers.has(key) else _layer(world,key)
				plan.renderer.draw_item(plan,item)
			plan.renderer._clear_runs()
			for batch in layers.values():
				batch.finish()
				world.lamps.append_array(batch.lamps)
				world.halos.append_array(batch.halos)
		plan.renderer.art = null
		art = null

# Keep collisions loaded even when the nearby forest strip is unloaded.
func _lot(a,p: Vector2,w: int,d: int,yaw := 0.0,floor_style := 2) -> TrailLot:
	var lot = TrailLot.new(a,p,yaw)
	var c = lot.plan
	var size = Vector2i(w,d)
	var extent = Vector2(size)*c.CELL
	c.configure_lot(-extent*.5,size)
	c.renderer.emit_lights = false
	c.pave(c.BOARD,w,d,floor_style)
	var bounds = Transform2D(-yaw,p)*Rect2(-extent*.5,extent).grow(.19)
	for z in range(floori(bounds.position.y),ceili(bounds.end.y)):
		for x in range(floori(bounds.position.x),ceili(bounds.end.x)):
			var key = Vector2i(x,z)
			if not lots.has(key): lots[key] = []
			lots[key].append(lot)
	return lot

func home_at(p: Vector2) -> TrailLot:
	var key = Vector2i(p.floor())
	if key in lots:
		for lot in lots[key]:
			if lot.layers and lot.plan.lot_bounds.has_point(lot.inverse*p): return lot
	return null

func restore_floor(p: Vector2,level: int):
	var home = home_at(p)
	if not home: return
	var c = home.plan
	var q = home.inverse*p
	c.storey = level if home.layers.has(level) else 0
	c.ramp = c.index.find_kind(c.cell_at(q),c.storey,c.STAIRS)
	c.last_position = q
	if c.blocked(q):
		c.storey = 0
		c.ramp = null

func step_to(p: Vector2):
	var home = home_at(p)
	if home: home.plan.step_to(home.inverse*p)

func update_view(p: Vector2) -> bool:
	deck = home_at(p)
	var next = deck
	var changed = false
	if deck:
		var q = deck.inverse*p
		changed = deck.plan.update_view(q)
		if q.y >= deck.entrance-.25 and not deck.plan.storey: next = null
	if next == active and not changed: return false
	if active and active != next:
		active.cutaway(false)
		active.plan.inside = false
		active.plan.ramp = null
		active.plan.storey = 0
	active = next
	if active: active.cutaway(true)
	return true

func blocked(p: Vector2) -> bool:
	var key = Vector2i(p.floor())
	if key in obstacles:
		for v in obstacles[key]:
			if p.distance_squared_to(Vector2(v.x,v.y))<v.z: return true
	if lots.has(key):
		for lot in lots[key]:
			if lot.plan.blocked(lot.inverse*p): return true
	return false

func _gate(a,p: Vector2,label: String,yaw := 0.0):
	var lot = _lot(a,p,8,1,yaw)
	var c = lot.plan
	c.renderer.height_offset -= c.DECK-.06
	var gate = c.put(c.DOOR,0,0,c.GATE)
	gate.opened = true
	gate.inscription = label
	# Clamp the lantern brackets to the projecting ends of the crossbeam.
	for side in [-1,1]:
		var x = side*1.192
		lot.box(x,2.061,0,.103,.186,.274,'@423240')
		lot.box(x,1.914,0,.032,.14,.033,gilt)
		lot.box(x,1.724,0,.185,.252,.185,flame)
		for h in [1.59,1.852]:
			lot.box(x,h,0,.239,.044,.239,'@334052')
			lot.box(x,h+.013,0,.249,.015,.249,gilt)
		for s in [-1,1]:
			lot.box(x+s*.087,1.724,0,.022,.242,.202,'@663744')
		lot.box(x,1.72,0,.199,.025,.199,'5c7399' if other else 'c57135')
		lot.box(x,1.543,0,.079,.061,.079,gilt)
		lot.box(x,1.469,0,.049,.098,.048,'80dbe8' if other else 'ac3031')
	lot.render()

func _light(a,p: Vector2,style: int,yaw := 0.0):
	var lot = _lot(a,p,2,2,yaw)
	var c = lot.plan
	c.put(c.LANTERN,0,0,style)
	var y = c.DECK
	if style:
		# The spirit flame shows through the ribs on all four faces.
		for h in [.59,1.016]: lot.box(0,y+h,0,.373,.042,.373,'352e43')
		for side in [-1,1]:
			lot.box(side*.201,y+.82,0,.018,.338,.082,gilt)
			lot.box(0,y+.82,side*.201,.082,.338,.018,gilt)
		lot.box(0,y+.82,0,.422,.102,.422,flame)
		lot.box(0,y+1.107,0,.456,.022,.456,gilt)
		lot.box(0,y+1.144,0,.156,.062,.156,'344152')
	else:
		lot.box(0,y+.176,0,.292,.07,.292,'74766f')
		lot.box(0,y+.537,0,.25,.056,.25,'555961')
		for side in [-1,1]:
			lot.box(0,y+.35,side*.098,.074,.181,.015,'464656')
			lot.box(0,y+.373,side*.109,.044,.082,.012,gilt)
	lot.render()

# The ropes belong to the two permanent entrances, not to removable wall tiles.
func _rope(a,span: float,y: float,z: float):
	var straw = '95b1cd' if other else 'c39a60'
	var paper = 'c7fff451' if other else 'fff1cd'
	for i in 24:
		var t = (i-11.5)/12.
		var thick = .115-.05*t*t
		var twist = Basis(Vector3.BACK,atan(.34*t/span))
		var size = Vector3(span/12.+.009,thick,thick)
		a.transforms.append(Transform3D(twist*Basis.from_scale(size),Vector3(t*span,y+.17*t*t,z)))
		a.colors.append(Color(straw if i%2 else gold))
	for i in [-3,-1,1,3]:
		var x = i*span*.21
		var top = y+.17*pow(i*.21,2)
		a.box(x,top,z,.048,.124,.123,'843635')
		# Alternating folds of shide, with a torn end on the western strip.
		for j in (3 if i == -3 else 5):
			var fold = -1 if j%2 else 1
			var tilt = Basis(Vector3.BACK,fold*.46)
			var p = Vector3(x+.019*fold,top-.085-j*.065,z+.024+j*.01)
			a.transforms.append(Transform3D(tilt*Basis.from_scale(Vector3(.085,.097,.018)),p))
			a.colors.append(Color(paper if j%2 == 0 else ('85bbce' if other else 'cfbd9b')))

func _porch(a):
	# Hang from the projecting tile ends, clear of the name board and altar.
	a.box(0,2.154,.055,3.04,.092,.108,'613132')
	_rope(a,1.35,1.984,.119)
	for side in [-1,1]:
		var x = side*1.4
		a.box(x,2.4,.045,.061,.5,.086,'493437')
		a.box(x,2.15,.056,.106,.117,.136,gilt)
		a.box(x,2.01,.096,.023,.24,.024,'3e3035')
		for j in 9:
			var w = .357-.007*(j-4)*(j-4)
			var dye = '63dced38' if other else 'ff743428'
			a.box(x,1.495+j*.047,.096,w,.048,w,flame if j in [1,4,7] else dye)
		for y in [1.45,1.918]:
			a.box(x,y,.096,.265,.055,.265,'362736')
			a.box(x,y+.009,.096,.27,.016,.27,gilt)
		a.box(x,1.39,.096,.068,.083,.068,gilt)
		a.box(x,1.29,.096,.072,.13,.072,'793459' if other else 'ae3027')
		a.glow(x,1.68,.29,'6eeaff' if other else 'ff984b',1.43)

# Small patches of garden on the protected court. Sample the sloping terrace
# under each plant, leaving the crossing to the basin and ema rack open.
const Flora = preload('res://wild_flora_art.gd')

class Stonework extends Detail:
	# Bevel the lip independently of the dark, buried riser. Local +Z faces downhill.
	func slab(p: Vector3,right: Vector3,half: float,depth: float,tone: Color):
		var u = right*half
		var v = right.cross(Vector3.UP)*depth
		var outline = [p-u-v,p+u-v,p+u+v,p-u+v]
		_face(outline[0],outline[1],outline[2],tone,-2,outline[3])
		var bevel = Vector3.DOWN*.035
		var bottom = Vector3.DOWN*.42
		var dark = tone.darkened(.41)
		for i in 4:
			var a = outline[i-1]
			var b = outline[i]
			var outset = (a+b-p*2).normalized()*.022
			var c = a+bevel+outset
			var d = b+bevel+outset
			_face(a,c,d,tone.lightened(.12),-2,b)
			_face(c,c+bottom,d+bottom,dark,-2,d)

	func sand(p: Vector3):
		# Concentric comb marks disappear beneath the central stones.
		var sand_color = Color('857f9e' if other else 'ccba96')
		for i in 48:
			var a = Vector3(cos(i*TAU/48)*2.44,0,sin(i*TAU/48)*1.19)
			var b = Vector3(cos((i+1)*TAU/48)*2.44,0,sin((i+1)*TAU/48)*1.19)
			_face(p,p+a,p+b,sand_color,-2)
			for j in range(4,13):
				var r = j*.075
				var q = p+Vector3.UP*.012
				_face(q+a*r,q+a*(r+.016),q+b*(r+.016),sand_color.darkened(.22),-2,q+b*r)

func _ground(p: Vector2) -> Vector3:
	return Vector3(p.x,Mountain.footing(p),p.y)

func _forecourt(a):
	var stone = Stonework.new(other)
	var sand = _ground(Vector2(7.62,8.75))
	stone.sand(sand+Vector3.UP*.027)
	for mark in [Vector3(7.28,1.27,8.57),Vector3(7.97,.68,8.82),Vector3(6.26,.4,8.91),Vector3(9.5,.29,8.64)]:
		stone.rock(_ground(Vector2(mark.x,mark.z)),Vector2(.39,.34),mark.y,mark.x,roundi(mark.x*17),mark.y<1.)
	# The high cedar and the low maple frame opposite ends of the court.
	for tree in [['御神木',-6.84,2.23],['竹子',-9.68,3.31],['竹子',-9.16,2.6],['枫树',6.16,2.23],['松树',10.,7.91],['杉树',-9.7,9.35]]:
		var p = _ground(Vector2(tree[1],tree[2]))
		Flora.tree(a,p.x,p.y-.07,p.z,{id=tree[0],age=48},int(other),'秋' if not other else '冬',roundi(50+p.x*4))
	Flora.flush(a)
	for patch in [Vector2(-6.8,2.98),Vector2(-5.31,3.59),Vector2(-3.94,4.75),Vector2(-9.1,3.97),Vector2(-5.3,9.61),Vector2(4.27,2.6),Vector2(6.59,2.94),Vector2(8.82,1.56),Vector2(9.86,9.58),Vector2(3.89,5.07)]:
		var seed_index = roundi(120+patch.x*9+patch.y)
		for i in 6:
			var angle = seed_index+i*2.4
			var p = _ground(patch+Vector2(.94*cos(angle),.48*sin(angle)))
			var size = .27+.17*cos(angle*5.)
			stone.rock(p,Vector2(.24+size,.18+size*.52),size*1.6,angle,seed_index+i,i!=2)
		for i in 16:
			var angle = seed_index+i*2.4
			var p = _ground(patch+Vector2(1.25*cos(angle),.78*sin(angle)))
			stone.spray(p,.2+.16*absf(sin(angle*3.)),seed_index+i,false,false)
	# A chain of flat stones splits toward the basin and the votive rack.
	for side in [-1,1]:
		for i in 8:
			var p = _ground(Vector2(side*(2.55+i*.67),7.45+.38*sin(i*.59)))
			stone.rock(p,Vector2(.43,.52),.078,i*.37,i+16,false)
	for i in 96:
		var angle = i*2.4
		var p = _ground(Vector2(5.85,2.3)+Vector2(.41*cos(angle),.25*sin(angle))*sqrt(i))
		var u = Vector3(cos(angle),0,sin(angle))*.071
		var v = u.cross(Vector3.UP)*.61
		p.y += .032
		stone._face(p-u,p-v+Vector3.UP*.018,p+u,Color('a8cdf2' if other else ['d34b23','f69d3d','b95327'][i%3]),-1,p+v)
	for run in Mountain.COURT_RUNS:
		_stairs(stone,Vector2(0,run.w),Vector2.UP,run.w-run.x,2.24,run.w-run.z,run.z-run.y)
	stone.finish(a)

# A flush mosaic between two courses of coping. One brass ray always
# points up the next flight, including at switchbacks.
func _landing(stone: Stonework,start: Vector2,dir: Vector2,length: float,width: float,level: float):
	var right = Vector2(-dir.y,dir.x)
	var axis = Vector3(right.x,0,right.y)
	var up = Vector3.UP
	var center = start+dir*length*.5
	var base = Color('696780' if other else '91816c')
	var trim = Color(gold)
	level += .05
	var rows = ceili(length/.85)
	var span = length/rows
	for j in rows:
		var row = start+dir*((j+.5)*span)
		for col in range(-2,3):
			var p = row+right*(col*width*.4)
			var shade = base.lightened(.07*((j+col+2)%3))
			stone.slab(Vector3(p.x,level,p.y),axis,width*.2-.026,span*.5-.026,shade)
		for side in [-1,1]:
			var edge = row+right*side*(width+.165)
			stone.slab(Vector3(edge.x,level+.1,edge.y),axis,.148,span*.5-.025,base.darkened(.22))
	var hub = Vector3(center.x,level+.023,center.y)
	for i in 8:
		var ray = axis.rotated(up,-i*TAU/8)
		var crosswise = ray.cross(up)
		var tip = hub+ray*(.61 if i%2==0 else .43)
		var left = hub+ray*.19-crosswise*.085
		var right_tip = hub+ray*.19+crosswise*.085
		stone._face(hub,left,tip,trim,-2)
		stone._face(hub,tip,right_tip,trim.darkened(.27),-2)

func _stairs(stone: Stonework,start: Vector2,dir: Vector2,length: float,width: float,first: float,rest: float):
	var low = Mountain.footing(start)
	var high = Mountain.footing(start+dir*length)
	if rest>0:
		# The triangulated slope rounds the two lips of a diagonal landing.
		# Use its flat centre as the shared height of both adjoining flights.
		var level = Mountain.footing(start+dir*(first+rest*.5))
		_flight(stone,start,dir,first,width,low,level)
		_landing(stone,start+dir*first,dir,rest,width,level)
		start += dir*(first+rest)
		length -= first+rest
		low = level
	_flight(stone,start,dir,length,width,low,high)

func _flight(stone: Stonework,start: Vector2,dir: Vector2,length: float,width: float,low: float,high: float):
	var colors = ['645e7e','777092','837997','9288a4'] if other else ['847965','ac9876','96886f','baa886']
	var right = Vector2(-dir.y,dir.x)
	var axis = Vector3(right.x,0,right.y)
	var rise = high-low
	var steps = ceili(maxf(length/.44,rise/.19))
	var tread = length/steps
	for j in steps:
		var center = start+dir*((j+.5)*tread)
		# Set the whole course from its uphill lip. Sampling each stone on
		# the cross slope twists the row where it meets a turning apron.
		var level = low+rise*(j+1)/steps+.05
		var pieces = ceili(width*1.5)+j%2
		var left = -width
		for i in pieces:
			var end = width if i==pieces-1 else width*(2.*(i+1)/pieces-1)+.14*sin(i*3.2+j*4.1)
			var p = center+right*((left+end)*.5)
			stone.slab(Vector3(p.x,level,p.y),axis,(end-left)*.5-.032,tread*.5-.024,Color(colors[posmod(i*7+j*3+j/2,4)]))
			left = end
		for side in [-1,1]:
			var q = center+right*side*(width+.165)
			var edge = Vector3(q.x,level+.1,q.y)
			stone.slab(edge,axis,.148,tread*.5-.025,Color(colors[0]))
			# Recess a guide light in each end block and every sixth tread.
			if j==0 or j==steps-1 or j%6==3:
				var socket = edge+Vector3.UP*.004
				var u = axis*.105
				var v = axis.cross(Vector3.UP)*minf(.082,tread*.31)
				stone._face(socket-u-v,socket+u-v,socket+u+v,Color('394151'),-2,socket-u+v)
				socket.y += .006
				u *= .69
				v *= .57
				stone._face(socket-u-v,socket+u-v,socket+u+v,Color(flame),-2,socket-u+v)
			if (j+side)%5==0:
				stone.spray(_ground(q+right*side*.19),.28,j+3,false,false)

func _road(a):
	_porch(a)
	_forecourt(a)
	_gate(a,Vector2(0,11),'北山神社')
	_rope(a,.95,Mountain.height(0,11)+1.89,11.143)
	for side in [-1,1]:
		var lights = [2.2,6.,9.4,15.8] if side<0 else [2.2,4.7,9.4,13.2]
		for z in lights:
			var x = side*2.93
			_light(a,Vector2(x,z),int(other))
			var y = Mountain.height(x,z)
			a.glow(x,y+1.0,z,'74ebff' if other else 'ffab50',1.65)
			if not other:
				# Rain cap, chipped mossy shoulders and a bronze lotus finial.
				a.box(x,y+1.17,z,.614,.069,.614,'4d545a')
				a.box(x,y+1.257,z,.411,.071,.411,'848986')
				a.box(x,y+1.317,z,.285,.066,.285,'767d76')
				a.box(x,y+1.382,z,.129,.083,.129,'@495553')
				a.box(x,y+1.448,z,.076,.063,.076,'@bb904e')
				a.box(x+side*.188,y+1.217,z-.122,.213,.044,.328,'637248')
				for s in [-1,1]:
					a.box(x,y+1.026,z+s*.141,.025,.238,.023,'4c4844')
					a.box(x+s*.141,y+1.026,z,.023,.238,.025,'4c4844')
			else:
				for j in 3:
					a.box(x+.17*sin(j*4.+z),y+1.46+j*.14,z+.1*cos(j+z),.047,.085,.047,flame)
			# Layered stone plinth, a moss lip and small ferns at the outside edge.
			a.box(x,y+.034,z,.78,.17,.76,'535563')
			a.box(x,y+.132,z,.67,.058,.65,'777880')
			a.box(x+side*.23,y+.165,z-.12,.19,.035,.36,'586650' if not other else '576082')
			for j in 7:
				var u = x+side*(.43+.13*sin(j*4.))
				var v = z-.34+j*.11
				var h = .12+.12*absf(cos(j*2.))
				var blade = Basis(Vector3.FORWARD,side*(.6+.36*sin(j*2.)))
				a.transforms.append(Transform3D(blade*Basis.from_scale(Vector3(.06,h,.08)),Vector3(u,Mountain.height(u,v)+h*.32,v)))
				a.colors.append(Color('537088' if other else ['506335','78934d','92a559'][j%3]))
	a.finish()
	_path(a,Mountain.MAIN,true)
	for path in Mountain.RIMS: _path(a,path,false)
	for site in Mountain.BRANCHES:
		var path = Mountain.BRANCHES[site]
		var start = Vector2(path[0].x,path[0].z)
		var dir = start.direction_to(Vector2(path[1].x,path[1].z))
		var north = Vector2(dir.y,-dir.x)*signf(dir.x)
		var post = _lot(a,start+dir*4.5+north*1.65,1,1)
		var c = post.plan
		c.put(c.FENCE,0,0,2,0,Vector2i.ONE)
		post.box(0,1.78,.18,1.76,.52,.13,gilt)
		post.box(0,1.78,.25,1.7,.46,.03,'482830')
		post.box(0,2.076,.174,1.96,.092,.486,'364252')
		post.box(0,2.142,.084,1.84,.051,.271,'68808a')
		post.box(0,2.018,.354,1.48,.031,.065,flame)
		for side in [-1,1]:
			post.box(side*.738,1.846,.038,.079,.422,.096,'784134')
			for h in [1.608,1.948]: post.box(side*.799,h,.272,.043,.043,.024,gilt)
		post.sign_text(site+' →' if dir.x>0 else '← '+site,Vector3(0,1.78,.27),.29,0)
		post.render()
		_path(a,path,false)

func _path(a,path: Array,main: bool):
	var stones = ['59506e','706785','666281'] if other else ['7e8077','99927e','8c887f']
	var width = 3.0 if main else 1.6
	for i in range(1,path.size()):
		var start = Vector2(path[i-1].x,path[i-1].z)
		var end = Vector2(path[i].x,path[i].z)
		if absf(start.y)<=17 and absf(end.y)<=17: continue
		var length = start.distance_to(end)
		var dir = (end-start)/length
		var right = Vector2(-dir.y,dir.x)
		var yaw = -right.angle()
		# Put the gate run on the straight, never across the apron of a turn.
		if main and length>=11 and path[i].y==path[i-1].y and not Mountain.reserved((start.x+end.x)*.5,(start.y+end.y)*.5):
			var mid = (start+end)*.5
			var label = '拜 殿' if mid.y<40 else '御 神 道'
			if mid.y<0: label = '奥 参 道' if mid.y> -55 else '天 镜'
			_gate(a,mid,label,yaw)
			if length>=16:
				for side in [-1,1]: _gate(a,mid+dir*side*4,'',yaw)
		var basis = Basis(Vector3.UP,yaw)
		var count = ceili(length)
		var span = length/count
		var stepped = Mountain.has_steps(path[i-1],path[i])
		if stepped:
			var stone = Stonework.new(other)
			var rest = Mountain.landing_span(length) if main else 0.
			_stairs(stone,start,dir,length,width*.76,(length-rest)*.5,rest)
			stone.finish(a)
		for side in [-1,1]:
			# Stair coping already covers this strip, including the landing.
			var edge = start+right*side*(width-.22)
			var y0 = Mountain.height(edge.x,edge.y) if not stepped else 0.
			for j in (0 if stepped else count):
				var next = edge+dir*((j+1)*span)
				var y1 = Mountain.height(next.x,next.y)
				var t = (j+.5)*span
				var p = edge+dir*t
				# Leave the inside of bends and the mouths of side paths open.
				if t>1 and t<length-1 and absf(p.y)>17.5 and not Mountain.trail(p.x,p.y,-1):
					var pick = posmod(hash(Vector2i(p.round())),17)
					if pick<10:
						var drop = y1-y0
						var tilt = basis*Basis(Vector3.RIGHT,atan(drop/span))
						var size = Vector3(.18+.016*pick,.22,Vector2(span,drop).length()*.94)
						var base = Vector3(p.x,(y0+y1)*.5-.056,p.y)
						a.transforms.append(Transform3D(tilt*Basis.from_scale(size),base))
						a.colors.append(Color(stones[pick%3]))
						if pick<4:
							a.transforms.append(Transform3D(tilt*Basis.from_scale(Vector3(.14,.027,size.z*.54)),base+tilt.y*.116))
							a.colors.append(Color('586f91' if other else '697643'))
				y0 = y1
			if main and i==1: continue # The foot gate already has paired lanterns.
			var pairs = int(length>=9 and i%2==0) if main else int(length>=13)
			for j in pairs:
				var t = length*(j+.5)/pairs
				if not main and i==1 and side*dir.x<0 and t<7: continue
				var p = start+dir*t+right*side*(width+.12)
				if absf(p.y)<=17.5 or Mountain.trail(p.x,p.y,-.65): continue
				_light(a,p,int(other),yaw)
		a.finish()

# Distinguish the seals by silhouette even when labels are hidden by the camera.
func _votive(lot,site: String):
	var dark = '39304c' if other else '432c26'
	var wood = '735875' if other else '96512f'
	var cord = 'b6c5e1' if other else 'cead77'
	match site:
		'御神镜':
			for i in 24:
				var angle = i*TAU/24
				lot.box(.54*cos(angle),1.02+.54*sin(angle),-.21,.068,.069,.06,gilt if i%3 else flame)
		'西风铃':
			for side in [-1,1]:
				lot.box(side*1.36,1.27,-.38,.106,2.55,.12,dark)
				for y in [.26,2.27,2.46]: lot.box(side*1.36,y,-.38,.15,.045,.16,gilt)
			lot.box(0,2.42,-.38,3.12,.14,.18,wood)
			lot.box(0,2.53,-.38,3.26,.075,.31,dark)
			for j in 9:
				var x = (j-4)*.296
				var line = .09+.06*posmod(j*5,4)
				var y = 2.35-line
				lot.box(x,2.35-line*.5,-.38,.015,line,.015,cord)
				for n in 3:
					var d = .09+.038*n
					lot.box(x,y-.025-.05*n,-.38,d,.052,d,['316062','568888','a4d8cb'][n])
				lot.box(x,y-.21,-.38,.014,.126,.014,gilt)
				lot.box(x,y-.39,-.38,.075,.26,.018,['e6846a','e5ca88','92c2c9'][j%3])
				lot.box(x,y-.31,-.38,.08,.022,.023,dark)
		'东月井':
			for side in [-1,1]:
				lot.box(.72*side,1.08,-.27,.116,2.18,.14,wood)
				lot.box(.72*side,.29,-.27,.21,.48,.23,'555551')
				lot.box(.72*side,1.91,-.27,.16,.11,.19,cord)
			lot.box(0,2.08,-.27,1.93,.15,.21,dark)
			lot.box(0,2.19,-.27,2.08,.08,.38,'637070')
			for x in [-.1,.1]: lot.box(x,1.93,-.27,.052,.34,.34,wood)
			lot.box(0,1.93,-.27,.29,.128,.128,gold)
			lot.box(0,1.47,-.13,.027,1.05,.027,cord)
			lot.box(0,1.04,-.13,.19,.2,.18,'a87445')
			for h in [.956,1.128]: lot.box(0,h,-.13,.21,.026,.20,'@414142')
			lot.box(0,1.145,-.13,.155,.014,.148,'5996a9')
			for i in 6: lot.box(.72,1.55+.043*i,-.27,.16,.036,.19,cord)
		'北祭坛':
			for j in 7:
				var x = (j-3)*.39
				var h = 1.33+.43*(3-absi(j-3))
				lot.box(x,h*.5,-.45,.32,h,.19,'505563')
				lot.box(x,h,-.45,.36,.085,.23,'798184')
				lot.box(x,h-.19,-.345,.078,.082,.035,flame)
				for i in 3: lot.box(x,h-.35-i*.096,-.348,.112-.025*i,.028,.023,gilt)
		'南石灯':
			for s in [-1,1]:
				for i in 3:
					var x = s*(.48+.17*i)
					var h = .44+i*.175
					lot.box(x,h*.5,.31,.119,h,.12,'d7ae71')
					lot.box(x,h,.31,.122,.047,.13,dark)
					lot.box(x,h+.086,.31,.064,.136,.062,flame)
					lot.box(x,h+.164,.31,.032,.06,.035,'fff4b344')

func _rest(a,site: String,p: Vector2):
	# Leave the full east-west crossing and the southern half of the terrace clear.
	var lookout = site == '月见台'
	var lot = _lot(a,p+Vector2(0,-3.5),24,12,0,0 if lookout else 2)
	var c = lot.plan
	for x in [0,22]: c.put(c.LANTERN,x,2,1)
	for x in [3,16]: c.put(c.BENCH,x,6)
	if lookout:
		for x in range(0,24,4): c.put(c.FENCE,x,0,1)
		for x in [0,23]: c.put(c.FENCE,x,4,1,1)
		# A brass lunar calendar fixed to the inside of the viewing rail.
		lot.box(0,.91,-1.24,2.16,.41,.075,'@242941')
		for side in [-1,1]: lot.box(0,.91+side*.207,-1.24,2.22,.037,.096,gilt)
		for phase in range(-3,4):
			for row in range(-4,5):
				var r = sqrt(20.25-row*row)*.026
				var w = r*(2.-abs(phase)*.56)
				lot.box(phase*.29+sign(phase)*(r-w*.5),.91+row*.026,-1.19,w,.026,.02,'@ffdfa1')
	else:
		c.put(c.TABLE,10,5)
		# Lacquer bento, rice with a pickled plum and a pair of chopsticks.
		lot.box(0,.89,.125,.74,.125,.5,'782733')
		lot.box(-.13,.96,.125,.39,.04,.42,'fff1d3')
		lot.box(-.13,.99,.125,.11,.055,.11,'cd4931')
		for j in 3: lot.box(.21,.97,-.01+j*.14,.22,.07,.11,['eb9a43','9fb25c','f0cd6a'][j])
		for z in [.41,.46]: lot.box(0,.84,z,.64,.026,.025,'4a3128')
		for j in 9:
			lot.box(-2.14+j*.128,.732,.25,.127,.024,.44,'c07256' if j%2 else 'ecc88c')
		for j in 4: lot.box(-1.63,.748,.08+j*.1,1.15,.009,.021,'863c36')
		lot.box(-1.96,.946,.24,.16,.39,.16,'406466')
		for h in [.78,1.08,1.16]: lot.box(-1.96,h,.24,.175,.052,.174,'cac4a7')
	lot.box(0,.13,1.5,1.36,.26,.04,'482830')
	lot.sign_text(site,Vector3(0,.13,1.53),.2,0)
	lot.render()

# The transoms sit between the column capitals and the underside of the roof.
func _transoms(lot: TrailLot):
	var beam = '503655' if other else '70312b'
	var trim = '8c83a8' if other else 'b74b2d'
	var y = lot.plan.DECK+lot.plan.RISE
	for side in [-1,1]:
		var z = side*.625
		lot.box(0,y-.052,z,2.65,.092,.17,beam)
		lot.box(0,y-.241,z,2.68,.061,.127,trim)
		lot.box(0,y-.205,z,2.59,.023,.134,gilt)
		for j in range(-7,8):
			var x = j*.16
			lot.box(x,y-.145,z,.047,.133,.102,beam)
			if j%3==0: lot.box(x,y-.147,z,.089,.08,.112,flame)
		for s in [-1,1]:
			var x = s*1.165
			lot.box(x,y-.289,z,.33,.055,.166,beam)
			lot.box(x,y-.349,z,.214,.073,.139,trim)
			lot.box(x,y-.342,z,.087,.047,.151,gilt)
		lot.box(side*1.375,y-.056,0,.146,.096,1.17,beam)
		lot.box(side*1.375,y-.125,0,.13,.043,1.17,gilt)

# Keep the approach open. The crescent sits inside the protected site radius.
func _enclosure(a,site: String,p: Vector2):
	var detail = Detail.new(other)
	var well = site=='东月井'
	var north = site in ['北祭坛','御神镜']
	var chimes = site=='西风铃'
	var foliage = '7390ab' if other else ('557b48' if well else '7a9146')
	var petal = '90e5ff' if other else ('9499cf' if well else ('e5a242' if chimes else 'c34236'))
	var seed_index = posmod(hash(site),83)
	for j in 19:
		if site=='御神镜' and j>=6 and j<=15: continue # Rear torii and restored sanctuary.
		var angle = (j-9)*.177
		var x = p.x+2.36*sin(angle)
		var z = p.y-2.47*cos(angle)
		var base = Vector3(x,Mountain.height(x,z),z)
		var pick = seed_index+j*7
		var r = .29+.14*absf(sin(pick))
		var rise = (.15+r*.47)*(.68+.36*cos(angle*3.1+pick))
		if north and j in [3,4,14,16]: rise += .68
		detail.rock(base,Vector2(r*1.34,r),rise,angle,pick,j%4!=0)
		var stem = base+Vector3.UP*rise*.89
		detail.spray(stem,.3+r*.54,pick,well or chimes,site=='南石灯')
		if j%3==1 or north: continue
		for n in 3:
			var u = stem.x+.12*cos(n*2.1+j)
			var v = stem.z+.12*sin(n*2.1+j)
			var h = .28+.16*sin(j+n)*.65
			a.box(u,stem.y+h*.5,v,.023,h,.024,foliage)
			a.box(u,stem.y+h,v,.128,.077,.112,petal)
			a.box(u+.024,stem.y+h+.046,v,.062,.032,.065,'ffdf9f')
	# Stepping stones settle the front edge of the deck into the gravel.
	for j in 5:
		var x = p.x+(j-2)*.61
		var z = p.y-.28+.08*cos(j*3.4)
		detail.rock(Vector3(x,Mountain.height(x,z),z),Vector2(.35,.29),.064+.014*(j%2),.12*sin(j),j+seed_index,false)
	detail.finish(a)

func _landmark(a,site: String,p: Vector2,taken: bool):
	if site in ['松风坪','月见台']:
		_rest(a,site,p)
		return
	if site == '北山山道':
		_gate(a,p+Vector2(0,-3),'幽 境' if other else '北 山')
		for side in [-1,1]:
			_light(a,p+Vector2(side*2.7,0),1)
			_light(a,p+Vector2(side*2.7,-4.6),1)
		return
	if site not in ['手水舍','绘马架']: _enclosure(a,site,p)
	var shelter = site in ['御神镜','手水舍','绘马架']
	var fixture = p+Vector2.UP
	var lot = _lot(a,fixture,12,6 if shelter else 4)
	var c = lot.plan
	var y = lot.frame.origin.y+c.DECK
	if shelter:
		for x in [0,11]:
			for z in [0,5]: c.put(c.FENCE,x,z,2,0,Vector2i.ONE)
		c.pave(c.ROOF,12,6,3)
		_transoms(lot)
	match site:
		'御神镜':
			_gate(a,p+Vector2(0,-2.5),'常 夜' if other else '天 镜')
			c.put(c.TABLE,4,1,6)
			a.glow(p.x,y+1,fixture.y+.32,'ff7aa7' if other else '8df9ff',2.55)
		'手水舍': c.put(c.TABLE,4,1,5)
		'绘马架': c.put(c.SCREEN,3,2,1)
		'西风铃': c.put(c.SCREEN,3,1,2)
		'东月井': c.put(c.TABLE,4,0,7)
		'北祭坛': c.put(c.TABLE,4,0,8)
		'南石灯': c.put(c.LANTERN,5,1)
	for x in [1,9]:
		c.put(c.LANTERN,x,1,int(site!='南石灯' and (not other or taken)))
	_votive(lot,site)
	lot.render()
	var label = site+' · 已收印' if other and taken else site
	a.sign_text(label,Vector3(p.x,y-.12,fixture.y+(.76 if shelter else .51)),.20)
