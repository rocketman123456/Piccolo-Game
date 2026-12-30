extends RefCounted

const Yard = preload('res://estate_yard.gd')
const Plan = preload('res://estate_plan.gd')
const SPORT = Plan.CENTERS[2]+Vector2(-34,11)
const WATER = Plan.CENTERS[3]+Vector2(-35,-34)
const FESTIVAL = Plan.CENTERS[4]+Vector2(-33,-34)
const LOCAL_POND = Rect2(18.4,26.5,9.2,5)
const LOCAL_BRIDGE = Rect2(22,26.5,2,5)
const POND = Rect2(LOCAL_POND.position+WATER,LOCAL_POND.size)
const BRIDGE = Rect2(LOCAL_BRIDGE.position+WATER,LOCAL_BRIDGE.size)
const LOCAL_BLOCKS = [
	Rect2(18.18,-17.97,7.42,.21), Rect2(21.56,-17.76,.66,.56),
	Rect2(26.14,-17.56,.32,.32), Rect2(27.34,-16.97,2.92,1.81),
	Rect2(31.24,-17.56,.32,.32), Rect2(36.41,-17.48,3.19,.43),
	Rect2(40.28,-16.83,1.1,2.28), Rect2(42.16,-17.56,.32,.32),
	Rect2(43.1,-17.65,2.34,2.69), Rect2(46.17,-17.65,2.34,2.69),
	Rect2(49.24,-17.65,2.34,2.69),
	# Each bank includes its bridge rail. The deck itself remains walkable.
	Rect2(LOCAL_POND.position.x,26.5,LOCAL_BRIDGE.position.x-LOCAL_POND.position.x+.14,5),
	Rect2(LOCAL_BRIDGE.end.x-.14,26.5,LOCAL_POND.end.x-LOCAL_BRIDGE.end.x+.14,5),
	Rect2(28.48,26.79,2.14,.8), Rect2(28.14,26.74,.24,.24),
	Rect2(30.72,26.74,.24,.24), Rect2(28.14,29.12,.24,.24),
	Rect2(30.72,29.12,.24,.24), Rect2(29.08,28.12,.94,.67),
	Rect2(29.3,30.86,2.14,.8), Rect2(27.99,31.29,.32,.32),
	Rect2(36.62,26.39,2.76,1.92), Rect2(41.12,26.39,2.76,1.92),
	Rect2(45.62,26.39,2.76,1.92), Rect2(49.44,26.85,2.12,2.12),
	Rect2(37.24,30.91,.32,.32), Rect2(49.97,30.91,.32,.32)]
const LOCAL_SIGHTS = {
	'团地篮球场':Vector2(21.89,-17.18), '露天乒乓台':Vector2(28.8,-15.14),
	'高低单杠':Vector2(38,-17.03), '双杠':Vector2(40.83,-14.53),
	'番茄架':Vector2(44.27,-14.94), '邻里菜圃':Vector2(47.34,-14.94),
	'黄瓜藤':Vector2(50.41,-14.94), '锦鲤桥':Vector2(23,29),
	'睡莲池':Vector2(20,31.53), '藤棚茶座':Vector2(29.55,28.82),
	'池畔长椅':Vector2(30.37,31.68), '章鱼烧摊':Vector2(38,28.33),
	'刨冰摊':Vector2(42.5,28.33), '水气球摊':Vector2(47,28.33),
	'夏祭太鼓':Vector2(50.5,29)}
const NOTES = {
	'团地篮球场':'篮板角落记着昨天的比分：一号楼 18，二号楼 19。旁边补了一句「明天再来」。',
	'露天乒乓台':'球拍一红一黑。网柱上系着一根细绳，另一头拴着记分牌。',
	'高低单杠':'矮杠下留着两枚小鞋印。刚够到横杆，就已经是春天的一件大事了。',
	'双杠':'两根横杆磨得发亮。每天清晨，老人们都在这里等收音机里的体操音乐。',
	'番茄架':'旧布条把枝蔓轻轻系在竹竿上。最红的那颗留给今天浇水的人。',
	'邻里菜圃':'值日牌写着「一号楼浇水，二号楼拔草，别院照看稻草人」。',
	'黄瓜藤':'一朵黄花从架子边探了出来。旁边的纸条上写着凉拌黄瓜的做法。',
	'锦鲤桥':'桥下有条红白相间的锦鲤。团地的孩子叫它「草莓大福」。',
	'睡莲池':'石缝里插着小木牌：「请不要把面包屑撒进池里。」',
	'藤棚茶座':'桌上有两杯麦茶。茶壶底下压着纸条：「去接孙女，马上回来。」',
	'池畔长椅':'从这里能看到桥的两头。有人在椅背刻了两条并排的小鱼。',
	'章鱼烧摊':'铁板上排着一颗颗章鱼烧。摊主说，第一次翻面最考验耐心。',
	'刨冰摊':'草莓、柠檬、蓝色夏威夷。三瓶糖浆下面，还藏着一小罐炼乳。',
	'水气球摊':'用纸绳钓起水气球，得赶在纸湿透之前。红白条纹的那只最沉。',
	'夏祭太鼓':'鼓架上放着两根鼓槌。练习曲谱只写了四个字：「咚、咚、咔、咚」。'}

static var BLOCKS = []
static var SIGHTS = {}

static func _offset(p: Vector2) -> Vector2:
	return SPORT if p.y < 0 else (WATER if p.x < 35 else FESTIVAL)

static func _static_init():
	for rect in LOCAL_BLOCKS: BLOCKS.append(Rect2(rect.position+_offset(rect.position),rect.size))
	for label in LOCAL_SIGHTS: SIGHTS[label] = LOCAL_SIGHTS[label]+_offset(LOCAL_SIGHTS[label])

static func draw(a):
	var start = a.transforms.size()
	var child = a.get_child_count()
	_half_court(a,21.89,-16)
	_ping_pong(a,28.8,-16.065)
	_exercise(a)
	for i in 3:
		Yard._lamp(a,[26.3,31.4,42.32][i],-17.4,'0'+str(i+5))
		_garden(a,44.27+i*3.07,-16.305,i)
	Yard.place(a,start,child,SPORT)
	a.finish()
	start = a.transforms.size()
	child = a.get_child_count()
	_pond(a)
	_tea_house(a,29.55,28.05)
	Yard._bench(a,30.37,31.26)
	Yard._lamp(a,28.15,31.45,'08')
	Yard.place(a,start,child,WATER)
	a.finish()
	start = a.transforms.size()
	child = a.get_child_count()
	for i in 3: _booth(a,38+i*4.5,27.35,i)
	_drum(a,50.5,27.91)
	_festival_lights(a)
	Yard.place(a,start,child,FESTIVAL)

static func _half_court(a,x,z):
	a.box(x,.031,z,7.72,.012,3.98,'48877e')
	a.box(x,.039,z-.6,2.31,.008,2.39,'b9664b')
	for side in [-1,1]:
		a.box(x+side*3.61,.046,z,.047,.009,3.6,'fff2cf')
		a.box(x,.047,z+side*1.79,7.25,.009,.047,'fff2cf')
		a.box(x+side*1.15,.046,z-.6,.045,.009,2.38,'fff2cf')
	a.box(x,.046,z+.59,2.34,.009,.045,'fff2cf')
	for i in 32:
		var angle = (i+.5)*PI/32
		var p = Vector3(x,.053,z-1.75)+Vector3(cos(angle),0,sin(angle))*3.18
		var tangent = Vector3(-sin(angle),0,cos(angle))*.157
		Yard._beam(a,p-tangent,p+tangent,.009,'fff2cf',.046)
		if i%2==0:
			p = Vector3(x,.052,z+.59)+Vector3(cos(angle*2),0,sin(angle*2))*.73
			tangent = Vector3(-sin(angle*2),0,cos(angle*2))*.146
			Yard._beam(a,p-tangent,p+tangent,.008,'fff2cf',.04)
	# Backstop mesh behind the hoop.
	for i in 49:
		var post = i%12==0
		a.box(x+(i-24)*.153,.987,z-1.86,.071 if post else .012,1.94,.073 if post else .013,'@395963')
	for i in 13: a.box(x,.138+i*.149,z-1.85,7.4,.013,.013,'@557b77')
	# Floodlight brackets and the neighbourhood's manual flip scoreboard.
	for side in [-1,1]:
		var u = x+side*3.672
		a.box(u,2.363,z-1.86,.089,1.045,.094,'@395963')
		a.box(u,2.857,z-1.735,.136,.102,.337,'@456672')
		a.box(u,2.869,z-1.554,.75,.329,.177,'@344551')
		for i in 4: a.box(u+(i-1.5)*.172,2.861,z-1.457,.149,.221,.041,'d4f7ff1c')
	var board = x-2.078
	a.box(board,1.38,z-1.811,1.766,.885,.077,'253e49')
	a.box(board,1.858,z-1.77,1.829,.079,.209,'47777c')
	for side in [-1,1]:
		var u = board+side*.417
		a.box(u,1.281,z-1.759,.746,.491,.049,'224361' if side<0 else '933e33')
		a.sign_text('1号棟' if side<0 else '3号棟',Vector3(u,1.684,z-1.752),.175)
		a.sign_text('18' if side<0 else '19',Vector3(u,1.279,z-1.724),.354)
		for dx in [-.267,.267]: a.box(u+dx,1.528,z-1.717,.035,.104,.037,'cebc8a')
	a.glow(x-3.672,2.782,z-1.379,'cfe8ff',2.51)
	a.box(x,.193,z-1.51,.63,.31,.553,'828482')
	a.box(x,1.49,z-1.51,.146,2.84,.163,'@33526a')
	a.box(x,2.72,z-1.31,.13,.128,.521,'@33526a')
	a.box(x,2.875,z-1.03,1.66,.987,.082,'e6eadc')
	for side in [-1,1]:
		a.box(x+side*.287,2.8,z-.983,.043,.44,.013,'d74f32')
		a.box(x,2.8+side*.218,z-.982,.602,.043,.014,'d74f32')
	a.box(x,2.582,z-.924,.17,.063,.16,'@cc432f')
	var center = Vector3(x,2.58,z-.634)
	for i in 12:
		var radial = Vector3.RIGHT.rotated(Vector3.UP,i*TAU/12)
		var next = radial.rotated(Vector3.UP,TAU/12)
		Yard._beam(a,center+radial*.235,center+next*.235,.037,'@db5030')
		Yard._beam(a,center+radial*.222,center+next*.147+Vector3.DOWN*.354,.012,'f8ecd8')
		Yard._beam(a,center+next*.222,center+radial*.147+Vector3.DOWN*.354,.012,'f8ecd8')

static func _ping_pong(a,x,z):
	a.box(x,.782,z,2.74,.065,1.525,'245985')
	a.box(x,.82,z,2.73,.008,.024,'eff1d8')
	for side in [-1,1]:
		a.box(x+side*1.35,.819,z,.034,.008,1.52,'eef6da')
		a.box(x,.82,z+side*.74,2.73,.008,.033,'eef6da')
		a.box(x+side*.867,.401,z,.203,.747,1.16,'879398')
		a.box(x+side*.867,.094,z,.383,.134,1.26,'6d7479')
		a.box(x,.866,z+side*.809,.039,.25,.047,'@334356')
		a.box(x+side*.859,.834,z+side*.38,.168,.022,.161,'bd3e38' if side>0 else '302e3a')
		a.box(x+side,.834,z+side*.38,.143,.025,.045,'d7b78c')
	for i in 6: a.box(x,.836+i*.026,z,.014,.011,1.63,'34475a')
	for i in 31: a.box(x,.9,z+(i-15)*.053,.012,.16,.012,'405466')
	a.box(x,.987,z,.02,.019,1.67,'f7f7df')
	a.box(x+.72,.845,z+.52,.043,.043,.043,'ffefbc')
	a.box(x,.672,z+.809,.019,.309,.019,'@a9b7ab')
	a.box(x,.56,z+.824,.385,.211,.038,'2b3b53')
	a.sign_text('08  06',Vector3(x,.56,z+.85),.095)

static func _exercise(a):
	a.box(39,.033,-16,5.55,.015,3.94,'bc865b')
	for i in 3:
		var x = 36.55+1.45*i
		var h = 1.39 if not i else 2.12
		a.box(x,.12,-17.27,.253,.173,.32,'88837c')
		a.box(x,h*.5,-17.27,.093,h,.095,'@287a8a')
		a.box(x,h,-17.27,.124,.09,.124,'@ebac40')
		if i<2: a.box(x+.725,h-.115,-17.27,1.45,.059,.064,'@cac7b5')
	for side in [-1,1]:
		var u = 40.83+side*.345
		a.box(u,1.15,-15.69,.082,.074,2.2,'@dfaf5d')
		for dz in [-.802,.802]:
			a.box(u,.596,-15.69+dz,.079,1.11,.084,'@30797b')
			a.box(u,.134,-15.69+dz,.195,.184,.21,'83837f')
			a.box(u,1.13,-15.69+dz,.1,.096,.112,'@b85e3f')

static func _garden(a,x,z,kind):
	a.box(x,.123,z,2.21,.19,2.53,'7c503a')
	for side in [-1,1]:
		a.box(x+side*1.105,.16,z,.1,.264,2.65,'956747')
		a.box(x,.16,z+side*1.276,2.23,.242,.093,'ba8453')
	for row in 3:
		var v = z+(row-1)*.774
		a.box(x,.247,v,2.04,.114,.61,'98603f' if row%2 else 'ad764f')
		if kind!=1:
			for dx in [-.91,.91]: a.box(x+dx,.865,v-.115,.052,1.29,.056,'b79154')
			for y in [.81,1.4]: a.box(x,y,v-.115,1.87,.039,.044,'d5b274')
		for i in 4:
			var u = x+(i-1.5)*.471
			if kind==1:
				a.box(u,.379,v,.418,.167,.407,'689448')
				a.box(u,.493,v,.302,.164,.333,'95b855')
				a.box(u+.028,.567,v,.198,.093,.214,'bfd177')
			else:
				var h = 1.11+.159*sin(i*4+row)
				a.box(u,h*.5+.142,v,.039,h-.25,.035,'447141')
				a.box(u,.813,v-.058,.067,.034,.157,'d5a377')
				for j in 3:
					var dx = .095 if j%2 else -.095
					a.box(u+dx,h-.24*j,v,.204,.079,.163,'7eb34e' if j==0 else '477e45')
					a.box(u+dx,h-.118-.24*j,v+.08,.136 if kind==0 else .087,.139 if kind==0 else .239,.126,'dc5437' if kind==0 else '36653d')
				if kind==2: a.box(u+.053,h+.023,v+.072,.083,.063,.105,'ffd253')
	a.box(x,.49,z+1.249,.069,.726,.079,'714936')
	a.box(x,.796,z+1.265,.86,.268,.052,'564338')
	a.sign_text(['トマト','当番表','キュウリ'][kind],Vector3(x,.8,z+1.301),.156)
	if kind==1:
		a.box(x,1,z-.704,.088,1.77,.076,'835837')
		a.box(x,1.21,z-.704,1.35,.194,.2,'4f829e')
		a.box(x,1.114,z-.704,.43,.564,.21,'4f829e')
		a.box(x,1.552,z-.704,.348,.368,.318,'f3d2a2')
		for dx in [-.075,.075]: a.box(x+dx,1.564,z-.54,.033,.05,.025,'54393d')
		a.box(x,1.361,z-.704,.5,.085,.26,'b94336')
		a.box(x,1.764,z-.704,.725,.074,.539,'dcb163')
		a.box(x,1.866,z-.704,.386,.159,.34,'be864c')

static func _pond(a):
	a._street_surface(LOCAL_POND,.039,true)
	for side in [-1,1]:
		for i in 10:
			var u = 23+side*(1.18+.36*i)
			for v in [26.65,31.35]:
				a.box(u,.101,v,.354,.171+.044*cos(i*5.3),.298,'828679' if i%3 else '606e6b')
		for i in 12:
			var v = 26.984+i*.367
			a.box(23+side*4.445,.106,v,.305,.19+.044*sin(i*3.67),.361,'767665' if i%2 else '8d9382')
			if i%3==1:
				for j in 4:
					var u = 23+side*(4.19-.066*j)
					var h = .496+.09*cos(i+j*2.36)
					a.box(u,h*.5,v+j*.068,.037,h,.037,'7b9c4a')
					a.box(u,h,v+j*.068,.053,.168,.056,'935439')
		for i in 6:
			var u = 23+side*(3.021+.42*cos(i*4.52))
			var v = 29+1.52*sin(i*2.21)
			var h = .054+i*.002
			a.box(u,h,v,.446,.014,.262,'548954')
			a.box(u,h+.004,v,.3,.014,.396,'659c56')
			if i%2==0:
				a.box(u,h+.049,v,.206,.074,.102,'f799b4')
				a.box(u,h+.063,v,.108,.088,.209,'ffc4cb')
				a.box(u,h+.117,v,.071,.041,.073,'ffdf69')
		for i in 3:
			var u = 23+side*(1.5+i*.312)
			var v = 27.484+i*1.036+side*.29
			# The spine curves into a forked tail; alternate the white and vermilion saddles.
			var bend = .028 if i%2 else -.028
			var pearl = 'efd6a6' if i!=1 else 'd8793e'
			a.box(u,.052,v,.346,.018,.116,pearl)
			a.box(u+side*.046,.055,v,.182,.021,.152,pearl)
			a.box(u+side*.163,.055,v,.079,.018,.085,'f5d9ad')
			a.box(u+side*.111,.067,v,.084,.009,.11,'c84b2b')
			a.box(u-side*.026,.068,v+bend,.106,.01,.074,'e26a36' if i!=1 else 'f6e2c1')
			a.box(u-side*.172,.054,v+bend,.115,.014,.064,'c44b28')
			for fin in [-1,1]:
				a.box(u+side*.148,.067,v+fin*.048,.023,.009,.017,'392936')
				a.box(u+side*.016,.051,v+fin*.09,.064,.012,.046,'d8ae81')
				a.box(u-side*.244,.055,v+bend*2+fin*.029,.094,.011,.038,pearl)
				a.box(u-side*.284,.055,v+bend*2+fin*.051,.05,.01,.026,'db7840')
		# Rail posts fall within the collision lip on both banks.
		var rail = 23+side*.954
		for i in 6:
			var v = 26.59+i*.964
			a.box(rail,.474,v,.124,.874,.127,'a2382c')
			a.box(rail,.928,v,.165,.082,.168,'404852')
			a.box(rail,.969,v,.094,.053,.097,'d99b49')
		for y in [.397,.792]: a.box(rail,y,29,.104,.086,5,'da5331')
		for v in [26.59,31.41]:
			a.box(rail,1.022,v,.243,.067,.232,'354453')
			a.box(rail,1.169,v,.192,.246,.189,'ffe5a615')
			for dx in [-.097,.097]:
				for dz in [-.097,.097]: a.box(rail+dx,1.174,v+dz,.021,.249,.021,'56413b')
			a.box(rail,1.321,v,.305,.061,.301,'354453')
			a.box(rail,1.369,v,.181,.054,.183,'4f6267')
			a.box(rail,1.426,v,.082,.066,.081,'dbac64')
			if (v>29) == (side>0): a.glow(rail,1.174,v,'ffdca1',1.58)
		for i in 10:
			var v = 26.831+i*.482
			a.box(rail,.598,v,.05,.396,.053,'953829')
			a.box(rail,.599,v,.066,.081,.067,'e2a649')
	for i in 25: a.box(23,.049,26.6+i*.2,2,.04,.192,'ac694c' if i%3 else 'ca835a')
	a.box(20,.41,31.35,.077,.663,.081,'774b38')
	a.box(20,.677,31.35,.873,.246,.077,'375952')
	a.sign_text('エサ禁止',Vector3(20,.677,31.4),.144)

static func _tea_house(a,x,z):
	Yard._bench(a,x,z-.86)
	for side in [-1,1]:
		for dz in [-1.19,1.19]:
			a.box(x+side*1.29,1.282,z+dz,.143,2.5,.142,'75503c')
			a.box(x+side*1.29,.18,z+dz,.22,.305,.227,'828380')
		a.box(x,2.489,z+side*1.19,3.31,.144,.161,'8b5440')
	for i in 12:
		var u = x-1.54+i*.28
		a.box(u,2.621,z,.106,.148,3.064,'99714d')
		for j in 5:
			var v = z+(j-2)*.594+.068*sin(i*5+j)
			a.box(u,2.704+.036*cos(i+j),v,.319,.146,.513,'538047' if (i+j)%2 else '769b52')
			if (i+j)%3==0:
				for k in 3: a.box(u,2.492-k*.136,v,.187-k*.043,.169,.181-k*.041,'ac88c9' if k else '7868ac')
	a.box(x,.321,z+.402,.189,.592,.187,'644a41')
	a.box(x,.644,z+.402,.916,.087,.623,'a66c4c')
	a.box(x,.831,z+.402,.212,.298,.189,'658587')
	a.box(x,.986,z+.402,.167,.047,.147,'8bb1a3')
	a.box(x,1.027,z+.402,.065,.052,.064,'415662')
	Yard._beam(a,Vector3(x-.087,.799,z+.402),Vector3(x-.203,.944,z+.402),.059,'658587')
	a.box(x+.157,.852,z+.402,.152,.038,.035,'46646a')
	a.box(x+.218,.79,z+.402,.036,.141,.035,'46646a')
	a.box(x+.157,.736,z+.402,.152,.038,.035,'46646a')
	a.box(x-.069,.693,z+.477,.316,.01,.237,'fdf1c9')
	for i in 3: a.box(x-.161,.7,z+.51+i*.028,.091,.005,.009,'626877')
	for dx in [-.269,.269]:
		a.box(x+dx,.752,z+.534,.102,.128,.102,'ece3bc')
		a.box(x+dx,.819,z+.534,.082,.009,.083,'7b4d2c')
	_lantern(a,x,2.266,z,true)
	a.glow(x,2.034,z,'ffdc9c',1.76)

static func _booth(a,x,z,kind):
	var dye = ['bd4936','286786','2e7366'][kind]
	for side in [-1,1]:
		for dz in [-.81,.81]: a.box(x+side*1.262,1.13,z+dz,.099,2.21,.093,'865639')
		a.box(x+side*1.27,2.228,z,.1,.108,2.043,'774d37')
	a.box(x,1.109,z-.832,2.603,2.119,.053,'deb283')
	# Lit stock shelves behind the counter; the last stall carries spare reels.
	a.box(x,1.325,z-.764,2.343,1.063,.068,'734532')
	for row in 2:
		var y = .861+row*.469
		a.box(x,y,z-.617,2.358,.069,.339,'b07043')
		for i in 7:
			var u = x+(i-3)*.307
			var tint = ['ce5542','ecbe60','56958e','f8e3b6'][(i+kind+row)%4]
			if kind==2:
				a.box(u,y+.18,z-.616,.166,.239,.166,tint)
				for dy in [.067,.297]: a.box(u,y+dy,z-.616,.211,.04,.209,'f9d89d')
			else:
				a.box(u,y+.163,z-.611,.169,.263,.148,tint)
				a.box(u,y+.153,z-.531,.156,.099,.024,'ffebca')
				a.box(u,y+.318,z-.611,.098,.06,.087,'425663')
	a.box(x,1.873,z-.624,2.381,.092,.336,'835333')
	a.box(x,1.817,z-.508,2.074,.045,.084,'fff2ba18')
	for i in 11:
		var u = x+(i-5)*.266
		var fabric = dye if i%2==0 else 'fff2d6'
		for side in [-1,1]: _awning(a,u,z,side,fabric)
		a.box(u,2.107,z+1.045,.259,.287,.042,fabric)
	a.box(x,2.194,z+1.083,1.866,.425,.062,dye)
	a.sign_text(['たこ焼き','かき氷','ヨーヨー釣り'][kind],Vector3(x,2.2,z+1.125),.258)
	a.box(x,.456,z+.564,2.648,.829,.635,dye)
	a.box(x,.876,z+.572,2.726,.097,.746,'ce9964')
	a.box(x,.792,z+.907,2.656,.042,.039,'ffd79242')
	a.box(x+.788,.522,z+.898,.805,.398,.05,'43323c')
	a.sign_text(['¥300','¥200','¥100'][kind],Vector3(x+.788,.522,z+.931),.215)
	for i in 3:
		var u = x-1.064+i*.252
		a.box(u,.596,z+.902,.185,.313,.044,'fae8af')
		for j in 3: a.box(u,.68-j*.078,z+.931,.081,.039,.015,dye)
	for i in 11: a.box(x+(i-5)*.229,.235,z+.891,.136,.066,.017,'f5ddb3')
	for dx in [-1.125,1.125]: _lantern(a,x+dx,1.796,z+.966,kind==1)
	a.glow(x,1.702,z+.703,'ffbb75' if kind!=1 else 'bcedff',1.961)
	if kind==0:
		a.box(x-.259,.997,z+.544,1.624,.151,.606,'@34303a')
		for i in 9:
			for j in 3:
				var u = x-.914+i*.16
				var v = z+.341+j*.192
				a.box(u,1.111,v,.132,.103,.135,'d68b42' if (i+j)%3 else 'aa5b27')
				a.box(u,1.164,v,.066,.022,.086,'f2bc73')
		for i in 2:
			a.box(x+.76+i*.231,1.079,z+.608,.15,.315,.141,'ab4332' if i else 'f6deb3')
			a.box(x+.76+i*.231,1.269,z+.608,.048,.092,.048,'d62927')
	elif kind==1:
		a.box(x-.582,1.022,z+.583,.709,.164,.525,'4376a2')
		for dx in [-.269,.269]: a.box(x-.582+dx,1.349,z+.592,.062,.603,.073,'3b6386')
		a.box(x-.582,1.619,z+.592,.711,.151,.476,'5386ae')
		a.box(x-.582,1.434,z+.592,.301,.214,.302,'bdeff568')
		a.box(x-.582,1.168,z+.592,.302,.126,.273,'fcf1d7')
		for i in 3:
			var u = x+.092+i*.329
			a.box(u,1.147,z+.605,.221,.447,.214,['ed4157','ebbd31','3cbadb'][i])
			a.box(u,1.157,z+.715,.181,.154,.018,'fff0c3')
			a.box(u,1.408,z+.605,.161,.122,.166,'e6e7d6')
	else:
		a.box(x,.983,z+.531,2.17,.17,.644,'5087af')
		a.box(x,1.077,z+.531,2.035,.021,.527,'67bfcf')
		for i in 9:
			var u = x+(i-4)*.218
			var v = z+.529+.124*cos(i*3.1)
			a.box(u,1.165,v,.191,.196,.192,['d7453c','f5ae2f','689764','9862ba'][i%4])
			a.box(u,1.147,v,.199,.029,.2,'fceaca')
			a.box(u,1.274,v,.049,.036,.052,'f2c887')

static func _awning(a,x,z,side,color):
	var length = Vector2(1.064,.41).length()
	var basis = Basis(Vector3.RIGHT,side*atan(.41/1.064))*Basis.from_scale(Vector3(.266,.087,length))
	a.transforms.append(Transform3D(basis,Vector3(x,2.452,z+side*.532)))
	a.colors.append(Color(color))

static func _lantern(a,x,y,z,white):
	var paper = 'ffefbb18' if white else 'fd562b22'
	a.box(x,y,z,.214,.362,.213,paper)
	a.box(x,y,z,.273,.261,.264,paper)
	for dy in [-.114,.114]: a.box(x,y+dy,z,.278,.019,.27,'d4995d85' if white else 'a32c2790')
	a.box(x,y-.268,z,.038,.087,.035,'bd4031')
	for side in [-1,1]: a.box(x,y+side*.199,z,.17,.058,.162,'513638')
	a.box(x,y+.278,z,.021,.117,.022,'453638')

static func _festival_lights(a):
	for u in [37.4,50.13]:
		a.box(u,.167,31.07,.312,.285,.312,'696667')
		a.box(u,1.804,31.07,.129,3.553,.123,'7b4a35')
		for i in 6: a.box(u,.4+i*.274,31.07,.136,.133,.136,'f6cc98' if i%2 else 'b23a2d')
	var p = Vector3(37.4,3.47,31.07)
	for i in 16:
		var t = (i+1)/16.0
		var q = Vector3(37.4+12.73*t,3.47-2.12*t*(1-t),31.07)
		Yard._beam(a,p,q,.028,'373244')
		_lantern(a,(p.x+q.x)*.5,(p.y+q.y)*.5-.334,31.07,i%2==0)
		p = q

static func _drum(a,x,z):
	a.box(x,.245,z,2.056,.435,2.054,'b83d35')
	for i in 9:
		a.box(x+(i-4)*.229,.483,z,.22,.087,2.076,'c18857' if i%2 else 'a76a45')
		if i%2: a.box(x+(i-4)*.229,.245,z+1.033,.211,.42,.028,'f7e5ba')
	for side in [-1,1]:
		for dz in [-.339,.339]:
			Yard._beam(a,Vector3(x+side*.546,.532,z+dz),Vector3(x-side*.481,1.103,z+dz),.106,'5f4134')
		a.box(x+side*.431,.586,z+.736,.584,.064,.065,'d9b179')
	var center = Vector3(x,1.462,z)
	for i in 16:
		var theta = TAU*i/16
		var radial = Vector3(cos(theta),sin(theta),0)
		var edge = center+radial*.531
		var tangent = Vector3(-sin(theta),cos(theta),0)*.111
		Yard._beam(a,edge-tangent,edge+tangent,.082,'8a412d' if i%2 else 'a55636',.904)
		for dz in [-.461,.461]:
			var cap = edge+Vector3.BACK*dz
			Yard._beam(a,cap-tangent,cap+tangent,.083,'553830',.059)
			a.box(cap.x,cap.y,cap.z+signf(dz)*.037,.034,.037,.021,'c59b51')
		if i<8: Yard._beam(a,center-radial*.509,center+radial*.509,.214,'f6dfb0',.943+i*.001)
