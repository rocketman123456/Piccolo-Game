extends RefCounted

# All buildings and furnishings are Blueprint pieces. The lot frame also carries
# the small painted details so a whole frontage turns with its street.
static func draw(a,other: bool,origin: Vector3,lot: Callable):
	var p := Vector2(origin.x,origin.z)
	var tea = lot.call(a,p+Vector2(7.45,-1.4),20,20,0.,0)
	tea.interior(4)
	var c = tea.plan
	_walls(c,20,16,3,2,3)
	c.put(c.STAIRS,12,4,0,0,Vector2i(4,c.HEIGHT))
	# Keep the central aisle from the noren to the kitchen open, with a
	# cross-aisle in front of the stairs and seating against the west wall.
	c.put(c.BOOKCASE,1,1)
	c.put(c.STOVE,6,1)
	c.put(c.SINK,15,1)
	c.put(c.TABLE,1,7)
	c.put(c.CHAIR,2,5)
	c.put(c.CHAIR,2,10,0,2)
	c.put(c.PLANT,17,12)
	for x in [11,15]: c.put(c.TABLE,x,16)
	for x in [0,19]: c.put(c.FENCE,x,19,2,0,Vector2i.ONE)
	_upper(c,20,20,12)
	_walls(c,20,16,0,6,0)
	c.put(c.BED,2,2)
	c.put(c.SCREEN,2,10)
	c.put(c.CABINET,7,1,0,1)
	c.put(c.LAMP,17,1).opened = true
	c.put(c.PLANT,17,12)
	for x in range(0,20,4): c.put(c.FENCE,x,19,0)
	for x in [0,19]: c.put(c.FENCE,x,16,0,1,Vector2i(3,1))
	c.put(c.PLANTER,14,17)
	c.pave(c.ROOF,20,20,0)
	_tile_trim(tea,false,0)
	_shopfront(tea,other)
	tea.render()

	# The covered walk follows the west wall, leaving both ends open.
	var walk = lot.call(a,p+Vector2(4.125,-1.75),4,16,0.,0)
	var rail = walk.plan
	for z in range(0,16,4): rail.put(rail.FENCE,0,z,0,1)
	for z in [0,15]: rail.put(rail.FENCE,3,z,2,0,Vector2i.ONE)
	rail.pave(rail.ROOF,4,16,2)
	# Carry the narrow canopy on a pair of beams; light the aisle from above.
	for side in [-1,1]:
		walk.box(side*.375,2.253,0,.107,.168,4.02,'603830')
		for z in [-1.875,1.875]:
			walk.box(side*.375,1.22,z,.115,1.94,.119,'853b2d')
			walk.box(side*.375,2.141,z,.164,.079,.177,'cc9358')
	for z in [-1.38,0.,1.38]:
		walk.box(0,2.218,z,.92,.095,.124,'683e34')
		walk.box(0,2.144,z,.42,.087,.216,'2d3b41')
		walk.box(0,2.089,z,.337,.047,.165,'7ee8fd35' if other else 'ffce7823')
	walk.render()
	_house(lot.call(a,p+Vector2(5.5,-6),12,16,PI*.5,0),other,1,3,4,false)
	_house(lot.call(a,p+Vector2(9,-11),16,16,0.,0),other,2,2,2,true)
	var wood = lot.call(a,p+Vector2(4.75,-11),10,12,0.,2)
	wood.interior()
	var shed = wood.plan
	_walls(shed,10,12,1,1,0)
	shed.put(shed.CABINET,1,1)
	shed.put(shed.BENCH,7,4,0,1)
	shed.put(shed.LAMP,7,1).opened = true
	shed.pave(shed.ROOF,10,12,2)
	_tile_trim(wood,false,2)
	_frontage(wood,other)
	wood.render()

static func hamlet(a,other: bool,origin: Vector3,lot: Callable):
	var p := Vector2(origin.x,origin.z)
	if origin.y<0:
		_house(lot.call(a,p+Vector2(2.62,-1.74),16,16,-.12,0),other,1,2,0,true)
		_house(lot.call(a,p+Vector2(-2.84,-.22),16,14,.16,1),other,2,3,1,false)
	else:
		_house(lot.call(a,p+Vector2(-2.48,-1.03),16,16,.036,0),other,0,3,1,true)
		_house(lot.call(a,p+Vector2(2.68,.15),14,14,-.075,1),other,1,0,2,false)
	var well = lot.call(a,p+Vector2(.16,2.47),6,5,0.,2)
	var c = well.plan
	c.put(c.TABLE,1,1,7)
	for x in [0,5]: c.put(c.FENCE,x,1,2,0,Vector2i.ONE)
	c.pave(c.ROOF,6,5,2)
	# Bearing blocks, a hand crank and an open bail above the bucket.
	for side in [-1,1]:
		well.box(side*.625,2.198,-.25,.134,.236,.142,'743e31')
		well.box(side*.625,1.96,-.25,.228,.202,.233,'@4e4141')
		well.box(side*.625,1.96,-.25,.246,.121,.127,'@bb9054')
		well.box(side*.103,1.338,-.16,.02,.194,.023,'@393743')
	well.box(0,1.424,-.16,.223,.031,.026,'795333')
	well.box(.758,1.96,-.25,.223,.069,.071,'@8b6c48')
	well.box(.839,1.842,-.25,.057,.292,.058,'@694434')
	well.box(.9,1.721,-.25,.161,.064,.072,'c38b4c')
	well.box(0,2.287,-.25,1.464,.131,.172,'63362c')
	well.box(0,2.201,-.25,.427,.052,.204,'74cdff47' if other else 'ffcb7341')
	well.box(0,1.96,-.25,1.36,.085,.092,'4c3431')
	for x in [-.12,.12]: well.box(x,1.96,-.25,.048,.25,.25,'aa6e40')
	well.box(0,1.96,-.25,.22,.15,.15,'d0aa6a')
	well.box(0,1.691,-.16,.025,.536,.025,'d9b374')
	for i in 5: well.box((i-2)*.038,1.96,-.25,.029,.184,.184,'ecc880')
	well.box(0,1.16,-.16,.23,.23,.22,'ac774a')
	for y in [1.08,1.24]: well.box(0,y,-.16,.24,.024,.235,'@444353')
	well.render()
	var seat = lot.call(a,p+Vector2(-3.15,4.65),12,3,PI,2)
	c = seat.plan
	c.put(c.BENCH,0,0)
	c.put(c.PLANTER,5,0)
	c.put(c.LANTERN,10,0,0)
	seat.render()

# Width and depth in quarter-metre construction cells. Keep the porch beyond
# the front wall on the tea house; smaller houses use their full floor depth.
static func _walls(c,w: int,d: int,plaster: int,entry: int,dye: int):
	c.span(0,0,w,plaster)
	c.put(c.WINDOW,2,0,2,0,Vector2i(w-4,1))
	for x in [0,w-1]:
		c.span(x,1,d-2,plaster,1)
		c.put(c.WINDOW,x,3,1 if x else 2,1,Vector2i(d-6,1))
	var end := entry+8
	c.span(0,d-1,entry,plaster)
	c.span(end,d-1,w-end,plaster)
	var door = c.put(c.DOOR,entry,d-1,dye)
	door.opened = true
	if entry >= 4: c.put(c.WINDOW,1,d-1,1,0,Vector2i(entry-2,1))
	if w-end >= 3: c.put(c.WINDOW,end+1,d-1,1,0,Vector2i(w-end-2,1))

static func _upper(c,w: int,d: int,shaft: int):
	c.level = 1
	for z in range(0,d,4):
		for x in range(0,w,4):
			if x == shaft and z in [4,8]: continue
			c.put(c.BOARD,x,z,1)

static func _house(site,other: bool,tile: int,wall: int,dye: int,tall: bool):
	site.interior()
	var c = site.plan
	var w: int = c.lot.size.x
	var d: int = c.lot.size.y
	var diner := w == 12
	_walls(c,w,d,wall,2 if tall else (1 if diner else 3),dye)
	if tall:
		# The door, stair and upper landing share a centreline. Keep the
		# space directly behind the stair clear of the kitchen cabinets.
		c.put(c.STAIRS,4,4,0,0,Vector2i(4,c.HEIGHT))
		c.put(c.STOVE,1,1)
		c.put(c.SINK,11,1)
		c.put(c.TABLE,11,8)
		c.put(c.CHAIR,12,6)
		c.put(c.CHAIR,12,11,0,2)
		_upper(c,w,d,4)
		c.span(0,0,w,0)
		for x in [0,w-1]:
			c.span(x,1,d-2,0,1)
			c.put(c.WINDOW,x,5,1,1,Vector2i(6,1))
		c.span(0,d-1,w,0)
		for x in [1,9]: c.put(c.WINDOW,x,d-1,1,0,Vector2i(6,1))
		c.put(c.BED,11,2)
		c.put(c.DESK,10,12,0,2)
		c.put(c.CHAIR,12,10)
		c.put(c.LAMP,1,1).opened = true
	else:
		c.put(c.STOVE,1,1)
		c.put(c.SINK,5,1)
		if diner:
			c.put(c.TABLE,7,8)
			c.put(c.CHAIR,8,6)
			c.put(c.CHAIR,8,11,0,2)
			c.put(c.PLANT,1,12)
		else:
			c.put(c.BED,w-5,5)
			c.put(c.TABLE,1,7)
			c.put(c.CHAIR,2,5)
			c.put(c.CHAIR,2,10,0,2)
	var gable := tile != 2
	for z in range(0,d,4):
		for x in range(0,w,4):
			var size := Vector2i(mini(4,w-x),mini(4,d-z))
			c.put(c.ROOF,x,z,tile,int(gable),Vector2i(size.y,size.x) if gable else size)
	_tile_trim(site,gable,tile)
	_frontage(site,other)
	if tall:
		var front := d*.125
		# A line of drying persimmons under the sill.
		for j in 5:
			var x := .49+j*.212
			var n := 2+j%3
			site.box(x,2.18-.07*n,front+.19,.015,.14*n,.015,'bc9859')
			for i in n:
				site.box(x,2.10-.14*i,front+.19,.125,.112,.115,'82b3cd' if other else ('e78436' if i%2 else 'ac4629'))
	site.render()

# Use the arcade's cedar frames, metal drip caps and lit sliding sashes.
# Position the shelf from the actual front window, never across the entry.
static func _frontage(site,other: bool):
	var c = site.plan
	var width: float = c.lot.size.x*c.CELL
	var front: float = c.lot.size.y*c.CELL*.5
	var frame := '48263c' if other else '483629'
	var trim := '194858' if other else '42634c'
	var tube := '68fff114' if other else 'ffce7114'
	var cap := '@45526a' if other else '@939697'
	site.box(0,2.25,front+.10,width+.15,.12,.31,frame)
	site.box(0,2.325,front+.11,width+.19,.04,.36,cap)
	site.box(0,2.214,front+.267,width+.16,.045,.03,'b77f49')
	for side in [-1,1]:
		var post: float = side*(width*.5-.09)
		site.box(post,1.18,front+.034,.126,2.02,.096,frame)
		for y in [.36,2.04]: site.box(post,y,front+.035,.145,.052,.118,'c3ae91')
	# Folded copper gutter, outlet shoe and downpipe hugging the left post.
	var pipe := -width*.5+.09
	site.box(0,2.376,front+.277,width+.144,.064,.07,'@'+trim)
	site.box(0,2.408,front+.313,width+.152,.019,.022,cap)
	site.box(pipe,2.291,front+.212,.137,.17,.209,'@'+trim)
	site.box(pipe,1.262,front+.147,.069,2.032,.071,'@465552')
	for y in [.37,1.34,2.167]: site.box(pipe,y,front+.143,.097,.054,.098,'@b48a58')
	site.box(pipe,.254,front+.197,.093,.084,.163,'@'+trim)
	site.box(pipe,.254,front+.281,.064,.053,.013,frame)
	for item in c.parts:
		if item.rect.position.y != c.lot.size.y-1: continue
		var bounds: Rect2 = item.bounds()
		var x := bounds.get_center().x
		if item.kind == c.DOOR:
			# A narrow projecting hood with a light strip beneath the lip.
			site.box(x,2.365,front+.32,2.28,.085,.72,trim)
			site.box(x,2.42,front+.32,2.32,.034,.74,cap)
			site.box(x,2.307,front+.63,2.19,.036,.055,tube)
			for side in [-1,1]:
				var support: float = x+side*.943
				_slant(site,Vector3(support,2.176,front+.274),Basis(Vector3.RIGHT,-PI*.25),Vector3(.07,.068,.46),frame)
				site.box(support,2.289,front+.343,.093,.075,.612,frame)
				site.box(support,2.289,front+.652,.097,.079,.023,'e7b671')
		elif item.kind == c.WINDOW:
			var w := bounds.size.x
			var sill: float = item.elevation()+item.sill*c.CELL
			var h: float = item.panes*c.CELL
			for side in [-1,1]:
				site.box(x+side*w*.25,sill+h*.5,front+.011,w*.5-.042,h-.07,.018,'41516a' if other else ('ffce8680' if side>0 else 'd698688d'))
			for k in 4: site.box(x,sill+h-.07-k*.075,front+.035,w-.05,.032,.016,trim)
			site.box(x,sill+h*.5,front+.045,.043,h,.056,frame)
			site.box(x,sill+h+.06,front+.074,w+.15,.065,.26,frame)
			site.box(x,sill-.06,front+.105,w+.12,.056,.31,cap)
			if item.level: continue
			# Small ceramic herb pots on the outside ledge.
			for i in mini(3,item.rect.size.x-1):
				var u := x-w*.5+.13+i*.215
				site.box(u,sill+.048,front+.162,.147,.15,.137,'a85e3c' if i%2 else trim)
				site.box(u,sill+.119,front+.162,.172,.039,.159,'e4b76e')
				for j in 3: site.box(u+(j-1)*.061,sill+.16+.044*(j%2),front+.156,.074,.088,.086,'527549' if j%2 else '87b955')
	if width>2.5: _lantern(site,width*.5-.26,front+.40,other)

# The battens follow the existing blueprints' 108 mm rise per tile course.
# Continuous sloping edges carry the eye from the eave up to the ridge.
static func _tile_trim(site,gable: bool,tile: int):
	var c = site.plan
	var size: Vector2i = c.lot.size
	var columns := size.y if gable else size.x
	var run := (size.x if gable else size.y)*.125
	var y: float = c.DECK+(c.level+1)*c.RISE+.16
	var along := Basis(Vector3.UP,PI*.5 if gable else 0.)
	var edge: String = ['8295a2','db9462','75818c'][tile]
	var coat: String = ['4b657c','ad583e','46495a'][tile]
	var pitch := .108/.25
	var length := run*sqrt(1.+pitch*pitch)
	for side in [-1,1]:
		var tilt := along*Basis(Vector3.RIGHT,side*atan(pitch))
		for i in columns:
			var x := (i+.5-columns*.5)*.25
			var p := along*Vector3(x,y+run*pitch*.5,side*run*.5)
			_slant(site,p,tilt,Vector3(.071,.041,length),edge if i%4 == 0 else coat)
		for s in [-1,1]:
			var p := along*Vector3(s*(columns*.125+.035),y+run*pitch*.5,side*run*.5)
			_slant(site,p,tilt,Vector3(.12,.096,length+.09),edge)
			_slant(site,p-Vector3.UP*.12,tilt,Vector3(.106,.16,length+.05),'513236')

static func _slant(site,p: Vector3,basis: Basis,size: Vector3,color: String):
	site.art.transforms.append(site.frame*Transform3D(basis*Basis.from_scale(size),p))
	site.art.colors.append(Color(color))

static func _lantern(site,x: float,z: float,other: bool):
	var glow := '80e9ff23' if other else 'ffb04416'
	var silk := '469bb8' if other else 'c74226'
	site.box(x,2.1,z-.18,.066,.065,.46,'473234')
	site.box(x,1.98,z,.027,.21,.027,'b58a56')
	for j in 9:
		var diameter := .37-.008*(j-4)*(j-4)
		site.box(x,1.46+j*.052,z,diameter,.053,diameter,glow if j in [2,3,4,5,6] else silk)
	for y in [1.406,1.929]: site.box(x,y,z,.215,.058,.215,'382936')
	for y in [1.56,1.77]: site.box(x,y,z,.379,.013,.379,'455479' if other else 'ab422c')
	site.box(x,1.34,z,.059,.095,.059,'d6a35e')
	site.box(x,1.247,z,.047,.132,.046,silk)

static func _shopfront(site,other: bool):
	var ink := '48263c' if other else '483629'
	var gold := 'b5def2' if other else 'e4b76e'
	var cloth := '194858' if other else '9f394c'
	var tube := '68fff114' if other else 'ffce7114'
	for x in [-2.12,.15,2.16]:
		_lantern(site,x,2.33,other)
		if x != .15:
			var p: Vector3 = site.frame*Vector3(x,1.66,2.51)
			site.art.glow(p.x,p.y,p.z,'67e1ff' if other else 'ffad50',1.22)
	# Lacquered fascia and the shop name suspended from the balcony rail.
	site.box(0,2.21,2.025,5.17,.165,.15,ink)
	site.box(0,2.313,2.035,5.22,.045,.224,'939697')
	for y in [2.16,2.27]: site.box(0,y,2.111,5.16,.021,.027,tube)
	for j in 19: site.box((j-9)*.26,2.117,2.036,.089,.073,.17,'bd8453')
	for x in [-1.77,-.23]: site.box(x,2.58,2.105,.058,.98,.06,ink)
	site.box(-1,2.47,2.17,2.34,.59,.117,gold)
	site.box(-1,2.47,2.235,2.27,.512,.032,'19485887' if other else '42634c87')
	for x in [-2.044,.044]: site.box(x,2.47,2.26,.073,.075,.02,'@'+gold)
	site.sign_text('雾 隐 茶 屋' if other else '枫 渡 茶 屋',Vector3(-1,2.47,2.266),.332,0)
	# Dyed strips shade the takeaway counter; the doorway has its own noren.
	site.box(1.24,2.04,2.026,2.31,.044,.052,'b99053')
	for i in 5:
		var x := .442+i*.40
		var h := .314+.028*(i%3)
		site.box(x,2.035-h*.5,2.04,.381,h,.022,cloth)
		site.box(x,2.08-h,2.056,.378,.026,.014,gold)
		_slant(site,Vector3(x,1.906,2.059),Basis(Vector3.BACK,PI*.25),Vector3(.102,.102,.018),gold)
	# Indigo counter skirt with a repeated rice-grain border.
	for i in 8:
		var x := .375+i*.25
		site.box(x,.62,1.986,.242,.459,.024,'254657' if i%2 else '2a5362')
		site.box(x,.448,2.002,.242,.024,.012,gold)
		_slant(site,Vector3(x,.516,2.003),Basis(Vector3.BACK,PI*.25),Vector3(.066,.066,.014),gold)
	# Tea tins, paper labels, dumplings, trays and handwritten price cards.
	site.box(1.25,.893,1.882,2.04,.067,.478,'71392c')
	site.box(1.25,.914,2.128,2.06,.025,.023,gold)
	for i in 4:
		var x := 1.38+.2*i
		var h := .223+.041*(i%3)
		site.box(x,.93+.5*h,1.87,.172,h,.186,['3c6555','9a432b','345369','6a4539'][i])
		site.box(x,.938+h,1.87,.184,.04,.196,'@'+gold)
		site.box(x,.93+.5*h,1.972,.093,.146,.018,'fff0bf')
		for j in 3: site.box(x,.89+.5*h+j*.041,1.984,.054-.01*j,.014,.009,ink)
	for j in 2:
		var x := .53+j*.46
		site.box(x,.953,1.875,.423,.05,.32,ink)
		for i in 3:
			var z := 1.777+i*.095
			site.box(x,.998,z,.394,.018,.017,gold)
			for k in 3: site.box(x-.125+.096*k,1.018,z,.089,.086,.088,['a3b65a','ffdbac','e48971'][k])
		site.box(x,.95,2.14,.266,.193,.028,'f7dfad')
		for k in 3: site.box(x,.986-k*.042,2.16,.17-k*.027,.022,.012,ink)
	# Sliding weather shutters folded back at each end of the serving hatch.
	for x in [.246,2.245]:
		site.box(x,1.356,1.737,.097,.87,.248,ink)
		for j in 3: site.box(x,1.356,1.663+j*.075,.112,.824,.058,'a25634')
		for y in [1.04,1.612]: site.box(x,y,1.738,.131,.048,.261,'@'+gold)
	site.box(1.24,1.77,1.741,2.076,.061,.196,ink)
	site.box(1.24,1.72,1.785,1.744,.042,.065,tube)
	# Projecting sign facing the southern approach.
	site.box(2.57,3.87,1.22,.629,.085,.102,ink)
	for x in [2.57,2.77]: site.box(x,3.729,1.22,.023,.228,.029,'@'+gold)
	site.box(2.67,3.131,1.22,.396,1.068,.115,gold)
	site.box(2.67,3.131,1.286,.354,1.012,.027,cloth)
	for j in 3: site.sign_text('甘味処'[j],Vector3(2.67,3.435-.307*j,1.312),.268,0)
	# The long approach up the east street sees the side wall first.
	site.box(2.54,2.218,-.52,.105,.38,1.77,gold)
	site.box(2.601,2.218,-.52,.034,.322,1.71,'254657')
	site.sign_text('手打ちそば',Vector3(2.632,2.218,-.52),.243,PI*.5)
