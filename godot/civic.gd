extends RefCounted

const Windows = preload('res://shop_windows.gd')
const Estate = preload('res://estate_rooms.gd')
const FRONT = 38
const STATION = '鸣坂站'
const SCHOOL = '鸣坂高中'
const LIBRARY = '市立图书馆'
const CLINIC = '本町诊所'
const HALL = '河原町会所'
const WORKSHOP = '西町工房'
const TRIM = {STATION:'286961', SCHOOL:'365782', LIBRARY:'8e513f', CLINIC:'287e89', HALL:'884336', WORKSHOP:'4d544e'}
const PAINT = {STATION:'e1cfab', SCHOOL:'dbcdb7', LIBRARY:'d6aa88', CLINIC:'e1e9df', HALL:'edcf96', WORKSHOP:'bd9167'}
const DIRECTORY = {STATION:['站台封闭'], SCHOOL:['教务处','二年级'], LIBRARY:['借阅处','阅览室'], CLINIC:['挂号处','留观室'], HALL:['町内公告'], WORKSHOP:['木工间']}

static func layout(home):
	var title = home.address.title
	for floor_index in home.address.floors:
		home.level = floor_index
		var surface = 2 if title in [STATION,CLINIC] or (title == SCHOOL and not floor_index) else 0
		# Keep the central return aisle west of the ascending flight.
		if floor_index:
			for rect in [Rect2i(0,0,32,40),Rect2i(36,0,28,40),Rect2i(32,0,4,12),Rect2i(32,20,4,20)]:
				home.put(home.BOARD,rect.position.x,rect.position.y,surface,0,rect.size)
		else:
			home.put(home.BOARD,0,0,surface,0,Vector2i(64,40))
		if floor_index+1 < home.address.floors:
			home.put(home.STAIRS,32,12,0,0,Vector2i(4,home.HEIGHT))
		_shell(home,title)
		match title:
			STATION: _station(home)
			SCHOOL: _school(home)
			LIBRARY: _library(home)
			CLINIC: _clinic(home)
			HALL: _hall(home)
			WORKSHOP: _workshop(home)
	home.put(home.ROOF,0,0,home.design.roof,0,Vector2i(64,40))

static func _bay(home,x,z,length,turn,window = false):
	var size = Vector2i(length,1)
	home.put(home.WALL,x,z,home.design.plaster,turn,size)
	if window: home.put(home.WINDOW,x,z,1 if (x+z+home.level)%3 else 2,turn,size)

static func _shell(home,title):
	for x in [0,63]:
		var turn = 1 if not x else 3
		_bay(home,x,1,9,turn)
		_bay(home,x,10,8,turn,true)
		_bay(home,x,18,8,turn)
		_bay(home,x,26,8,turn,true)
		_bay(home,x,34,4,turn)
	# No rear exit, including at the railway. The solid back wall carries the directory.
	_bay(home,0,0,64,0)
	for start in [0,36]:
		_bay(home,start,FRONT,4,0)
		_bay(home,start+4,FRONT,8,0,true)
		_bay(home,start+12,FRONT,4,0)
		_bay(home,start+16,FRONT,8,0,true)
		_bay(home,start+24,FRONT,4,0)
	if home.level:
		_bay(home,28,FRONT,8,0,true)
	else:
		var entry = home.put(home.DOOR,28,FRONT,home.design.door)
		entry.opened = true
		entry.inscription = title

static func _station(h):
	for x in [4,9,14,19]: h.put(h.CABINET,x,2)
	for x in [6,11,16]: h.put(h.DESK,x,10)
	h.put(h.CHAIR,12,7)
	for x in [39,46,53]:
		h.put(h.BENCH,x,12)
		h.put(h.BENCH,x,21,0,2)
	for x in [5,11,17]: h.put(h.BENCH,x,32,0,2)
	for x in [45,49,53]: h.put(h.FRIDGE,x,2)
	h.put(h.PLANT,59,3)
	h.put(h.PLANTER,52,35)

static func _study(h,x,z):
	h.put(h.TABLE,x,z)
	h.put(h.CHAIR,x+1,z+3,0,2)

static func _school(h):
	for start in [0,36]:
		if h.level or start:
			h.put(h.DESK,start+10,5)
			for x in [4,11,18]:
				for z in [12,20,28]: _study(h,start+x,z)
		else:
			for x in [3,8,13,18]: h.put(h.BOOKCASE,x,2)
			for x in [5,14]:
				for z in [11,20]:
					h.put(h.DESK,x,z)
					h.put(h.CHAIR,x+1,z-2)
			for x in [4,9,14,19]: h.put(h.CABINET,x,35,0,2)
		h.put(h.PLANT,start+24,35)

static func _library(h):
	for x in [4,12,20]:
		for z in [5,9,18,22]: h.put(h.BOOKCASE,x,z,0,3)
	for x in [40,44,48,52,56]: h.put(h.BOOKCASE,x,2)
	for x in [40,48,56]:
		_study(h,x,10)
		if h.level: _study(h,x,21)
		else: h.put(h.DESK,x,23)
	for x in [5,15,43,53]: h.put(h.SOFA,x,33,0,2)
	for x in [3,60]: h.put(h.LAMP,x,33)

static func _clinic(h):
	for start in [0,36]:
		if h.level or start:
			for x in [4,14]:
				h.put(h.BED,start+x,3)
				h.put(h.LAMP,start+x+4,3)
				h.put(h.SCREEN,start+x+7,4,0,1)
			h.put(h.SINK,start+21,16)
			h.put(h.DESK,start+6,21)
			h.put(h.CHAIR,start+7,24,0,2)
		else:
			for x in [4,9,14,19]: h.put(h.CABINET,x,2)
			for x in [8,13,18]: h.put(h.DESK,x,11)
			for x in [4,13]: h.put(h.SOFA,x,21,0,2)
		h.put(h.SOFA,start+10,33,0,2)
		h.put(h.PLANT,start+20,35)

static func _hall(h):
	for x in [5,10,15]: h.put(h.CABINET,x,2)
	for z in [12,24]:
		for x in [6,10,14,18]: _study(h,x,z)
		for x in [6,12,18]: h.put(h.BENCH,x,z-2)
	h.put(h.TV,48,2)
	for x in [41,50]: h.put(h.SOFA,x,12,0,2)
	for x in [42,46,50]: h.put(h.TABLE,x,26)
	h.put(h.SINK,57,34,0,2)
	h.put(h.STOVE,53,34,0,2)
	h.put(h.FRIDGE,49,34,0,2)

static func _workshop(h):
	for x in [4,10,16,42,48,54]: h.put(h.CABINET,x,2)
	for x in [6,15,41,50]:
		for z in [12,23]:
			h.put(h.TABLE,x,z)
			h.put(h.TABLE,x+4,z)
			h.put(h.CHAIR,x+2,z+3,0,2)
	h.put(h.SINK,2,34,0,2)
	h.put(h.DESK,52,34,0,2)

static func draw(a,home,item):
	a.align_piece(item)
	var title = home.address.title
	var trim = TRIM[title]
	if item.kind == home.BOARD:
		if item.finish != 2:
			a.floorboards(item.finish)
			return
		var depth = .28 if not item.level else .1
		a.box(0,-depth*.5,0,a.width,depth,a.depth,'b7c8c6' if title == CLINIC else 'bfbbb0')
		for i in roundi(a.width): a.box(i-a.width*.5+.005,.001,0,.01,.002,a.depth,'868c88')
		for i in roundi(a.depth): a.box(0,.002,i-a.depth*.5+.005,a.width,.004,.01,'868c88')
	elif item.kind == home.WALL:
		var window = home.index.find_kind(item.rect.position,item.level,home.WINDOW)
		if window:
			for y in [.325,1.675]: a.box(0,y,0,a.width,.35,.25,PAINT[title])
		else: a.box(0,1,0,a.width,1.7,.25,PAINT[title])
		for y in [.075,1.925]: a.box(0,y,0,a.width,.15,.265,trim)
		if item.rect.position.y == FRONT:
			a.box(0,.183,.138,a.width,.07,.059,'a08b72')
			a.box(0,1.822,.155,a.width,.062,.097,'f3debb')
			if not window:
				a.box(0,.998,.144,.157,1.61,.074,trim)
				a.box(0,.998,.187,.083,1.61,.021,PAINT[title])
		if item.rect.position == Vector2i.ZERO: _back(a,title,item.level,trim)
	elif item.kind == home.WINDOW:
		if item.rect.position.y == FRONT:
			Windows.upstairs(a,home,item)
		else:
			a.box(0,1,0,a.width,1,.036,'ffcc8687' if item.finish == 1 else '4d6279')
			for x in [-.97,0,.97]: a.box(x,1,0,.06,1,.185,trim)
			for y in [.5,1.28,1.5]: a.box(0,y,0,a.width,.047,.196,trim)
			a.box(0,.456,.081,a.width+.102,.055,.306,'948f80')
			a.box(0,1.563,.139,a.width+.134,.063,.353,'485560')
			for y in [1.13,1.205]: a.box(0,y,-.062,a.width-.055,.038,.037,'a08f73')
	elif item.kind == home.DOOR: _entry(a,home,title,trim)
	elif item.kind == home.ROOF: _roof(a,home,title,trim)
	elif item.kind == home.STAIRS: a.stairs(home)
	else: _furniture(a,home,item,title)

static func _sign(a,text,x,y,z,w,h,trim):
	a.box(x,y,z,w,h,.075,'493d37')
	a.box(x,y,z+.042,w-.08,h-.05,.025,trim)
	Estate._letter(a,Windows.frame(a),text,x,y,z+.068,minf(h*.63,(w-.16)/text.length()))

static func _entry(a,home,title,trim):
	Windows.entrance(a,home,Windows.frame(a),trim,'fff5ce16')
	a.box(0,-.07,.465,3.4,.14,.87,'b9ae97')
	a.box(0,-.16,1.04,3.64,.09,.29,'908f86')
	var width = 14.6 if title == STATION else 4.35
	a.box(0,1.988,.67,width,.104,1.08,'49535a')
	a.box(0,1.94,1.194,width,.132,.066,trim)
	a.box(0,1.887,1.235,width,.031,.029,'c99958')
	for j in ceili(width/.42):
		var x = -width*.5+.126+j*.42
		a.box(x,2.048,.66,.034,.033,1.037,'84928d')
	a.box(0,.008,.546,1.92,.016,.441,'43494a')
	for j in 6: a.box(0,.018,.369+j*.071,1.86,.007,.029,'707669')
	_sign(a,title,0,2.15,1.24,3.42,.57,trim)
	for s in [-1,1]:
		a.box(s*1.91,.963,.165,.155,1.926,.231,trim)
		a.box(s*1.91,1.37,.333,.124,.42,.11,'ffe6ad28')
		for y in [1.141,1.601]: a.box(s*1.91,y,.321,.18,.057,.177,'4a4540')
		a.box(s*1.91,1.375,.392,.147,.03,.022,'8b6643')
		a.box(s*1.91,1.793,.628,.083,.164,.939,trim)
		a.box(s*1.91,1.673,.39,.09,.102,.452,trim)
		a.box(s*1.91,.154,.165,.213,.311,.291,'83796c')
		a.box(s*7.67,home.address.floors,.192,.097,home.address.floors*2,.103,'626765')
		for i in home.address.floors: a.box(s*7.67,.43+i*2,.195,.145,.065,.145,'bdbeb4')
		if title == STATION:
			for x in [3.6,6]:
				a.box(s*x,1.917,1,1.73,.066,.221,'363e43')
				a.box(s*x,1.866,1,1.56,.044,.12,'fff0b826')
				a.box(s*x,1.781,.466,.087,.303,.578,trim)
				a.box(s*x,1.856,.828,.087,.127,.714,trim)
	a.glow(0,1.63,.93,'ffe5ac',2.24)

static func _back(a,title,level,trim):
	_sign(a,DIRECTORY[title][level],0,1.29,.176,2.45,.46,trim)
	var warm = title in [HALL,WORKSHOP,LIBRARY]
	for s in [-1,1]:
		var x = s*4.6
		a.box(x,1.78,.218,1.8,.067,.186,'@676866')
		a.box(x,1.734,.237,1.66,.038,.119,'ffe3a824' if warm else 'fffce61a')
		a.glow(x,1.54,3.75,'ffd29e' if warm else 'fff5d9',2.52)
		if title == SCHOOL and (level or s > 0):
			a.box(x,1.08,.159,4.15,1.17,.064,'774731')
			a.box(x,1.08,.2,4.04,1.08,.03,'2c544b')
			a.box(x,.531,.234,4.16,.045,.14,'b77549')
			Estate._letter(a,Windows.frame(a),'一九九六年　四月',x,1.37,.228,.156)
			for i in 4: a.box(x-.43*i,.57,.26,.16,.033,.032,'f9e8bc')
	if title == STATION:
		_sign(a,'售票处',-4.65,1.36,2.51,2.45,.36,trim)
		for x in [-5.75,-3.55]: a.box(x,1.72,2.51,.032,.36,.032,'@424746')
		# Keep the strip map in the clear bay between lockers and machines.
		a.box(0,.633,.156,3.86,.743,.061,'3f5356')
		a.box(0,.633,.194,3.74,.627,.023,'ffedc9')
		a.box(0,.633,.215,3.41,.056,.023,'317c73')
		for i in 9:
			var x = (i-4)*.412
			a.box(x,.633,.232,.124,.129,.028,'cc4e36' if i == 4 else '374653')
			a.box(x,.796 if i%2 else .47,.217,.257,.057,.024,'615856')
	elif title == WORKSHOP:
		a.box(0,.662,.164,2.26,.686,.063,'754735')
		for i in 7:
			var x = (i-3)*.294
			a.box(x,.703,.223,.062,.487,.066,'d59e55')
			a.box(x,.873,.235,.239 if i%2 else .127,.106,.084,'707578')
			a.box(x,.604,.267,.11,.044,.029,'ccb988')
	elif title == HALL:
		a.box(0,.658,.182,2.4,.772,.081,'a87a4f')
		for i in 5:
			var x = (i-2)*.448
			a.box(x,.65,.231,.39,.55,.019,'ffdf95' if i%2 else 'ffebca')
			for k in 5: a.box(x,.832-k*.077,.247,.298,.021,.014,'ad5741' if not k else '867572')

static func _furniture(a,h,item,title):
	if title == STATION and item.kind == h.FRIDGE:
		a.box(0,.85,0,.72,1.7,.68,'6e8186')
		a.box(0,1.37,.35,.63,.47,.048,'f8e6bd32')
		for i in 4:
			for j in 3: a.box((i-1.5)*.143,1.24+j*.127,.38,.111,.087,.02,'ce754b' if j == 2 else '527e84')
		a.box(0,.88,.357,.6,.36,.078,'354647')
		a.box(.14,.912,.4,.15,.038,.02,'ffe48d')
		a.box(-.09,.55,.358,.36,.104,.083,'253040')
		a.box(-.09,.481,.402,.416,.041,.122,'a5afa5')
		a.box(-.126,.913,.403,.24,.106,.024,'87d9ae44')
		for i in 4: a.box(0,.168+i*.052,.347,.46,.023,.023,'424d55')
		a.box(0,1.655,.354,.688,.054,.086,'434d56')
		return
	a.furniture(h,item.kind,item.finish,false,item.opened)
	if item.kind == h.DESK:
		for i in 3: a.box(-.16,.803,-.039+i*.069,.317,.006,.015,'98826a')
		a.box(-.432,.799,.063,.023,.031,.28,'b94230')
		if title == STATION or (title == CLINIC and not item.level and item.rect.position.x < 32):
			# Counter grille, speaking slot and document tray.
			for x in [-.561,.561]: a.box(x,1.06,.259,.043,.56,.047,'@3b5759')
			for y in [.935,1.317]: a.box(0,y,.259,1.13,.046,.054,'@577679')
			for x in [-.442,-.324,.324,.442]: a.box(x,1.124,.259,.022,.35,.021,'@7c9794')
			a.box(0,.804,.274,.514,.044,.151,'@485358')
			a.box(0,.829,.274,.456,.011,.117,'@a9afa2')
		elif title == LIBRARY:
			a.box(.36,.891,-.12,.306,.069,.243,'ac553c')
			a.box(.36,.892,.004,.266,.048,.016,'efdfba')
			a.box(-.436,.826,-.209,.122,.088,.119,'714138')
			a.box(-.436,.905,-.209,.068,.092,.069,'363944')
	elif item.kind == h.TABLE and title in [LIBRARY,SCHOOL]:
		a.box(.27,.725,-.13,.091,.016,.087,'343a40')
		if title == LIBRARY:
			a.box(.27,.786,-.128,.026,.134,.028,'@ad8744')
			a.box(.175,.856,-.128,.318,.077,.149,'307267')
			a.box(.175,.811,-.128,.29,.023,.113,'ffdf9621')
		else:
			for i in 3: a.box(.241+i*.029,.77+i*.018,-.13,.017,.16+i*.036,.017,'ce4930' if i == 1 else 'efb849')
	elif item.kind == h.BED:
		a.box(0,.55,.28,1,.036,1.1,'f1efdb')
		for z in [.55,.63]: a.box(0,.573,z,1,.012,.032,'65b3b4')
		for x in [-.45,.45]: a.box(x,.462,.844,.042,.608,.045,'@829799')
		a.box(0,.756,.844,.936,.054,.054,'@acbcb9')
		a.box(0,.636,.881,.317,.234,.031,'467478')
		a.box(0,.641,.903,.266,.187,.015,'f7edd1')
		for i in 3: a.box(0,.694-i*.052,.915,.201,.015,.012,'bd5042' if not i else '858982')
	elif item.kind == h.TABLE and title == WORKSHOP:
		for i in 3: a.box(0,.618+i*.061,.26,.89,.06,.119,'e2a663' if i%2 else 'e5bb84')
		a.box(-.227,.628,-.21,.47,.046,.052,'604031')
		a.box(.018,.628,-.21,.089,.095,.211,'@465060')
	elif item.kind == h.CABINET and title in [SCHOOL,STATION]:
		for i in 3:
			for j in 4:
				var x = (i-1)*.32
				var y = .26+j*.445
				a.box(x,y,.303,.309,.429,.041,'719190' if title == STATION else 'acb9af')
				a.box(x,y+.108,.331,.18,.052,.026,'fff2c4')
				a.box(x+.09,y-.029,.336,.034,.075,.034,'@354049')

static func _roof(a,home,title,trim):
	var y = home.RISE
	if title in [HALL,STATION,WORKSHOP]:
		var tile = '4a5261' if title == HALL else ('456769' if title == STATION else '935c4b')
		for row in 16:
			var depth = 10.5-row*.64
			var width = 16.5-(row*.39 if title == HALL else 0.)
			a.box(0,y+.055+row*.1,0,width,.11,depth,tile)
			for s in [-1,1]: a.box(0,y+.102+row*.1,s*(depth*.5-.15),width+.1,.054,.35,trim)
		a.box(0,y+1.68,0,10.94 if title == HALL else 16.77,.17,.68,tile)
		if title == WORKSHOP:
			for x in [3,5]:
				a.box(x,y+1.63,-2,.52,1.37,.52,'@5a5551')
				for i in 3: a.box(x,y+2.18+i*.096,-2,.66,.048,.66,'@a5a095')
	else:
		a.box(0,y+.065,0,16,.13,10,'616d77')
		for s in [-1,1]:
			a.box(0,y+.27,s*4.9,16,.28,.2,'b8b9ab')
			a.box(0,y+.432,s*4.9,16.1,.045,.25,trim)
			a.box(s*7.9,y+.27,0,.2,.28,9.6,'b8b9ab')
			a.box(s*5.6,y+.5,-2,1.48,.74,.86,'c1c2b3')
			for i in 6: a.box(s*5.6,y+.263+i*.09,-1.548,1.2,.046,.05,'@525966')
			a.box(s*5.6,y+.886,-2,1.547,.052,.914,'@858f8b')
			a.box(s*5.6,y+.92,-2,.712,.041,.709,'414957')
			for j in 7: a.box(s*5.6+(j-3)*.096,y+.949,-2,.029,.025,.713,'@a4aba3')
			for z in [-2.162,-1.883]:
				a.box(s*6.877,y+.245,z,1.139,.091,.092,'@999c92')
				a.box(s*7.397,y+.198,z,.117,.138,.114,'@676f70')
			if title == LIBRARY:
				a.box(s*3,y+.24,0,2.26,.22,5.22,trim)
				a.box(s*3,y+.38,0,2.1,.06,5,'73969b')
				for i in 6: a.box(s*3,y+.426,i-2.5,2.14,.035,.049,'@dcdace')
		if title == CLINIC:
			a.box(0,y+.91,4.53,1.59,1.56,.49,trim)
			a.box(0,y+.94,4.793,1.17,.35,.048,'e4ffed23')
			a.box(0,y+.94,4.805,.35,1.17,.05,'e4ffed23')
	if title in [SCHOOL,STATION]:
		a.box(0,y+.95,3.8,2.16,1.84,1.74,PAINT[title])
		a.box(0,y+1.93,3.8,2.42,.13,1.99,trim)
		a.box(0,y+1.12,4.7,1.27,1.27,.11,trim)
		a.box(0,y+1.12,4.77,1.13,1.13,.043,'fff5d26c')
		for i in 12:
			var p = Vector2.UP.rotated(i*TAU/12)*.492
			a.box(p.x,y+1.12+p.y,4.802,.065,.065,.024,'4d4847')
		a.box(0,y+1.31,4.82,.043,.43,.038,'354148')
		a.box(.136,y+1.12,4.825,.32,.057,.038,'354148')
