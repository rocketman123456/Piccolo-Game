extends RefCounted

# Furniture occupies the west bays. Both cross aisles (4–7 and 16–19)
# continue past the stair, including on floors with no upward flight.
const TEA = 0
const RECORDS = 1
const ICE = 2
const GROCER = 3
const POST = 4
const FLOWERS = 5
const TRIM = ['446346','753f54','29798a','176f68','aa3034','447967']
const LIGHT = ['ffbc70','ffae77','aeeaff','ffda93','ffd292','ffbd94']
const STOCK = [
	['75964e','eed495','a04d35','406956','ce9c47'],
	['367089','ec9853','a24557','e8d4aa','6d6099'],
	['dc4a67','7acbb7','f8b444','429bca','e9e8cb'],
	['ca493d','f5c556','3e9677','ede4c2','4382aa'],
	['b48052','efd4a3','b39f78','deb072','d29264'],
	['e46b82','ffd066','b188c4','ffefcc','ff8462']
]

static func furnish(home):
	var shop = home.shop_id
	if home.level == 2:
		# The two shopkeepers live over the listening room and stockroom.
		home.put(home.BED,1,8)
		home.put(home.LAMP,5,8)
		home.put(home.CABINET,1,1)
		home.put(home.PLANT,6,1)
		if shop == RECORDS:
			home.put(home.BOOKCASE,1,20,0,3)
			home.put(home.DESK,1,26)
			home.put(home.CHAIR,4,24,0,2)
		else:
			home.put(home.TV,2,20)
			home.put(home.SOFA,1,26,0,2)
		return
	if home.level == 1:
		_upstairs(home,shop)
		return

	# The till faces the door. Keep a metre free behind the window display.
	home.put(home.DESK,3,20)
	home.put(home.LAMP,1,20)
	home.put(home.TABLE,1,27)
	home.put(home.PLANT,5,28)
	if shop in [TEA,FLOWERS]: home.put(home.PLANTER,17,24,0,1)
	else:
		home.put(home.BOOKCASE,17,24,0,1)
		home.put(home.FRIDGE if shop in [ICE,GROCER] else home.BOOKCASE,16,20,0,1)
	home.put(home.LAMP,17,1)
	home.put(home.BOOKCASE,1,1)
	if shop in [ICE,GROCER]: home.put(home.FRIDGE,5,1)
	else: home.put(home.PLANT,6,1)
	match shop:
		TEA,ICE:
			home.put(home.CHAIR,2,8)
			home.put(home.TABLE,1,10)
			home.put(home.CHAIR,2,13,0,2)
			if shop == ICE: home.put(home.FRIDGE,5,8)
		RECORDS,GROCER:
			home.put(home.BOOKCASE,1,8,0,3)
			if shop == GROCER: home.put(home.FRIDGE,1,12,0,3)
			else: home.put(home.BOOKCASE,1,12,0,3)
		POST:
			home.put(home.BENCH,1,8,0,3)
			home.put(home.DESK,1,13)
		FLOWERS:
			home.put(home.SINK,1,8)
			home.put(home.PLANTER,1,12,0,3)
			home.put(home.PLANT,4,13)

static func _upstairs(home,shop):
	home.put(home.LAMP,6,20)
	home.put(home.BOOKCASE,1,1)
	match shop:
		TEA:
			home.put(home.SCREEN,1,8)
			home.put(home.SOFA,1,9)
			home.put(home.TABLE,2,13)
			home.put(home.BENCH,1,20)
			home.put(home.PLANTER,2,28)
		RECORDS:
			home.put(home.DESK,1,8)
			home.put(home.SOFA,1,13,0,2)
			home.put(home.BOOKCASE,1,20,0,3)
			home.put(home.BENCH,1,27,0,2)
		ICE:
			home.put(home.FRIDGE,5,1)
			home.put(home.SINK,1,8,0,3)
			home.put(home.STOVE,1,12,0,3)
			home.put(home.TABLE,1,20)
			home.put(home.PLANT,1,27)
		GROCER:
			home.put(home.FRIDGE,5,1)
			home.put(home.BOOKCASE,1,8,0,3)
			home.put(home.CABINET,1,12,0,3)
			home.put(home.TABLE,1,20)
			home.put(home.BENCH,1,27)
		POST:
			home.put(home.BOOKCASE,1,8,0,3)
			home.put(home.BOOKCASE,1,12,0,3)
			home.put(home.DESK,1,20)
			home.put(home.CHAIR,2,24,0,2)
			home.put(home.PLANT,1,28)
		FLOWERS:
			home.put(home.SINK,1,8)
			home.put(home.DESK,1,13)
			home.put(home.PLANTER,1,20)
			home.put(home.PLANTER,1,27)
			home.put(home.PLANT,6,27)

static func draw(a,home,item) -> bool:
	var shop = home.shop_id
	if item.kind == home.BOOKCASE or item.kind == home.FRIDGE:
		_rack(a,shop,item.kind == home.FRIDGE,(item.rect.position.y+item.level)%5)
	elif item.kind == home.DESK:
		_counter(a,shop,item.level == 0 and item.rect.position.y == 20)
	elif item.kind == home.TABLE:
		_table(a,shop,item.level == 0 and item.rect.position.y == 27)
	elif item.kind == home.LAMP:
		_lamp(a,shop,item.opened)
	elif item.kind == home.PLANTER:
		for i in 3: _bouquet(a,(i-1)*.32,0,0,i,.94)
	elif item.kind == home.PLANT and shop == FLOWERS:
		_bouquet(a,0,0,0,item.level+2,1.38)
	else: return false
	return true

static func _lamp(a,shop,off):
	a.box(0,.045,0,.39,.09,.39,'473138')
	a.box(0,.59,0,.045,1.02,.045,'bd8a4e')
	for i in 5:
		var w = .44-i*.035
		a.box(0,1.10+i*.075,0,w,.073,w,'b89973' if off else 'ffe29424')
	a.box(0,1.05,0,.45,.04,.45,TRIM[shop])
	a.box(0,1.45,0,.32,.04,.32,TRIM[shop])
	for s in [-1,1]:
		a.box(s*.158,1.25,.164,.02,.358,.02,'83543b')
	a.box(.134,.934,.128,.012,.233,.012,'a88558')
	a.box(.134,.802,.128,.043,.063,.043,TRIM[shop])
	if not off: a.glow(0,1.24,.25,LIGHT[shop],1.28)

static func _rack(a,shop,cold,seed):
	var w = a.width
	var d = a.depth
	var edge = d*.5
	var frame = '466477' if cold else '603c34'
	var pitch = .34 if cold else .375
	var cols = 4 if cold else (3 if shop in [RECORDS,POST,FLOWERS] else 5)
	var step = (w-.10)/cols
	a.box(0,.10,0,w,.20,d,frame)
	a.box(0,.92,-edge+.03,w-.07,1.48,.06,'a6e1eb77' if cold else 'ad734dbe')
	for side in [-1,1]:
		a.box(side*(w*.5-.022),.90,0,.044,1.56,d,frame)
		a.box(side*(w*.5-.022),.91,edge-.009,.015,1.43,.02,'e7c885')
	for row in 4:
		var y = .20+pitch*row
		a.box(0,y,-.016,w-.08,.04,d-.032,'c8dbe0' if cold else 'bf8050')
		a.box(0,y+pitch-.036,edge-.075,w-.10,.024,.044,'afffff08' if cold else 'ffe69b16')
		for col in cols:
			var x = (col-(cols-1)*.5)*step
			var n = (seed+row*2+col)%5
			var dye = STOCK[shop][n]
			if cold:
				_bottle(a,x,y+.02,edge-.155,dye,.19+.018*(row%2))
			elif shop == RECORDS:
				_sleeve(a,x,y+.02,.08,dye,n)
			elif shop == POST:
				if col: a.box(x-step*.5,y+.187,0,.018,.334,.40,frame)
				_parcel(a,x,y+.02,0,dye,.26,.14+.023*n)
			elif shop == FLOWERS:
				_bouquet(a,x,y+.02,0,n,.54)
			elif shop == GROCER and row%2:
				_bottle(a,x,y+.02,.08,dye,.19+.014*n)
			else:
				var h = .19+.022*n
				a.box(x,y+.02+h*.5,.05,.148,h,.226,dye+'aa')
				a.box(x,y+.018+h,.05,.158,.025,.232,'ebbc6b' if shop == TEA else dye)
				a.box(x,y+.115,.167,.094,.087,.01,'fff1c2b6')
				a.box(x,y+.12,.174,.028,.054,.006,TRIM[shop])
			# A ticket sits on the returned lip, not on the merchandise.
			a.box(x,y-.003,edge-.022,.126,.052,.014,'fff4d396')
			a.box(x-.04,y,edge-.013,.026,.033,.006,'c3372a')
			a.box(x+.016,y-.004,edge-.013,.05,.012,.006,'504041')
	if cold:
		a.box(0,1.636,0,w,.125,d,'e5f5ed')
		a.box(0,1.634,edge-.004,w-.068,.075,.012,'82e6ff13')
		a.box(.285,.86,edge-.017,.038,.49,.034,'304251')
		for i in 4: a.box(0,.048+i*.032,edge-.002,w-.16,.014,.006,'253749')
	else:
		a.box(0,1.739,0,w,.088,d,TRIM[shop])
		a.box(0,1.747,edge-.004,w-.08,.017,.012,'ffcf7355')

static func _bottle(a,x,y,z,dye,h):
	a.box(x,y+h*.5,z,.114,h,.114,dye+'92')
	a.box(x,y+h+.018,z,.066,.036,.066,dye)
	a.box(x,y+h+.048,z,.072,.024,.072,'f8edc9')
	a.box(x,y+h*.46,z,.117,.078,.118,'ffeacbb2')
	a.box(x,y+h*.46,z+.06,.052,.044,.006,dye)

static func _sleeve(a,x,y,z,dye,n):
	a.box(x,y+.138,z,.272,.276,.12,dye+'b0')
	a.box(x,y+.135,z+.062,.164,.12,.009,'272334')
	a.box(x,y+.135,z+.063,.12,.164,.009,'272334')
	a.box(x,y+.135,z+.07,.052,.052,.008,'eeba61')
	a.box(x-.04,y+.243,z+.062,.144,.014,.007,'fff2d3')
	a.box(x+.106,y+.137,z+.063,.024,.272,.01,STOCK[RECORDS][(n+1)%5])

static func _parcel(a,x,y,z,dye,w,h):
	a.box(x,y+h*.5,z,w,h,.31,dye)
	a.box(x,y+h*.5,z,w*.12,h+.006,.316,'f8dfaf')
	a.box(x+w*.27,y+h*.63,z+.158,w*.29,.059,.008,'fff6db')
	a.box(x+w*.27,y+h*.63,z+.164,w*.18,.013,.006,'684544')

static func _bouquet(a,x,y,z,n,s):
	a.box(x,y+.12*s,z,.19*s,.24*s,.19*s,'986049')
	a.box(x,y+.236*s,z,.22*s,.054*s,.22*s,'e6ad72')
	for i in 5:
		var u = x+((i%3)-1)*.09*s
		var v = z+(.065 if i%2 else -.06)*s
		var h = (.42+.051*((i+n)%3))*s
		a.box(u,y+(.24*s+h)*.5,v,.035*s,h-.24*s,.034*s,'567047')
		a.box(u,y+.34*s,v,.116*s,.065*s,.083*s,'89aa52' if i%2 else '40785b')
		a.box(u,y+h,v,.114*s,.098*s,.117*s,STOCK[FLOWERS][(n+i%2)%5]+'b0')
		a.box(u,y+h+.049*s,v,.051*s,.025*s,.048*s,'ffcb58')

static func _counter(a,shop,till):
	a.box(0,.045,0,1.16,.09,.64,'402d34')
	a.box(0,.417,0,1.20,.666,.67,TRIM[shop])
	for i in 9: a.box((i-4)*.129,.388,.34,.116,.525,.023,'98603f' if i%2 else 'a56b48')
	a.box(0,.78,0,1.244,.084,.738,'dfac72')
	a.box(0,.71,.343,1.18,.024,.025,'ffd6882a')
	if till:
		a.box(.284,.89,-.035,.477,.136,.399,'d7c7a2')
		a.box(.284,.891,.168,.41,.075,.016,'504049')
		a.box(.284,1.022,-.106,.448,.146,.207,'ecdfbc')
		a.box(.331,1.036,.003,.287,.081,.017,'22373b')
		for i in 5: a.box(.245+i*.042,1.037,.014,.022,.042,.009,'91ffc718')
		a.box(.128,1.122,-.11,.09,.057,.035,'fff7dc')
		for i in 6:
			for j in 2: a.box(.128+i*.055,.967,.053+.059*j,.046,.018,.042,'b84a39' if i == 5 else '665863')
		a.box(.31,.843,.272,.298,.042,.152,'467a6b')
		a.box(.35,.872,.274,.125,.018,.065,'ebd7aa')
		if shop == GROCER: _warmer(a)
		elif shop == POST: _scale(a)
		else: _display(a,shop,-.285,.822,0)
	elif shop == RECORDS:
		# Record deck, tonearm and two near-field speakers.
		a.box(0,.887,0,.634,.13,.50,'37333f')
		a.box(-.053,.966,0,.405,.034,.307,'171a26')
		a.box(-.053,.967,0,.308,.034,.407,'171a26')
		a.box(-.053,.991,0,.124,.018,.124,'e6a344')
		a.box(.217,1.007,0,.028,.029,.338,'@d5d1bd')
		a.box(.172,1.007,.166,.108,.033,.03,'@cac9c4')
		for side in [-1,1]:
			a.box(side*.462,1.058,-.09,.231,.472,.32,'744334')
			for h in [.976,1.19]: a.box(side*.462,h,.073,.157,.155,.02,'262634')
	elif shop == POST:
		_parcel(a,-.305,.822,-.081,'c4905b',.46,.26)
		for i in 4: a.box(.226,.835+i*.019,i*.035,.397,.018,.22,'fdf2cf' if i%2 else 'd7b883')
		a.box(.363,.904,.047,.052,.008,.062,'c44338')
		a.box(.482,.857,-.185,.129,.07,.129,'8c3338')
		a.box(.482,.944,-.185,.05,.112,.049,'493239')
	else:
		for i in 3: _bouquet(a,(i-1)*.36,.822,0,i,1.0)

# Heated bun cabinet: open shelves, stainless drip pan and a pilot light.
static func _warmer(a):
	var x = -.294
	a.box(x,.877,0,.497,.11,.467,'b63936')
	a.box(x,.877,.238,.406,.066,.017,'50313c')
	a.box(x+.145,.877,.253,.058,.032,.018,'ffb22911')
	for s in [-1,1]:
		for z in [-.205,.205]: a.box(x+s*.226,1.145,z,.031,.428,.034,'@98a5a5')
	for row in 3:
		var y = .944+row*.139
		a.box(x,y,0,.437,.022,.402,'@dcc6a5')
		for i in 3:
			var u = x+(i-1)*.134
			a.box(u,y+.051,.083,.118,.08,.132,'ffdaa169' if row else 'eda661')
			a.box(u,y+.102,.083,.071,.023,.078,'fff0c480')
	a.box(x,1.377,0,.505,.055,.474,'c54a3b')
	a.box(x,1.346,.177,.41,.016,.039,'ffda7313')

static func _scale(a):
	a.box(-.293,.864,0,.423,.084,.319,'@374e50')
	a.box(-.293,1.015,0,.306,.225,.239,'5e867e')
	a.box(-.293,1.015,.124,.251,.172,.017,'fff0c4')
	for i in 5: a.box(-.293+(i-2)*.046,1.07,.137,.014,.029,.012,'604049')
	a.box(-.339,1.006,.143,.013,.099,.01,'d04435')
	a.box(-.293,1.15,0,.475,.046,.382,'@c0c2b4')
	_parcel(a,-.293,1.173,0,'c49062',.343,.145)

static func _table(a,shop,window):
	for x in [-.41,.41]:
		for z in [-.28,.28]: a.box(x,.322,z,.081,.644,.081,'643f35')
	a.box(0,.67,0,.99,.085,.737,'bf814d')
	a.box(0,.717,0,.92,.011,.55,TRIM[shop])
	if shop == GROCER and not window:
		_parcel(a,-.235,.723,-.06,'ca905a',.40,.29)
		_parcel(a,.195,.723,.09,'deb981',.41,.196)
	elif shop == RECORDS:
		for i in 3: _sleeve(a,(i-1)*.30,.723,0,STOCK[shop][i],i)
		a.box(0,.773,.163,.95,.10,.084,'724237')
	elif shop == ICE and window:
		# Crank, ice block, blade housing and syrup taps.
		a.box(-.19,.754,0,.451,.062,.382,'bbe6dc')
		for side in [-1,1]: a.box(-.19+side*.176,1.023,0,.043,.487,.047,'@398897')
		a.box(-.19,1.03,0,.414,.05,.31,'7ab6bb')
		a.box(-.19,1.146,0,.267,.185,.229,'bcecff58')
		a.box(-.19,1.268,0,.418,.061,.258,'@388c97')
		a.box(-.19,1.369,0,.039,.141,.04,'@5d6262')
		a.box(-.082,1.443,0,.249,.026,.036,'@595561')
		a.box(.04,1.492,0,.044,.112,.051,'ae5345')
		a.box(-.19,.85,0,.207,.13,.204,'fff3dc')
		for i in 2: _bottle(a,.184+i*.167,.723,.105,STOCK[shop][i],.276)
	else:
		for side in [-1,1]: _display(a,shop,side*.224,.723,.04*side)

static func _display(a,shop,x,y,z):
	match shop:
		TEA:
			a.box(x,y+.018,z,.385,.036,.261,'492b2e')
			a.box(x-.063,y+.129,z,.174,.188,.173,'80a681')
			a.box(x-.063,y+.236,z,.192,.033,.185,'bfd193')
			a.box(x-.063,y+.267,z,.058,.032,.057,'527860')
			a.box(x-.169,y+.184,z,.059,.067,.061,'66906c')
			a.box(x-.197,y+.215,z,.039,.041,.043,'aec28e')
			for s in [-1,1]: a.box(x-.063+s*.067,y+.283,z,.019,.144,.026,'8c613f')
			a.box(x-.063,y+.352,z,.154,.027,.032,'b6854c')
			a.box(x+.101,y+.093,z+.048,.114,.117,.114,'f3dfad')
			a.box(x+.101,y+.153,z+.048,.093,.008,.093,'766332')
		RECORDS: _sleeve(a,x,y,z,'d66759',0)
		ICE:
			a.box(x,y+.073,z,.217,.146,.213,'94cbda')
			a.box(x,y+.155,z,.26,.032,.255,'e2f5ee')
			for i in 3: a.box(x,y+.194+i*.054,z,.219-i*.044,.055,.219-i*.044,'fff3d6' if i == 0 else 'f36d8694')
		GROCER:
			a.box(x,y+.052,z,.39,.104,.308,'c68442')
			for i in 6: a.box(x+(i%3-1)*.117,y+.159,z+(.064 if i < 3 else -.064),.109,.119,.11,'ffbc44' if i%2 else 'ee7835')
		POST: _parcel(a,x,y,z,'cc985f',.364,.224)
		FLOWERS: _bouquet(a,x,y,z,1 if x > 0 else 3,1.28)
