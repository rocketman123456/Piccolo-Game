extends RefCounted

const Estate = preload('res://estate_rooms.gd')
const Windows = preload('res://shop_windows.gd')
const FRONT = 38
const FLIGHT = Vector2i(4,8)
const PLASTER = ['e3d1b2','dcded0','b3bec2','e6c8bb']

# Streaming the street must not register boards, stairs or collision cells.
# Use the same bay schedule as the playable lot and draw directly into its batch.
static func shell(a,home):
	var flat = home.address.kind == 'flat'
	var width: int = home.lot.size.x
	var finish = Estate.PLASTER[home.address.palette] if flat else 0
	for floor_index in home.address.floors:
		_shell(home,width >> 1,flat,finish,a,floor_index)
	draw(a,home,home.piece(home.ROOF,Vector2i.ZERO,0,home.address.floors-1,Vector2i(width,40)))

static func layout(home):
	var flat = home.address.kind == 'flat'
	var width: int = home.lot.size.x
	var mid = width >> 1
	var wing = 24 if flat else 15
	var finish = Estate.PLASTER[home.address.palette] if flat else 0
	for floor_index in home.address.floors:
		home.level = floor_index
		# Large continuous boards keep the construction index exact without a
		# separate piece per square metre. Only the upper decks have a shaft.
		for x in [0,width-wing]:
			home.put(home.BOARD,x,0,1,0,Vector2i(wing,16))
			home.put(home.BOARD,x,16,0,0,Vector2i(wing,24))
		var hall = 2 if flat else 0
		home.put(home.BOARD,wing,0,hall,0,Vector2i(mid-wing,40))
		home.put(home.BOARD,mid+4,0,hall,0,Vector2i(mid-wing-4,40))
		if floor_index:
			home.put(home.BOARD,mid,0,hall,0,Vector2i(4,12))
			home.put(home.BOARD,mid,20,hall,0,Vector2i(4,20))
		else:
			home.put(home.BOARD,mid,0,hall,0,Vector2i(4,40))
		if floor_index+1 < home.address.floors: home.put(home.STAIRS,mid,12,0,0,FLIGHT)
		_shell(home,mid,flat,finish,null,floor_index)
		for side in 2:
			var start = width-wing if side else 1
			var partition = width-wing-1 if side else wing
			if flat:
				_wall(home,partition,1,19,2,1)
				_wall(home,partition,28,10,2,1)
				var door = home.put(home.DOOR,partition,20,0,1 if side else 3)
				door.opened = true
				door.inscription = '%d0%d' % [floor_index+1,side+1]
				_apartment(home,start,side)
			else:
				_villa_wing(home,start,side)
	home.put(home.ROOF,0,0,home.design.roof,0,Vector2i(width,40))

static func _wall(home,x,z,length,finish,turn = 0):
	home.put(home.WALL,x,z,finish,turn,Vector2i(length,1))

# Each opening spans exactly one wall piece. Its spandrels can therefore be
# emitted as two boxes, without iterating over individual wall cells.
static func _shell(home,mid,flat,finish,a,level):
	var width = mid*2
	for side in 2:
		var x = width-1 if side else 0
		var turn = 3 if side else 1
		if flat:
			_bay(a,home,level,x,1,37,finish,turn,false)
		else:
			for run in [[1,5,false],[6,6,true],[12,16,false],[28,6,true],[34,4,false]]:
				_bay(a,home,level,x,run[0],run[1],finish,turn,run[2])
	for z in [0,FRONT]:
		var turn = 0 if z else 2
		var entrance = z == FRONT and not level
		for side in 2:
			var start = mid+4 if side else 0
			for i in (2 if flat else 1):
				_bay(a,home,level,start+i*12,z,4,finish,turn,false)
				_bay(a,home,level,start+i*12+4,z,8,finish,turn,true)
			_bay(a,home,level,start+mid-8,z,4,finish,turn,false)
		if entrance:
			var entry = home.piece(home.DOOR,Vector2i(mid-4,FRONT)) if a else home.put(home.DOOR,mid-4,FRONT)
			entry.inscription = home.address.title
			entry.opened = true
			if a: draw(a,home,entry)
		else:
			_bay(a,home,level,mid-4,z,8,finish,turn,true)

static func _bay(a,home,level,x,z,length,finish,turn,window):
	var size = Vector2i(length,1)
	var lit = (home.shop_id+level*2+x+z)%5 < 3
	if not a:
		_wall(home,x,z,length,finish,turn)
		if window: home.put(home.WINDOW,x,z,1 if lit else 2,turn,size)
		return
	var item = home.piece(home.WALL,Vector2i(x,z),turn,level,size)
	a.align_piece(item)
	var trim = Estate.BAND[home.address.palette]
	_panel(a,home,item,trim,window)
	if window:
		item.finish = 1 if lit else 2
		_window(a,home,item,trim)

static func _apartment(home,x,side):
	# The bedroom and kitchen open onto the same cross aisle. The living
	# room faces the gallery; the entry side stays clear for circulation.
	var seed = (home.shop_id+home.level+side)%3
	var bedroom = x+12 if side else x
	var kitchen = x if side else x+12
	_wall(home,x+11,1,14,0,1)
	_wall(home,bedroom+(4 if side else 0),15,7,0)
	_wall(home,kitchen+(0 if side else 6),15,5,0)
	home.put(home.BED,bedroom+(6 if side else 1),2)
	home.put(home.LAMP,bedroom+(4 if side else 5),2)
	home.put(home.CABINET,bedroom+(0 if side else 7),1)
	home.put(home.SINK,kitchen+3,1)
	home.put(home.STOVE,kitchen+7,1)
	home.put(home.FRIDGE,kitchen,1)
	home.put(home.TABLE,kitchen+4,7)
	home.put(home.CHAIR,kitchen+5,10,0,2)
	var lounge = x+12 if side else x+1
	var study = x+2 if side else x+15
	home.put(home.TV if seed != 1 else home.BOOKCASE,lounge+2,27)
	home.put(home.SOFA,lounge+1,34,0,2)
	home.put(home.PLANT,lounge+8,35)
	if seed == 2:
		home.put(home.TABLE,study,32)
		home.put(home.BENCH,study,35,0,2)
	else:
		home.put(home.DESK,study,35,0,2)
		home.put(home.CHAIR,study+1,33)
	home.put(home.PLANTER if seed == 1 else home.BOOKCASE,study,28)

static func _villa_wing(home,x,side):
	_wall(home,x+(6 if side else 0),15,8,0)
	if home.level:
		home.put(home.BED,x+2,2)
		home.put(home.LAMP,x+6,2)
		home.put(home.CABINET,x+9,1)
		home.put(home.DESK,x+4,35,0,2)
		home.put(home.CHAIR,x+5,33)
		home.put(home.BOOKCASE,x+1,28)
		home.put(home.PLANTER,x+9,35)
	elif side:
		home.put(home.FRIDGE,x,1)
		home.put(home.SINK,x+3,1)
		home.put(home.STOVE,x+7,1)
		home.put(home.CABINET,x+12,5,0,1)
		home.put(home.TABLE,x+5,30)
		home.put(home.BENCH,x+4,27)
		home.put(home.BENCH,x+4,34,0,2)
		home.put(home.PLANT,x+11,35)
	else:
		home.put(home.BOOKCASE,x+1,1)
		home.put(home.DESK,x+7,1)
		home.put(home.CHAIR,x+8,4,0,2)
		home.put(home.TV,x+4,26)
		home.put(home.SOFA,x+3,34,0,2)
		home.put(home.LAMP,x+1,35)
		home.put(home.PLANTER,x+10,35)

static func draw(a,home,item):
	a.align_piece(item)
	var trim = Estate.BAND[home.address.palette]
	if item.kind == home.WALL:
		var window = home.index.find_kind(item.rect.position,item.level,home.WINDOW)
		_panel(a,home,item,trim,window != null)
	elif item.kind == home.WINDOW:
		_window(a,home,item,trim)
	elif item.kind == home.DOOR:
		if item.rect.position.y == FRONT: _entry(a,home,item,trim)
		else: _unit_door(a,item,trim)
	elif item.kind == home.ROOF:
		_roof(a,home,trim)
	elif item.kind == home.BOARD and item.finish == 2:
		a.box(0,-.06,0,a.width,.12,a.depth,'a6b0ae')
		for i in roundi(a.depth): a.box(0,.002,i-a.depth*.5,a.width,.004,.023,'728489')
	elif item.kind == home.BED:
		a.furniture(home,item.kind)
		var color = Estate.CLOTH[(home.shop_id+item.level+item.rect.position.x)%6]
		a.box(0,.55,.28,1,.03,1.09,color)
		for i in 4: a.box((i-1.5)*.23,.569,.28,.025,.01,1.09,'f7dfbf')
	elif item.kind == home.SINK:
		a.furniture(home,item.kind)
		Estate._wash_station(a,trim)
	elif item.kind == home.SOFA:
		a.furniture(home,item.kind)
		var side = 1 if item.level%2 else -1
		var fabric = Estate.CLOTH[(home.address.palette+item.level)%6]
		a.box(side*.389,.599,.017,.313,.311,.174,fabric)
		for s in [-1,1]: a.box(side*.389+s*.107,.599,.109,.018,.309,.016,'ffe4b7')
		a.box(side*.389,.599,.111,.054,.054,.021,trim)
	elif item.kind == home.DESK:
		a.furniture(home,item.kind)
		# A gooseneck reading light over the writing pad.
		a.box(.098,.802,-.233,.193,.044,.162,trim)
		a.box(.098,1.036,-.233,.031,.443,.033,'@5b5351')
		a.box(-.022,1.241,-.233,.266,.034,.036,'@b39162')
		a.box(-.153,1.186,-.233,.155,.113,.131,trim)
		a.box(-.153,1.124,-.233,.244,.049,.171,trim)
		a.box(-.153,1.092,-.233,.21,.021,.133,'ffde8f29')
	elif item.kind == home.STAIRS: a.stairs(home)
	elif item.kind == home.BOARD: a.floorboards(item.finish)
	else: a.furniture(home,item.kind,item.finish,false,item.opened)

static func _panel(a,home,item,trim,window):
	var paint = PLASTER[home.address.palette] if item.rect.position.y in [0,FRONT] else 'e9ddc6'
	if window:
		# The trim fills the first .162 and last .13 metres of each storey.
		a.box(0,.331,0,a.width,.338,.25,paint)
		a.box(0,1.685,0,a.width,.37,.25,paint)
	else:
		a.box(0,1.016,0,a.width,1.708,.25,paint)
	a.box(0,.081,0,a.width,.162,.265,trim)
	a.box(0,1.935,0,a.width,.13,.274,'b7aa95')

static func _unit_door(a,item,trim):
	preload('res://sliding_door.gd').new().mount(a,Windows.frame(a),true,trim)
	for side in [-1,1]: a.box(side*.95,.94,0,.1,1.88,.28,'613f36')
	a.box(0,1.9,0,2.05,.2,.28,trim)
	a.box(0,.008,0,1.81,.016,.25,'bb9168')
	a.box(0,1.82,.16,.71,.29,.068,'45383a')
	Estate._letter(a,Windows.frame(a),item.inscription,0,1.82,.202,.198)
	a.box(1.17,1.16,.157,.155,.276,.064,'cec3a6')
	a.box(1.17,1.106,.197,.076,.053,.021,trim)
	a.box(0,.009,-.66,1.4,.018,.68,trim)
	for s in [-1,1]: a.box(s*.59,.021,-.66,.032,.01,.68,'dec7a4')

static func _window(a,home,item,trim):
	var front = item.rect.position.y == FRONT
	var flat = home.address.kind == 'flat'
	var mid = home.lot.size.x >> 1
	var offset = item.rect.get_center().x-mid
	var lit = item.finish == 1
	var district = home.address.palette
	var seed = home.shop_id*7+item.level*3+int(offset>0)*5+absi(offset)
	var steel = '@'+Estate.TILE[district]
	# Recess the paper shade behind the sliding sash. Keep the rear bays
	# inexpensive: a single half-drawn shade breaks up the repeated panes.
	a.box(0,1,-.046,a.width,1,.045,'ffc07587' if lit else '33465e')
	a.box((1 if seed%2 else -1)*a.width*.25,1,-.012,a.width*.5-.04,.95,.022,'df99628a' if lit else '516782')
	for s in [-1,1]:
		a.box(s*(a.width*.5-.03),1,0,.06,1,.255,'50484a')
		a.box(0,1+s*.5,0,a.width+.08,.067,.29,'72675b')
	a.box(0,1,.026,.051,1,.105,'514444')
	a.box(0,1.28,.061,a.width,.033,.044,'514444')
	if not front: return
	a.box(0,1.594,.17,a.width+.18,.072,.4,trim)
	a.box(0,1.556,.369,a.width+.18,.052,.035,steel)
	a.box(0,.42,.15,a.width+.11,.069,.353,'a49d91')
	if flat and absi(offset) == 12:
		if item.level: _gallery(a,trim,signi(offset),home.shop_id+item.level,district)
		else: Estate._mailboxes(a,trim)
	elif offset:
		_sill(a,trim,steel,seed,district)
	else:
		# Guard across the landing window, clear of the ground-floor sign.
		a.box(0,.81,.209,2.08,.05,.06,steel)
		for s in [-1,1]: a.box(s*.94,.637,.21,.039,.365,.042,steel)

static func _sill(a,trim,steel,seed,district):
	var side = 1 if seed%2 else -1
	# A gathered curtain and tie leave the brighter pane exposed.
	a.box(side*.815,.997,.027,.25,.919,.044,trim)
	a.box(side*.815,.927,.055,.256,.054,.018,'e5cc9a')
	if seed%4 == 0 and district != 1:
		# Outdoor condenser on two angle brackets, with a return pipe.
		a.box(side*.76,.682,.23,.063,.466,.077,'@b7ac92')
		for x in [-.42,.42]: a.box(x,.264,.31,.067,.061,.435,steel)
		a.box(0,.549,.333,1.12,.51,.357,'dedac6')
		a.box(-.142,.55,.516,.71,.394,.022,'455460')
		for i in 4: a.box(-.142,.419+i*.088,.536,.73,.025,.028,'@a6ada8')
		a.box(.377,.67,.52,.194,.062,.023,trim)
		a.box(.622,.465,.231,.179,.066,.071,'@b7ac92')
		return
	var pot = '925443' if district == 1 else Estate.TILE[district]
	a.box(0,.351,.274,1.56,.163,.395,pot)
	a.box(0,.444,.342,1.63,.055,.296,'c18360' if district == 1 else trim)
	a.box(0,.477,.342,1.51,.014,.244,'533c35')
	for i in 4:
		var x = (i-1.5)*.361
		var h = .133+.063*((seed+i*2)%3)
		a.box(x,.48+h*.5,.341,.346,h,.22,'516e46' if (seed+i)%2 else '859847')
		if (i+seed)%3:
			a.box(x+.04,.493+h,.396,.143,.092,.11,['f1be60','f1eabd','c2b4ec','ed91a1'][district])

static func _gallery(a,trim,side,seed,district):
	Estate._balcony(a,trim,side,seed)
	# Return the open end of the rail to the wall, opposite the divider.
	a.box(-side*1.093,.824,.543,.057,.068,.844,'@d9d4bc')
	a.box(-side*1.093,.45,.543,.044,.732,.043,trim)
	match district:
		0: # Enamel utility cupboard, with a meter and conduit.
			a.box(side*1.115,.856,.427,.1,.563,.403,'bbbeb5')
			a.box(side*1.112,.929,.64,.101,.132,.026,'39495a')
			a.box(side*1.12,1.536,.36,.041,.806,.048,'@82867e')
		1: # Hanging fern under the outer lintel.
			a.box(side*.979,1.643,.571,.443,.038,.039,'77503c')
			a.box(side*.829,1.47,.571,.019,.35,.02,'665345')
			a.box(side*.829,1.193,.571,.27,.168,.267,'b96742')
			a.box(side*.829,1.306,.571,.365,.115,.33,'678847')
			a.box(side*.954,1.159,.725,.11,.328,.088,'426d4a')
		2: # Blue windbreak tucked behind the existing pickets.
			a.box(side*.051,.5,.936,2.22,.557,.029,'597d91')
			a.box(side*.051,.722,.953,2.22,.04,.01,'95b9bf')
		3: # Cedar privacy screen beside the concrete party wall.
			for i in 4: a.box(side*1.132,.979,.323+i*.159,.045,1.71,.079,'935744')
			a.box(side*1.108,1.616,.584,.048,.053,.781,'673f37')

static func _entry(a,home,item,trim):
	var axes = Windows.frame(a)
	Windows.entrance(a,home,axes,trim,'ffe49719')
	var width = home.lot.size.x*home.CELL
	var axis = (home.lot.size.x*.5-item.rect.get_center().x)*home.CELL
	a.box(axis,-.14,-4.625,width,.28,10,'787775')
	a.box(0,-.085,.46,2.57,.166,.9,'baafa1')
	a.box(0,-.174,1.052,2.72,.145,.308,'968f84')
	a.box(0,2.043,.882,2.84,.358,.16,'55474a')
	a.box(0,2.043,.97,2.76,.295,.029,trim)
	var district = home.address.palette
	var steel = '@'+Estate.TILE[district]
	a.box(0,2.248,.882,2.996,.061,.294,steel)
	a.box(0,1.881,.984,2.806,.028,.046,'ffda823b')
	# A recessed scraper and ceramic step nosing below the vestibule.
	a.box(0,.003,.572,1.754,.012,.517,steel)
	for k in 7: a.box(0,.012,.369+k*.067,1.686,.011,.034,'@acaeaa')
	for s in [-1,1]:
		a.box(s*1.103,.003,.574,.312,.012,.502,trim)
		a.box(s*1.103,.011,.574,.19,.007,.31,'e3cfaa')
	for k in 2: a.box(0,-.098,1.124+k*.052,2.63,.012,.025,'d5bf9d')
	# Recessed call panel on the right pier, notices on the left wall.
	a.box(1.47,.914,.385,.225,.399,.047,steel)
	a.box(1.47,.997,.411,.176,.151,.019,'@b6b19f')
	for i in 3: a.box(1.47,.958+i*.04,.424,.117,.014,.012,'434346')
	a.box(1.47,.813,.424,.084,.064,.035,'f2ae5344')
	a.box(-1.804,1.069,.176,.375,.684,.087,steel)
	a.box(-1.804,1.069,.224,.329,.608,.018,'b79871')
	for i in 2:
		a.box(-1.804,.931+i*.275,.238,.25,.233,.014,'fff2c9' if i else 'bbd5d0')
		a.box(-1.824,.975+i*.275,.249,.158,.03,.011,trim)
	Estate._letter(a,axes,item.inscription,0,2.043,.997,minf(.215,2.6/item.inscription.length()))
	for side in [-1,1]:
		a.box(side*1.47,1,.19,.27,2,.35,trim)
		a.box(side*1.47,1.41,.395,.178,.338,.094,'ffe29c35')
		a.box(side*1.47,.171,.196,.324,.342,.407,steel)
		for y in [1.231,1.589]: a.box(side*1.47,y,.396,.218,.044,.129,steel)
		var pipe = axis+side*(width*.5-.24)
		var height = home.address.floors*home.RISE
		a.box(pipe,height*.5,.213,.104,height,.103,'@686e72')
		for floor_index in home.address.floors:
			a.box(pipe,.37+floor_index*home.RISE,.184,.16,.068,.214,'@a9a494')
	a.glow(0,1.6,.76,'ffd692',1.73)

static func _roof(a,home,trim):
	var y = home.RISE
	if home.address.kind == 'villa':
		var tile = Estate.TILE[home.address.palette]
		for i in 16:
			var w = 10.62-i*.65
			a.box(0,y+.055+i*.105,0,w,.11,10.42,'d4b992')
			for s in [-1,1]: a.box(s*(w*.5-.18),y+.111+i*.105,0,.391,.059,10.67,tile)
		a.box(0,y+1.73,0,.56,.151,10.79,tile)
		for s in [-1,1]:
			a.box(s*5.283,y+.047,0,.15,.118,10.72,'484346')
			a.box(0,y+.626,s*5.223,1.191,.639,.048,'543e39')
			for i in 4: a.box(0,y+.423+i*.133,s*5.26,1.067,.073,.054,tile)
			for i in 8: a.box(s*(.492+i*.65),y+1.562-i*.21,5.329,.43,.087,.106,tile)
		return
	a.box(0,y+.061,0,a.width,.122,a.depth,'606873')
	for s in [-1,1]:
		a.box(0,y+.244,s*4.902,a.width,.244,.196,'c0bba8')
		a.box(0,y+.39,s*4.902,a.width,.048,.24,trim)
		a.box(s*7.92,y+.244,0,.16,.244,9.608,'aaa599')
	a.box(0,y+.53,-1.53,2.3,.84,2,'d7ceb6')
	a.box(0,y+1,-1.53,2.55,.112,2.24,trim)
	for i in 4: a.box(0,y+.325+i*.135,-.505,1.65,.061,.081,'4a5361')
	for s in [-1,1]:
		a.box(s*3.9,y+.43,-2.22,1.43,.65,.783,'d2cec0')
		for i in 5: a.box(s*3.9,y+.25+i*.087,-1.816,1.18,.037,.043,'525961')
		a.box(s*2.15,y+.193,-2.22,2.85,.088,.178,'a8acac')
	# Give each district a distinct skyline without extra nodes or lights.
	match home.address.section:
		1: # Raised water cistern and feed line.
			for s in [-1,1]:
				a.box(3.75+s*.729,y+.379,1.46,.116,.514,1.41,'555963')
				a.box(3.75,y+1.198+s*.372,1.46,2.11,.066,1.58,'8a928f')
			a.box(3.75,y+1.192,1.46,2.06,1.14,1.53,'c1c6bd')
			a.box(4.16,y+1.803,1.46,.72,.091,.72,trim)
			a.box(2.57,y+.61,1.46,.338,.093,.094,'89958f')
			a.box(2.445,y+.365,1.46,.087,.492,.094,'89958f')
		2: # Raised planting beds shaded by a timber pergola.
			for s in [-1,1]:
				for z in [-.448,1.84]: a.box(s*1.46,y+.761,z,.108,1.29,.107,'694a3a')
				a.box(s*1.46,y+1.441,.69,.112,.104,2.56,'694a3a')
				a.box(s*1.137,y+.263,1.032,.706,.286,1.65,'a46b4e')
				for i in 3: a.box(s*1.137,y+.484+i*.034,.526+i*.508,.619,.183+i*.069,.488,'658354' if i%2 else '496c4a')
			for i in 6: a.box(0,y+1.526,-.391+i*.445,3.36,.078,.186,'9a7450')
		3: # Broadcast aerial above the stair enclosure.
			a.box(0,y+1.965,-1.53,.068,1.84,.067,'515d68')
			for i in 2:
				a.box(0,y+2.276+i*.542,-1.53,1.61,.051,.053,'969fa3')
				for j in 5: a.box((j-2)*.352,y+2.31+i*.542,-1.53,.041,.034,1.16-j*.162,'c0c5c2')
		4: # Terracotta cap over the stairwell.
			for i in 5: a.box(0,y+1.098+i*.088,-1.53,2.947-i*.514,.098,2.545-i*.399,'a85f52' if i%2 else '914e46')
			for s in [-1,1]: a.box(s*1.316,y+.548,-1.53,.102,.886,2.239,trim)
