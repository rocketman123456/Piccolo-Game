extends RefCounted

const Blueprint = preload('res://blueprints.gd')
const Yard = preload('res://estate_yard.gd')
# The gaps between reaches are the clear spans. Both parapets sit over water.
const TOWN = preload('res://estate_plan.gd').TOWN
const REACHES = [Rect2(-124,16,11,8),Rect2(-109,16,29.5,8),
	Rect2(-70.5,16,39,8),Rect2(-26.5,16,10.5,8)]
const PADDIES = [Rect2(-122,29,9,5),Rect2(-109,29,10,5),
	Rect2(-122,36,9,5),Rect2(-109,36,10,5)]
const CHERRIES = [Rect2(-122,14.9,.8,.8),Rect2(-105,14.9,.8,.8),
	Rect2(-94,14.9,.8,.8),Rect2(-65,14.9,.8,.8),Rect2(-46,14.9,.8,.8),Rect2(-21,14.9,.8,.8),
	Rect2(-119,24.3,.8,.8),Rect2(-105,24.3,.8,.8),Rect2(-86,24.3,.8,.8),
	Rect2(-58,24.3,.8,.8),Rect2(-40,24.3,.8,.8),Rect2(-24,24.3,.8,.8)]
const SEATS = [Rect2(-119,15,2,.5),Rect2(-102,15,2,.5),Rect2(-91,15,2,.5),
	Rect2(-62,15,2,.5),Rect2(-43,15,2,.5),Rect2(-117,24.5,2,.5),
	Rect2(-103,24.5,2,.5),Rect2(-84,24.5,2,.5),Rect2(-56,24.5,2,.5),Rect2(-38,24.5,2,.5)]
const PEARS = [Rect2(-122,43,.6,.6),Rect2(-118,43,.6,.6),Rect2(-114,43,.6,.6),
	Rect2(-120,46,.6,.6),Rect2(-116,46,.6,.6),Rect2(-112,46,.6,.6),
	Rect2(-104,43,.6,.6),Rect2(-100,43,.6,.6),Rect2(-108,46,.6,.6),Rect2(-102,46,.6,.6)]
const PUMP = Rect2(-112.7,29,1.1,1.1)
const TOOLS = Rect2(-109,42,2.4,.7)
const CRATES = Rect2(-106,45,1.8,.7)
const BLOCKS = REACHES+CHERRIES+SEATS+PADDIES+PEARS+[PUMP,TOOLS,CRATES]
const SIGHTS = {
	'西堰木桥':Vector2(-112.25,20),'本町大桥':Vector2(-71.25,20),'樱见桥':Vector2(-30.75,20),
	'花筏长椅':Vector2(-90.35,14.25),'田头压水井':Vector2(-111,29.5),
	'分水口':Vector2(-110,35),'农具架':Vector2(-107.8,43.4),'梨园木箱':Vector2(-105,44.4)}
const NOTES = {
	'西堰木桥':'木板上有两道浅浅的车辙。清早，第一车秧苗就是从这座桥上推过去的。',
	'本町大桥':'桥头的铜牌刻着「昭和四十一年三月竣工」。今年三月，桥正好满三十岁。',
	'樱见桥':'花瓣顺流钻进桥底。放学时，孩子们会跑到另一边，等自己那一片先漂出来。',
	'花筏长椅':'提灯下压着一张冲洗店的取件单。背面写着「河边，拍完最后一张」。',
	'田头压水井':'压杆被磨得发亮。旁边那只搪瓷杯里留着半杯引水，给下一个人用。',
	'分水口':'木闸上划了两条线。水到上面那条，就该把水让给南边的田了。',
	'农具架':'一大一小两把锄头。小的那把缠着红胶带，木柄上歪歪扭扭写着「三年二班」。',
	'梨园木箱':'箱底还垫着去年的报纸。收梨的日子没到，先把裂开的木条一根根换好。'}

static func draw(world):
	world._street_surface(Rect2(TOWN.position.x,16,TOWN.size.x,8),.021,true)
	for z in [12,24]: world._street_surface(Rect2(TOWN.position.x,z,TOWN.size.x,4),.025,false)
	for reach in REACHES:
		_bank(world,reach)
	for i in 3:
		_bridge(world,REACHES[i].end.x,REACHES[i+1].position.x,['西堰木桥','本町大桥','樱见桥'][i],i)
	for bed in CHERRIES:
		var p = bed.get_center()
		world.tree(p.x,p.y,world.rng.randf_range(4.1,5.2),true)
		world.box(p.x,.057,p.y,.8,.092,.8,'71695d')
		world.box(p.x,.104,p.y,.68,.022,.68,'776048')
		for s in [-1,1]:
			world.box(p.x+s*.358,.128,p.y,.062,.062,.78,'b59879')
			world.box(p.x,.128,p.y+s*.358,.65,.062,.062,'a6886d')
			for k in 3: world.box(p.x+s*.26,.126,p.y+(k-1)*.168,.13,.031,.063,'4b5250')
		for i in 28:
			var x = p.x+world.rng.randf_range(-2,2)
			var z = p.y+world.rng.randf_range(-1.75,1.75)
			world.patch(x,.031,z,.074,.04,['e99aa0','ffd3cc','ffebe0'])
	var seat = Blueprint.new()
	seat.pave(seat.BOARD,8,2,2)
	seat.put(seat.BENCH,0,0)
	seat.put(seat.LANTERN,6,0,1)
	seat.renderer.height_offset = .055-seat.DECK
	for area in SEATS: seat.install(world,area.position)
	world.box(-89.47,.062,15.25,.32,.01,.17,'f8dfbb')
	world.box(-89.58,.069,15.25,.035,.005,.17,'ab453f')
	world.finish()
	_fields(world)

static func _bank(a,reach: Rect2):
	# Reserve a quarter metre at each bridge for the supporting rail course.
	var left = reach.position.x+(.25 if reach.position.x > TOWN.position.x else 0.0)
	var right = reach.end.x-(.25 if reach.end.x < -16 else 0.0)
	var n = ceili((right-left)/.65)
	var step = (right-left)/n
	for side in [-1,1]:
		var z = 20+side*3.84
		a.box((left+right)*.5,.046,z,right-left,.089,.3,'515967')
		_life_ring(a,left+(right-left)*(.28 if side < 0 else .72),z)
		for i in n:
			var x = left+(i+.5)*step
			a.box(x,.103,z,step-.015,.103,.32,a.pick(['afa99b','8d9088','9e9b90']))
			if i%8 == 3:
				a.box(x,.063,z-side*.33,.47,.16,.41,'63746a')
				for j in 5:
					var h = .31+.17*sin(i+j*1.46)
					a.box(x-.14+j*.07,h*.5,z-side*(.52+.06*(j%2)),.045,h,.063,'8ea648')
					if j%2: a.box(x-.14+j*.07,h,z-side*.58,.065,.14,.067,'a3653d')
			if i%5 == 1:
				a.box(x,.03,z-side*.32,.42,.01,.058,'a8c7bd')

# The rescue stands sit on the coping, outside the promenade.
static func _life_ring(a,x,z):
	a.box(x,.711,z,.087,1.12,.087,'3d555e')
	a.box(x,.238,z,.216,.17,.235,'85827a')
	a.box(x,.82,z,.68,.67,.062,'455f66')
	a.box(x,1.214,z,.79,.077,.281,'983e2f')
	a.box(x,1.16,z,.64,.042,.219,'ffebba32')
	var center = Vector3(x,.814,z+(.083 if z > 20 else -.083))
	var p = center+Vector3.RIGHT*.246
	for i in 16:
		var angle = (i+1)*TAU/16
		var q = center+Vector3(cos(angle),sin(angle),0)*.246
		Yard._beam(a,p,q,.089,'fff1cf' if i%4 == 0 else 'e3532c')
		p = q

static func _bridge(a,left: float,right: float,title: String,kind: int):
	var deck = Blueprint.new()
	var cells = roundi((right-left)/deck.CELL)+2
	deck.configure_lot(deck.ORIGIN,Vector2i(cells,32))
	deck.pave(deck.BOARD,cells,32,0)
	for x in [0,cells-1]:
		for z in range(0,32,4): deck.put(deck.FENCE,x,z,0 if kind == 0 else 1,1)
	deck.renderer.height_offset = (.055 if kind == 1 else .07)-deck.DECK
	deck.install(a,Vector2(left-deck.CELL,16))
	if kind == 1:
		a._street_surface(Rect2(left,16,right-left,8),.07,false)
		for x in [left+.28,right-.28]: a.box(x,.073,20,.09,.006,8,'e6d5ae')
		for z in [16.24,23.76]:
			a.box((left+right)*.5,.079,z,right-left,.012,.123,'@50565c')
			for s in [-1,1]: a.box((left+right)*.5,.088,z+s*.046,right-left,.009,.024,'@a9aba2')
	elif kind == 0:
		for s in [-1,1]:
			for j in 16:
				a.box((left+right)*.5+s*.579,.074,16.25+j*.5,.087,.007,.441,'936244' if j%3 else 'af805a')
	for x in [left-.125,right+.125]:
		for z in [16.13,23.87]:
			a.box(x,.57,z,.25,1.08,.25,'555667' if kind == 1 else '633e36')
			a.box(x,1.12,z,.25,.08,.26,'@b28a4c')
			a.box(x,1.29,z,.2,.265,.2,'ffd78c16')
			a.box(x,1.45,z,.25,.064,.25,'363848')
			a.box(x,1.508,z,.161,.056,.161,'857055')
			for dx in [-.101,.101]:
				for dz in [-.101,.101]: a.box(x+dx,1.29,z+dz,.022,.271,.022,'644738')
			a.box(x,.226,z,.284,.284,.284,'4f4c4c')
			a.box(x,.987,z,.257,.042,.257,'@c39861')
			if (x < left) == (z < 20): a.glow(x,1.28,z,'ffc478',2.15)
		if kind == 1:
			a.box(x,.61,16.268,.203,.42,.021,'@a87c46')
			for i in 5: a.box(x,.75-i*.067,16.282,.134,.019,.009,'584436')
		var face = -1 if x < left else 1
		a.box(x,.57,20,.226,.42,1.54,'464448')
		for y in [.366,.776]: a.box(x,y,20,.236,.031,1.57,'@b88c53')
		for z in [19.32,20.68]: a.box(x,.57,z,.244,.061,.061,'@deb475')
		a.sign_text(title,Vector3(x-face*.119,.58,20),.235,-face*PI*.5)

static func _fields(a):
	# The cross-shaped headland links the west bridge to all four sluices.
	a.path(-111,38,3.6,20)
	a.path(-117.5,35,9.4,1.64)
	a.path(-104,35,10.4,1.64)
	for field in PADDIES:
		a._street_surface(field,.034,true)
		var center = field.get_center()
		for s in [-1,1]:
			a.box(center.x,.025,center.y+s*field.size.y*.5,field.size.x+.32,.085,.32,'938348')
			a.box(center.x+s*field.size.x*.5,.025,center.y,.32,.085,field.size.y-.32,'849644')
		var gate_x = field.end.x-.36 if center.x < -111 else field.position.x+.36
		var gate_z = field.end.y-.19 if center.y < 35 else field.position.y+.19
		a.box(gate_x,.174,gate_z,.62,.34,.095,'795038')
		for dx in [-.26,.26]: a.box(gate_x+dx,.25,gate_z,.09,.5,.15,'57483b')
		for y in [.22,.3]: a.box(gate_x,y,gate_z,.22,.017,.104,'edcb8a')
		a.box(gate_x,.503,gate_z,.663,.068,.159,'614939')
		a.box(gate_x,.491,gate_z,.043,.333,.047,'acaba0')
		a.box(gate_x,.647,gate_z,.311,.045,.057,'933b2d')
		a.box(gate_x+.131,.708,gate_z,.055,.101,.056,'bd7c45')
		for col in roundi(field.size.x*2):
			var x = field.position.x+.25+col*.5
			for row in roundi(field.size.y*2)-2:
				var z = field.position.y+.75+row*.5
				var h = .18+.045*sin(col*.84+row*.4)
				a.box(x,h*.5,z,.054,h,.056,'648b38')
				a.box(x+.048,h*.8,z,.042,h*.76,.043,'a6c94a')
				a.box(x-.048,h*.65,z+.022,.044,h*.59,.047,'86ad34')
		a.finish()
	for tree in PEARS:
		var p = tree.get_center()
		a.tree(p.x,p.y,a.rng.randf_range(3.15,3.85),false)
		a.box(p.x+.2,.69,p.y,.077,1.42,.076,'97714a')
		for y in [.62,1.05]: a.box(p.x+.08,y,p.y,.35,.065,.16,'d4b976')
		a.wildflowers(p.x-.38,p.y+.29)
	_farm_tools(a)

static func _farm_tools(a):
	var well = PUMP.get_center()
	a.box(well.x,.084,well.y,1.1,.14,1.1,'95988c')
	a.box(well.x,.48,well.y,.22,.68,.22,'@37736b')
	for y in [.21,.78,.98]: a.box(well.x,y,well.y,.31,.08,.3,'@295054')
	a.box(well.x,.88,well.y,.14,.2,.14,'@61837a')
	a.box(well.x+.18,.73,well.y,.47,.096,.11,'@4b8073')
	a.box(well.x+.39,.65,well.y,.09,.16,.11,'@326464')
	a.box(well.x-.19,1.05,well.y,.59,.064,.09,'@393f44')
	a.box(well.x-.43,1.05,well.y,.21,.086,.108,'a06e44')
	a.box(well.x+.39,.22,well.y,.15,.14,.15,'f2ecdb')
	a.box(well.x+.39,.295,well.y,.12,.014,.12,'6596a7')
	a.box(well.x+.48,.231,well.y,.064,.068,.035,'e6e2c9')
	a.box(well.x,1.04,well.y,.087,.091,.17,'@b2a379')
	a.box(well.x,.159,well.y+.37,.79,.019,.215,'@44484b')
	for j in 10: a.box(well.x-.36+j*.08,.174,well.y+.37,.035,.017,.205,'@848884')
	var rack = TOOLS.get_center()
	for dx in [-1.1,1.1]: a.box(rack.x+dx,.59,rack.y,.12,1.18,.14,'754b37')
	for y in [.28,.82]: a.box(rack.x,y,rack.y,2.36,.1,.08,'a57147')
	for i in 3:
		var x = rack.x-.72+i*.7
		var h = 1.04 if i == 1 else 1.45
		a.box(x,h*.5,rack.y+.09,.064,h,.067,'d9ae70')
		if i == 1: a.box(x,.93,rack.y+.09,.075,.16,.076,'bc4736')
		a.box(x,.19,rack.y+.09,.42,.09,.1,'@53596a')
		if i == 2:
			for k in 6: a.box(x-.185+k*.074,.11,rack.y+.09,.031,.18,.043,'@393c46')
		else: a.box(x,.11,rack.y+.14,.29,.17,.063,'@84858a')
	var stack = CRATES.get_center()
	for i in 3:
		# Two crates on the ground, one nested above the left stack.
		var x = stack.x+(.44 if i == 1 else -.44)
		var y = .46 if i == 2 else 0.0
		a.box(x,y+.04,stack.y,.84,.08,.68,'865735')
		a.box(x,y+.089,stack.y,.69,.018,.5,'ddd0aa')
		for s in [-1,1]:
			a.box(x+s*.39,y+.25,stack.y,.06,.42,.57,'ab7343')
			for j in 3: a.box(x,y+.135+j*.136,stack.y+s*.31,.84,.11,.06,'d09b5a')
		a.box(x,y+.27,stack.y-.345,.32,.11,.015,'eee3c7')
