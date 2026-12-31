extends 'res://cabin.gd'

# Scenery needs the layout switches, not a second player's inventory.
func _init():
	bag = {'building':false,'blueprint':Bag.BOARD,'unlocked':['torii','lantern']}

func put(type: int,x: int,z: int,style = 0,rotation = 0,size = Vector2i.ZERO):
	var part = piece(type,Vector2i(x,z),rotation,level,size)
	part.finish = style
	var error = add_layout(part)
	if error: push_error('%s (%d,%d): %s' % [NAMES[type],x,z,error])
	return part

func pave(type: int,w: int,d: int,style: int):
	for z in range(0,d,4):
		for x in range(0,w,4):
			put(type,x,z,style,0,Vector2i(mini(4,w-x),mini(4,d-z)))

func span(x: int,z: int,n: int,style: int,rotation = 0):
	for i in range(0,n,4):
		put(WALL,x+(0 if rotation else i),z+(i if rotation else 0),style,rotation,Vector2i(mini(4,n-i),1))

const Estate = preload('res://estate_rooms.gd')
const Residential = preload('res://residential.gd')
const BLOCK = preload('res://data/buildings/shops.tres')
const SHRINE = preload('res://data/buildings/shrine.tres')
const Shop = preload('res://data/buildings/shop.gd')
static var plans: Array[Shop] = []
static var TITLES: Array[String] = []
static var FLOORS: Array[int] = []

static func _static_init():
	plans.resize(BLOCK.entries.size())
	for plan in BLOCK.entries:
		assert(not plans[plan.id])
		plans[plan.id] = plan
	for plan in plans:
		TITLES.append(plan.title)
		FLOORS.append(plan.floors)

var design: Shop
var address = {}
var shop_id = -1
var glazing: ShaderMaterial

func local_point(p: Vector2) -> Vector2:
	var d = p-address.center
	return address.center+Vector2(d.dot(address.facing.orthogonal()),d.dot(address.facing))

func street_point(p: Vector2) -> Vector2:
	var d = p-address.center
	return address.center+address.facing.orthogonal()*d.x+address.facing*d.y

func shop(id: int,origin: Vector2,glass: ShaderMaterial):
	shop_id = id
	glazing = glass
	configure_lot(origin,Vector2i(address.footprint/CELL))
	design = plans[id]
	if address.kind == 'civic':
		preload('res://civic.gd').layout(self)
		return
	if address.kind != 'shop': return
	var plaster = design.plaster
	var floors = address.get('floors',FLOORS[id])
	for floor_index in floors:
		level = floor_index
		var surface = Estate.surface(id,level) if id >= Estate.FIRST else 0
		if not level and design.ground >= 0: surface = design.ground
		for z in range(0,32,4):
			for x in range(0,20,4):
				# Aligned flights share one open shaft on all upper floors.
				if level and x == 12 and z in [8,12]: continue
				put(BOARD,x,z,surface)
		if level+1 < floors: put(STAIRS,12,8,0,0,Vector2i(4,HEIGHT))
		span(0,0,20,plaster)
		for x in [0,19]:
			span(x,1,29,plaster,1)
			if id < Estate.FIRST: put(WINDOW,x,17,2,1)
		for x in [2,12]: put(WINDOW,x,0,1,0,Vector2i(6,1))
		if not level:
			span(0,30,6,plaster)
			span(14,30,6,plaster)
			var entry = put(DOOR,6,30,design.door)
			entry.inscription = address.get('title',TITLES[id])
			entry.opened = true
			if design.full_height_window:
				sill = 1
				panes = MAX_WINDOW
			for x in [1,15]: put(WINDOW,x,30,design.window,0,Vector2i(4,1))
			sill = 2
			panes = 4
		else:
			span(0,30,20,plaster)
			for x in [2,11]: put(WINDOW,x,30,1 if (id+level+x)%3 else 2,0,Vector2i(7,1))
		if id >= Estate.FIRST: Estate.furnish(self)
		else: preload('res://shop_interior.gd').furnish(self)
	pave(ROOF,20,32,design.roof)

func draw_shop_part(a,item):
	if address.kind == 'civic':
		preload('res://civic.gd').draw(a,self,item)
		return
	if address.kind != 'shop':
		Residential.draw(a,self,item)
		return
	a.align_piece(item)
	if shop_id >= Estate.FIRST and item.rect.position.y == 30 and item.kind in [DOOR,WINDOW]:
		Estate.facade(a,self,item)
	elif not item.level and item.rect.position.y == 30 and item.kind in [DOOR,WINDOW]:
		preload('res://arcade_art.gd').facade(a,self,item)
	elif item.kind == WINDOW and item.level and item.rect.position.y == 30 and shop_id in [1,2,3,4]:
		preload('res://shop_windows.gd').upstairs(a,self,item)
	elif item.kind == WALL and item.rect.position == Vector2i(8,0):
		a.draw_item(self,item)
		# The rear wall stays in the room batch when the street facade is cut away.
		var fluorescent = design.fluorescent and not item.level
		for z in [2.13,5.12]:
			a.glow(0,1.73,z,'fff4cf' if fluorescent else 'ffcf92',1.84 if fluorescent else 1.48)
			if fluorescent:
				a.box(0,1.88,z,1.24,.07,.24,'57616d')
				for dz in [-.055,.055]: a.box(0,1.835,z+dz,1.18,.028,.055,'fff8d811')
	elif item.kind == ROOF and design.service_roof:
		# Estate roofs are drawn as a single span by the entrance facade.
		if shop_id < Estate.FIRST or address.is_empty(): _service_roof(a,item)
	elif shop_id >= Estate.FIRST:
		if item.kind not in FURNITURE_HEIGHT or not Estate.draw(a,self,item): a.draw_item(self,item)
	elif item.kind not in FURNITURE_HEIGHT or not preload('res://shop_interior.gd').draw(a,self,item): a.draw_item(self,item)

# Modular bitumen roof, coping, drain channels and paired condenser units.
func _service_roof(a,item):
	var p = item.rect.position
	a.box(0,RISE+.04,0,1,.08,1,'444e60')
	a.box(0,RISE+.084,0,.985,.015,.985,'59667a' if (p.x+p.y)%12 else '505969')
	for side in [-1,1]:
		if p.x == (0 if side < 0 else 16):
			a.box(side*.44,RISE+.18,0,.12,.2,1,'485368')
			a.box(side*.44,RISE+.30,0,.15,.04,1,'@a5afaf')
		if p.y == (0 if side < 0 else 28):
			# End the crosspieces at the side rails instead of overlapping their top faces.
			var edge = int(p.x == 0)-int(p.x == 16)
			a.box(edge*.06,RISE+.18,side*.44,1-abs(edge)*.12,.2,.12,'4a5769')
			a.box(edge*.0675,RISE+.30,side*.44,1-abs(edge)*.135,.04,.15,'@b4bab2')
	if p.x in [4,8,12,16] and p.y == 8:
		for z in [-.39,-.31]:
			a.box(0,RISE+.143,z,1,.054,.055,'@b1b8bc')
			a.box(.33,RISE+.143,z,.065,.071,.072,'@515c68')
	if p.x == 16 and p.y in [12,16,20]:
		a.box(0,RISE+.122,0,.26,.06,1,'@353e50')
		for k in 12: a.box(0,RISE+.157,(k-5.5)/12,.25,.017,.028,'@98a7ad')
	# Raised skylight and a flashed curb on the service roofs, away from the drains.
	if p.x == 8 and p.y in [16,20]:
		a.box(0,RISE+.144,0,.74,.11,1,'343f4c')
		a.box(0,RISE+.213,0,.663,.047,.944,'75989c')
		for s in [-1,1]: a.box(s*.337,RISE+.235,0,.038,.046,.987,'@c1c5b6')
		for z in [-.47,0,.47]: a.box(0,RISE+.242,z,.688,.034,.032,'@525c62')
	if p.x in [4,8] and p.y == 8:
		for s in [-1,1]: a.box(s*.32,2.14,0,.084,.1,.53,'@2c3648')
		a.box(0,2.46,0,.91,.56,.48,'c4c8bc')
		a.box(-.082,2.46,.245,.52,.48,.024,'344155')
		for k in 10: a.box(-.082,2.25+k*.046,.264,.52,.015,.02,'@879298')
		a.box(.304,2.61,.248,.11,.048,.02,'be5638')

func gate():
	pave(BOARD,16,4,SHRINE.gate_paving)
	var entry = put(DOOR,4,1,GATE)
	entry.opened = true
	entry.inscription = SHRINE.inscription
	for x in [0,14]: put(LANTERN,x,1,SHRINE.lantern)

func railing(d: int):
	pave(BOARD,16,d,SHRINE.walkway)
	for x in range(0,16,4): put(FENCE,x,d-1)

func install(layer,origin: Vector2):
	renderer.offset = origin-ORIGIN
	renderer.structure(self,layer)
