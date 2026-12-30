extends RefCounted

const Windows = preload('res://shop_windows.gd')
const StallArt = preload('res://stall_art.gd')
const Plan = preload('res://estate_plan.gd')
const FIRST = 6
const BAKERY = 9
const PRODUCE = 10
const LAUNDRY = 11
const NORTH = 12
const PLASTER = [0,2,4,0]
const BAND = ['4e7783','597853','426599','a1564e']
const TILE = ['465364','884f42','395963','655063']
const CANVAS = [['a34332','40785b','345a89'],['954e39','6a7837','457885'],
	['865136','33735a','375699'],['993e57','547438','695381']]
const TRIM = ['497b66','416183','a65c42','963f31','16705c','256792',
	'346f81','a77637','744561','577752','ad584f','4e5781','927142','2c746a']
const CLOTH = ['b04c53','577e9d','e5aa51','638d77','87678c','ebe1bd']
const FRUIT = ['d74936','f1a13c','87b74f','945479','e8cf54']
# Columns follow Plan.TRADES: district colours stay on the parapet, each
# proprietor has their own canvas, illuminated enamel and window specialty.
const SHOP_INK = [['9e4527','973959','895121','724033'],['16765c','58782d','1e686e','566632'],
	['22668e','40529c','107c87','6b548b']]
const NEON = [['ffb347','ff9785','ffda70','ffa75b'],['8effac','d7fa74','7bffe5','ffcf57'],
	['89edff','9fbaff','67ffe5','efbaff']]

static func residential(id):
	return (id >= FIRST and id < BAKERY) or id >= NORTH

static func _number(id):
	return id-FIRST+1 if id < NORTH else id-NORTH+4

static func surface(id,level):
	if not level and not residential(id): return 0 if id == BAKERY else 2
	return 1 if (id+level)%2 else 0

# Keep both stair landings and the central aisle clear. The register starts
# south of the clerk, leaving an open cross aisle to the entrance path.
static func furnish(home):
	var id = home.shop_id
	if residential(id) or home.level:
		_flat(home,(id-FIRST)*3+home.level)
		return
	home.put(home.DESK,2,23)
	home.put(home.PLANT,1,27)
	home.put(home.SINK,1,1)
	home.put(home.BOOKCASE,17,21,0,1)
	home.put(home.BOOKCASE,17,25,0,1)
	var stall = home.address.get('stall',{})
	if not stall.is_empty():
		StallArt.furnish(home,stall.group)
		return
	match id:
		BAKERY:
			home.put(home.STOVE,5,1)
			home.put(home.FRIDGE,16,1)
			home.put(home.CHAIR,2,8)
			home.put(home.TABLE,1,10)
			home.put(home.CHAIR,2,13,0,2)
		PRODUCE:
			home.put(home.FRIDGE,5,1)
			home.put(home.TABLE,1,8)
			home.put(home.TABLE,1,12)
			home.put(home.BOOKCASE,15,1)
		LAUNDRY:
			home.put(home.CABINET,5,1)
			home.put(home.BOOKCASE,1,8,0,3)
			home.put(home.BOOKCASE,1,12,0,3)
			home.put(home.BENCH,14,1)

static func _flat(home,seed):
	var plan = (seed+home.shop_id)%3
	if home.shop_id >= NORTH: plan = 3+(_number(home.shop_id)+home.level)%4
	home.put(home.BED,1,8)
	home.put(home.LAMP,5,8)
	home.put(home.SINK,1,1)
	home.put(home.STOVE if plan != 2 else home.FRIDGE,5,1)
	home.put(home.CABINET if plan != 1 else home.BOOKCASE,15,1)
	home.put(home.PLANT,17,27)
	match plan:
		0: # Television and low seating
			home.put(home.TV,2,17)
			home.put(home.SOFA,1,25,0,2)
			home.put(home.BOOKCASE,17,21,0,1)
		1: # Writer's corner
			home.put(home.SCREEN,1,15)
			home.put(home.DESK,1,23)
			home.put(home.CHAIR,3,26,0,2)
			home.put(home.BOOKCASE,17,22,0,1)
		2: # Window garden and tea table
			home.put(home.CHAIR,2,18)
			home.put(home.TABLE,1,22)
			home.put(home.CHAIR,2,25,0,2)
			home.put(home.PLANTER,1,27)
			home.put(home.PLANTER,17,21,0,1)
		3: # Home office, with a typewriter and files
			home.put(home.BOOKCASE,1,17,0,3)
			home.put(home.DESK,1,22)
			home.put(home.CHAIR,2,25,0,2)
			home.put(home.CABINET,17,20,0,1)
		4: # Family dining room
			home.put(home.BENCH,1,17)
			home.put(home.TABLE,2,22)
			home.put(home.BENCH,1,26,0,2)
			home.put(home.FRIDGE,16,21,0,1)
		5: # Sewing room
			home.put(home.SCREEN,1,16)
			home.put(home.DESK,1,22)
			home.put(home.CHAIR,3,25,0,2)
			home.put(home.PLANTER,1,27)
			home.put(home.BOOKCASE,17,21,0,1)
		6: # Reading nook
			home.put(home.BOOKCASE,1,17,0,3)
			home.put(home.SOFA,1,26,0,2)
			home.put(home.TABLE,2,22)
			home.put(home.LAMP,16,23)

static func facade(a,home,item):
	var id = home.shop_id
	var lot = home.address
	var kind = lot.get('kind','flat' if residential(id) else 'shop')
	var district = lot.get('palette',0)
	var trim = TRIM[id-FIRST]
	if kind == 'flat': trim = BAND[district]
	elif kind == 'shop': trim = CANVAS[district][id-BAKERY]
	var side = -1 if item.rect.get_center().x < 10 else 1
	if item.level:
		Windows.upstairs(a,home,item)
		if kind == 'flat': _balcony(a,trim,side,id-FIRST+item.level*2)
		elif kind == 'villa':
			for s in [-1,1]: a.box(s*.981,1,.185,.151,1.34,.083,trim)
			a.box(0,.357,.307,1.84,.126,.34,'98644b')
			for j in 5: a.box((j-2)*.336,.473,.32,.31,.163,.25,'69834a' if j%2 else '4e7244')
		return
	var axes = Windows.frame(a)
	var brand = 0
	var tube = 'ffdf9217'
	var band = trim
	var stall = lot.get('stall',{})
	if not stall.is_empty():
		trim = StallArt.ink(stall)
		band = trim
		tube = StallArt.LIGHT[stall.group]+'14'
	elif kind == 'shop':
		var trade = id-BAKERY
		var title: String = lot.get('title',home.design.title)
		brand = Plan.TRADES[trade].find(title.substr(title.rfind('·')+1))
		trim = SHOP_INK[trade][brand]
		tube = NEON[trade][brand]+'14'
	if item.kind == home.DOOR:
		Windows.entrance(a,home,axes,trim,tube)
		var height = lot.get('floors',home.design.floors)*home.RISE
		if kind == 'villa':
			_villa(a,axes,height,trim,TILE[(district+id)%4],item.inscription)
		else:
			if not lot.is_empty(): _terrace(a,height,band,kind == 'flat')
			if not stall.is_empty():
				StallArt.sign(a,stall.group,height,trim,tube)
				_letter(a,axes,item.inscription,0,height+.175,.875,minf(.295,2.93/item.inscription.length()))
			elif kind == 'shop': _shop_sign(a,axes,id,brand,trim,tube,item.inscription)
			else:
				a.box(0,2.048,1.078,2.85,.35,.175,'484b55')
				a.box(0,2.048,1.172,2.78,.294,.03,trim)
				_letter(a,axes,item.inscription,0,2.05,1.198,minf(.21,2.62/item.inscription.length()))
		a.glow(0,1.65,.87,'b3ebff' if id == LAUNDRY else 'ffd392',1.85)
	elif not stall.is_empty():
		StallArt.window(a,home,item,axes,stall,side,trim,tube)
	elif kind == 'shop':
		Windows.display(a,home,item,axes,trim,tube)
		_shop_window(a,id,brand,side,trim,tube,item.sill*home.CELL,item.panes*home.CELL)
		if side < 0: _service_hatch(a,id,trim,tube)
	else:
		Windows.upstairs(a,home,item)
		if kind == 'flat' and side < 0: _mailboxes(a,trim)
		elif side > 0:
			a.box(.56,1,.174,.083,2,.085,'5d636a')
			for y in [.29,1.65]: a.box(.56,y,.17,.116,.051,.187,'aaa997')

# The entrance is 3.625 m forward of the lot centre. All roof pieces stay in
# that entrance's cutaway batch, including the eaves on the far side.
static func _terrace(a,h,trim,flat):
	a.box(0,h+.055,-3.625,5,.11,8,'596571')
	for z in [-7.55,.295]:
		a.box(0,h+.205,z,5,.29,.15,'b3b09f')
		a.box(0,h+.36,z,5,.048,.192,trim)
	if flat:
		# The same depth and cornice on every unit make an unbroken gallery.
		a.box(0,h+.03,.614,5,.15,1.05,'d5ceba')
		a.box(0,h+.012,1.135,5,.103,.05,trim)
		for s in [-1,1]:
			a.box(s*2.39,1,.565,.22,2,.874,'aaa898')
			a.box(s*2.39,1,1.004,.142,2,.044,trim)
		a.box(-.6,h+.445,-4.81,1.84,.69,1.53,'c2bcaa')
		a.box(-.6,h+.831,-4.81,2,.102,1.7,'414f5e')
		for i in 4: a.box(-.6,h+.33+i*.097,-4.033,1.32,.053,.035,'52606a')
	else:
		a.box(1.44,h+.4,-5.28,1.11,.6,.69,'c6c5b8')
		for i in 5: a.box(1.44,h+.211+i*.096,-4.925,.9,.054,.027,'516273')

static func _villa(a,axes,h,trim,tile,title):
	a.box(0,h+.048,-3.625,5,.096,8,'674639')
	# Two pitched tile planes and closed stepped gables under the ridge.
	for i in 12:
		a.box(0,h+.117+i*.1,-3.625,5-i*.42,.105,7.95,'e6d4b2')
	for s in [-1,1]:
		var slope = Basis(Vector3.BACK,-s*.445)
		var panel = Transform3D(slope*Basis.from_scale(Vector3(2.74,.162,8.46)),Vector3(s*1.225,h+.715,-3.625))
		a.art.transforms.append(axes*panel)
		a.art.colors.append(Color(tile))
		for i in 8:
			var x = .29+i*.30
			a.box(s*x,h+1.398-x*.477,-3.625,.109,.084,8.49,tile)
		a.box(s*2.397,h+.095,-3.625,.1,.115,8.45,'443a3a')
		a.box(s*.99,.93,.936,.107,1.86,.122,'785541')
		a.box(s*.99,.175,.936,.164,.35,.181,'a6a394')
		# Low stone planters outside the two-metre entry path.
		a.box(s*1.8,.015,1.065,1.24,.39,1.32,'918b79')
		a.box(s*1.8,.236,1.065,1.29,.068,1.39,'c2b699')
		a.box(s*1.8,.276,1.065,1.14,.025,1.25,'614538')
		for j in 3:
			var x = s*(1.439+.363*j)
			var y = .44+.055*((j+s+1)%3)
			a.box(x,y,1.13,.371,2*(y-.28),.89,'58804e' if j%2 else '3c674c')
			a.box(x,2*y-.251,1.34,.166,.095,.144,'f1c48d' if j%2 else 'd77776')
	a.box(0,h+1.351,-3.625,.248,.19,8.55,tile)
	for i in 4: a.box(0,h+.438+i*.11,.361,.712,.071,.041,'745442')
	a.box(0,-.077,.831,2.22,.15,1.157,'af9981')
	a.box(0,-.16,1.576,2.22,.095,.336,'c9bca4')
	a.box(0,1.988,.615,2.35,.118,1.17,tile)
	a.box(0,1.908,1.199,2.35,.08,.072,'c2ae88')
	a.box(0,2.143,1.09,2.05,.279,.142,trim)
	_letter(a,axes,title,0,2.143,1.174,minf(.183,1.91/title.length()))

static func _letter(a,axes,text,x,y,z,size):
	# Rasterize full street addresses: complex glyphs can have intersecting contours.
	var label = Label3D.new()
	label.font = preload('res://paper.gd').lettering()
	label.text = text
	label.font_size = 48
	label.pixel_size = size/48
	label.outline_size = 0
	label.modulate = Color('fff1bb')
	label.double_sided = false
	label.position = axes*Vector3(x,y,z)
	label.rotation.y = axes.basis.get_euler().y
	a.art.add_child(label)

static func _mailboxes(a,trim):
	a.box(0,.476,.206,.94,.608,.228,'@4d535d')
	for i in 3:
		var x = (i-1)*.304
		a.box(x,.469,.329,.29,.535,.033,'@c8c4b0')
		a.box(x,.625,.35,.223,.057,.015,'333942')
		a.box(x,.523,.35,.182,.072,.016,'fff1cb')
		a.box(x+.075,.32,.36,.056,.055,.04,'@'+trim)
		if i == 1: a.box(x,.59,.372,.154,.091,.018,'ede0b2')
	a.box(0,.792,.217,.973,.053,.298,trim)

static func _balcony(a,trim,side,seed):
	# Sashes are centred 1.125 m off axis; extend the outer edge to the party wall.
	a.box(side*.125,.015,.546,2.5,.137,.92,'bcb9a8')
	a.box(side*.125,.04,.998,2.5,.076,.043,trim)
	a.box(side*.125,.824,.97,2.5,.068,.072,'@d9d4bc')
	a.box(side*.125,.197,.97,2.5,.058,.054,'@'+trim)
	for k in 10: a.box(side*.125+(k-4.5)*.25,.489,.97,.032,.645,.032,'@'+trim)
	a.box(side*1.265,1,.67,.22,2,.654,'c4c0a9')
	a.box(side*1.265,1,1.004,.142,2,.044,trim)
	if (seed+int(side>0))%2:
		for x in [-.88,.88]:
			a.box(x,1.37,.68,.041,1.165,.043,'@687079')
			a.box(x,1.78,.409,.048,.053,.609,'@a6aaa1')
		a.box(0,1.553,.689,1.92,.034,.035,'@d3cec0')
		for i in 3:
			var x = (i-1)*.531
			var dye = CLOTH[(seed+i)%6]
			var h = .48+.083*((seed+i)%3)
			a.box(x,1.54-h*.5,.69,.326,h,.05,dye)
			if (seed+i)%2:
				a.box(x,1.411,.69,.478,.177,.06,dye)
				a.box(x,1.506,.719,.13,.069,.016,'f9e8ce')
			else:
				for y in [.057,.105]: a.box(x,1.54-h+y,.719,.326,.024,.012,'ffeec9')
			for s in [-1,1]: a.box(x+s*.119,1.549,.702,.032,.096,.066,'e5ae56')
	else:
		# Potted herbs and a quilt folded over the rail.
		for k in 3:
			var x = (k-1)*.339
			a.box(x,.215,.587,.263,.26,.271,'9c563e')
			a.box(x,.344,.587,.294,.062,.29,'d9875a')
			for j in 3:
				var y = .49+.082*((j+seed+k)%3)
				a.box(x+(j-1)*.094,y,.586,.108,2*(y-.364),.172,'819951' if j%2 else '4b7951')
		a.box(side*.34,.583,1.037,.887,.604,.062,CLOTH[seed%6])
		a.box(side*.34,.866,.969,.887,.047,.193,CLOTH[seed%6])
		for i in 4: a.box(side*.34,.359+i*.132,1.071,.881,.026,.013,'efdfbb')

static func _shop_sign(a,axes,id,brand,trim,tube,nameplate):
	var width = [3.68,4.84,4.38][id-BAKERY]
	var frame = '@593830' if id == BAKERY else '@354553'
	# Folded metal cap, recessed luminous border and a light under the drip edge.
	for s in [-1,1]: a.box(s*1.25,2.126,.318,.095,.126,.484,frame)
	a.box(0,2.214,.701,width,.524,.389,frame)
	a.box(0,2.214,.909,width-.07,.455,.034,tube)
	a.box(0,2.214,.935,width-.126,.405,.026,trim+'92')
	a.box(0,2.49,.723,width+.052,.049,.512,'@b19a79' if id == BAKERY else '@8fa4aa')
	a.box(0,1.945,.85,2.08,.031,.091,'fff3c512' if id != LAUNDRY else 'dfffff12')
	_letter(a,axes,nameplate,0,2.214,.961,minf(.303,2.34/nameplate.length()))
	for side in [-1,1]:
		match id:
			BAKERY:
				for i in 3: a.box(side*1.49+(i-1)*.081,2.203,.967,.081,.215 if i==1 else .15,.037,'ffcb6240')
				a.box(side*1.49,2.137,.985,.25,.069,.03,'d67d34')
			PRODUCE:
				a.box(side*1.31,2.214,.954,.024,.36,.025,tube)
				_letter(a,axes,'旬の野菜' if side<0 else 'くだもの',side*1.84,2.214,.962,.171)
			LAUNDRY:
				_porthole(a,side*1.694,2.214,.964,.296)
	if id == BAKERY:
		# Crown the sign with a silhouette of the pastry in the window.
		_pastry(a,brand,0,2.515,.731,2.25)
	elif id == PRODUCE:
		var lamps = 3+brand
		for i in lamps:
			var x = (float(i)/(lamps-1)-.5)*3.76
			a.box(x,2.557,.845,.049,.089,.35,frame)
			a.box(x,2.521,1.036,.213,.078,.137,'@475564')
			a.box(x,2.472,1.036,.165,.023,.096,'fff8c112')
	else:
		# Stepped bars inspired by wings, a sunrise, folded linen and dew.
		const CRESTS = [[2.16,1.44,.52],[1.25,1.12,.79],[1.69,1.69,1.69],[.81,.58,.29]]
		for k in 3:
			var span = CRESTS[brand][k]
			a.box(0,2.546+k*.071,.74,span,.071,.28,trim)
			a.box(0,2.546+k*.071,.888,span-.05,.032,.026,tube)

static func _shop_window(a,id,brand,side,trim,tube,sill,h):
	# End stays follow the existing folded awning. Keep all hems behind
	# the runoff plane (z=.958) so the glass still catches the rain.
	for s in [-1,1]:
		a.box(s*.638,1.668,.501,.041,.042,.837,'@595153')
		a.box(s*.638,1.652,.928,.059,.069,.054,'@be985f')
	if id == BAKERY:
		for i in 7:
			a.box((i-3)*.19,1.528,.922,.135,.046,.046,trim if i%2==0 else 'f5dfa9')
	elif id == PRODUCE:
		for i in 4:
			a.box((i-1.5)*.38,1.481,.921,.171,.168,.041,trim)
			a.box((i-1.5)*.38,1.417,.947,.167,.02,.012,'ffdc93')
	else:
		a.box(0,1.524,.921,1.326,.049,.055,'@364c65')
		a.box(0,1.524,.951,1.28,.021,.01,tube)
	# A narrow rain leader with brass straps on the outer pier.
	if side > 0:
		a.box(.611,.882,.189,.074,2.216,.085,'@49545f')
		for y in [.14,1.385]: a.box(.611,y,.188,.099,.046,.138,'@b39c75')
	else:
		a.box(-.599,.88,.156,.128,.317,.061,'514a4a')
		a.box(-.599,.94,.194,.094,.123,.027,'ffdf8933')
		a.box(-.599,.806,.191,.081,.053,.016,'@b9b2a3')
	for row in 2:
		var y = sill+(.035 if not row else h*.43+.019)
		var seed = brand+row+int(side>0)*2
		if row and id == BAKERY:
			for i in [-1,0,1]:
				a.box(i*.282,y+.017,.177,.271,.034,.265,'b67740')
				_pastry(a,brand,i*.282,y+.034,.177,1.0)
		elif row and id == PRODUCE:
			_vegetables(a,brand,side,y)
		elif row and id == LAUNDRY:
			_laundry_display(a,brand,side,y,trim,tube)
		else:
			_match_stock(a,id,y,.164,seed)
		for j in [-1,0,1]:
			a.box(j*.277,y-.024,.393,.161,.059,.013,'fff1c7')
			a.box(j*.277,y-.023,.402,.093,.018,.008,'bc4a32')

# Below the glass: bread pickup cubbies, a returnable fruit crate or a
# coin-operated soap dispenser. The projecting fronts stop under the sill.
static func _service_hatch(a,id,trim,tube):
	a.box(0,.109,.223,.937,.621,.209,'384451')
	a.box(0,.114,.332,.902,.568,.023,trim)
	a.box(0,.402,.342,.969,.047,.125,'bbad98')
	a.box(0,.373,.379,.849,.015,.036,tube)
	match id:
		BAKERY:
			for i in 3:
				var x = (i-1)*.291
				a.box(x,.091,.349,.268,.449,.021,'533832')
				a.box(x,.148,.364,.206,.257,.017,'df9843')
				a.box(x,.175,.379,.187,.093,.016,'f6d789')
				a.box(x,-.045,.382,.138,.029,.045,'d8b483')
		PRODUCE:
			for i in 4: a.box(0,-.099+i*.126,.361,.879,.078,.043,'be8149')
			for s in [-1,1]: a.box(s*.389,.105,.395,.068,.532,.039,'e1a662')
			a.box(0,.129,.392,.291,.178,.035,'fff3cc')
			for i in 3: a.box(0,.177-i*.047,.415,.228-i*.041,.019,.013,trim)
		LAUNDRY:
			a.box(-.114,.138,.353,.576,.36,.028,'cae1e4')
			for i in 3:
				var x = -.299+i*.186
				a.box(x,.177,.373,.134,.211,.022,CLOTH[i])
				a.box(x,.197,.391,.108,.065,.018,'fff7d4')
				a.box(x,.026,.387,.077,.045,.044,tube)
			a.box(.311,.146,.359,.162,.349,.033,'354854')
			a.box(.311,.244,.383,.107,.027,.023,'@d3c8a8')
			a.box(.311,.082,.395,.061,.069,.048,'ffa046')
			a.box(-.114,-.106,.358,.483,.086,.029,'273342')

static func _pastry(a,brand,x,y,z,size):
	match brand:
		0: # Pull-apart milk loaf
			a.box(x,y+.069*size,z,.24*size,.138*size,.18*size,'c56c30')
			for k in [-1,0,1]: a.box(x+k*.079*size,y+.157*size,z,.075*size,.071*size,.192*size,'ffbd605e')
		1: # Strawberry shortcake
			a.box(x,y+.074*size,z,.228*size,.148*size,.183*size,'efa765')
			a.box(x,y+.081*size,z,.231*size,.031*size,.186*size,'b83847')
			a.box(x,y+.164*size,z,.236*size,.035*size,.194*size,'fff3d76a')
			a.box(x,y+.211*size,z,.067*size,.062*size,.065*size,'f74739')
		2: # Butter horns
			for k in [-1,0,1]:
				var height = (.077 if k else .116)*size
				a.box(x+k*.079*size,y+height*.5,z+abs(k)*.04*size,.079*size,height,.123*size,'ee9333' if k else 'ffcf727a')
		3: # Flour-dusted rye
			a.box(x,y+.061*size,z,.239*size,.122*size,.194*size,'a75129')
			a.box(x,y+.142*size,z,.194*size,.051*size,.181*size,'db893b')
			for k in [-1,0,1]: a.box(x+k*.056*size,y+.17*size,z,.019*size,.012*size,.132*size,'ffe49e')

static func _vegetables(a,brand,side,y):
	const ROOTS = ['eca236','cb4935','e2e5b1','795276']
	a.box(0,y+.057,.177,.873,.114,.278,'97603f')
	for k in 2: a.box(0,y+.03+.061*k,.325,.888,.04,.018,'d89c56')
	for k in 6:
		var x = (k-2.5)*.141
		var top = y+.25+.034*((k+brand)%3)
		a.box(x,(top+y+.114)*.5,.183,.119,top-y-.114,.143,ROOTS[(brand+int(side>0))%4])
		a.box(x+.018*side,top+.027,.182,.081,.061,.072,'668842' if k%2 else '8fb654')

static func _laundry_display(a,brand,side,y,trim,tube):
	if side < 0:
		for s in [-1,1]:
			var x = s*.216
			a.box(x,y+.214,.145,.413,.428,.261,'d5dfda')
			a.box(x,y+.374,.282,.41,.085,.021,trim)
			a.box(x-.066,y+.374,.298,.176,.046,.013,'273647')
			a.box(x+.129,y+.374,.298,.041,.033,.014,tube)
			_porthole(a,x,y+.163,.288,.269)
	else:
		a.box(0,y+.433,.155,.91,.025,.029,'ada893')
		for i in 3:
			var x = (i-1)*.283
			var dye = CLOTH[(i+brand)%6]
			a.box(x,y+.397,.155,.027,.08,.027,'ccac7d')
			a.box(x,y+.219,.155,.179,.302,.073,dye)
			a.box(x,y+.307,.155,.254,.093,.078,dye)
			a.box(x,y+.348,.199,.074,.036,.023,'fff4d5')
			a.box(x+.047,y+.267,.196,.046,.049,.012,'e6d8c1')

static func _match_stock(a,id,y,z,seed):
	for i in 3:
		var x = (i-1)*.281
		match id:
			BAKERY:
				a.box(x,y+.024,z,.278,.048,.264,'a96739')
				var h = .121+.039*((i+seed)%3)
				a.box(x,y+.048+h*.5,z,.227,h,.213,'d47b34')
				a.box(x,y+.072+h,z,.185,.051,.176,'f3b65e')
				for j in [-1,0,1]: a.box(x+j*.056,y+.101+h,z,.023,.011,.121,'fbe0a2')
			PRODUCE:
				a.box(x,y+.044,z,.273,.087,.277,'bd854c')
				for j in 5:
					var u = x if j==4 else x-.061+.122*(j%2)
					var v = z if j==4 else z-.063+.126*(j>>1)
					var top = y+(.231 if j==4 else .138)
					a.box(u,top,v,.115,.106,.118,FRUIT[(seed+i)%5])
					if j==4: a.box(u+.019,top+.063,v,.051,.024,.044,'486e40')
			LAUNDRY:
				for j in 4:
					a.box(x,y+.032+j*.065,z,.247,.061,.232,CLOTH[(i+seed+j)%6])
					a.box(x,y+.032+j*.065,z+.118,.181,.014,.008,'eee2c7')
				a.box(x,y+.132,z,.045,.271,.25,'fff2d4')

static func draw(a,home,item) -> bool:
	var id = home.shop_id
	if item.kind == home.BED:
		a.draw_item(home,item)
		var seed = (id-FIRST)*3+item.level
		a.box(0,.55,.281,1,.029,1.09,CLOTH[seed%6])
		for i in 4:
			var p = (i-1.5)*.227
			a.box(p,.568,.281,.024,.01,1.09,'f1dab5')
			if seed%2: a.box(0,.569,.281+p,1,.012,.022,'f1dab5')
		return true
	if item.kind == home.SINK:
		a.draw_item(home,item)
		_wash_station(a,TRIM[id-FIRST])
		return true
	if id >= NORTH and item.kind == home.DESK:
		a.draw_item(home,item)
		_workbench(a,(_number(id)+item.level)%4 == 2,TRIM[id-FIRST])
		return true
	if item.level or residential(id): return false
	var stall = home.address.get('stall',{})
	if not stall.is_empty():
		if item.kind == home.DESK: _counter(a,id,stall)
		elif item.kind == home.BOOKCASE or item.kind == home.TABLE:
			StallArt.display(a,stall,item,item.kind == home.BOOKCASE)
		else: return false
	elif item.kind == home.DESK: _counter(a,id)
	elif item.kind == home.BOOKCASE:
		if id == LAUNDRY: _washers(a)
		else: _shelves(a,id,item.rect.position.y)
	elif item.kind == home.TABLE and id == PRODUCE:
		a.box(0,.26,0,.942,.52,.688,'93603d')
		for y in [.11,.27,.43]: a.box(0,y,0,.974,.113,.721,'c58b4f')
		for i in 2: _match_stock(a,id,.52,i*.331-.165,item.rect.position.y+i)
	elif item.kind == home.STOVE and id == BAKERY:
		a.box(0,.739,0,.979,1.478,.716,'6a6261')
		for y in [.432,1.084]:
			a.box(0,y,.363,.881,.512,.035,'@b8b4a5')
			a.box(0,y,.387,.754,.326,.021,'7d392b')
			a.box(0,y+.197,.421,.619,.041,.078,'@44383e')
			for i in [-1,0,1]: a.box(i*.222,y-.051,.407,.178,.151,.022,'ffab4b35')
	else: return false
	return true

static func _wash_station(a,trim):
	# A pump bottle on the drainer and a tea towel folded over a brass rail.
	a.box(.414,.923,-.231,.129,.206,.123,trim)
	a.box(.414,.932,-.166,.095,.079,.014,'f6e5bf')
	a.box(.414,1.057,-.231,.044,.068,.044,'d6d1b6')
	a.box(.38,1.098,-.231,.11,.021,.043,'f4ead1')
	for x in [-.423,-.043]: a.box(x,.544,.371,.031,.036,.078,'@b18e56')
	a.box(-.233,.544,.404,.426,.029,.032,'@e0bf87')
	a.box(-.233,.373,.411,.276,.366,.043,'f1ddbb')
	for i in 2: a.box(-.233,.23+i*.042,.436,.273,.019,.011,trim)

static func _workbench(a,sewing,trim):
	a.box(-.142,.833,0,.531,.064,.367,trim)
	if sewing:
		a.box(.033,.997,-.084,.137,.283,.159,'@363443')
		a.box(-.116,1.126,-.084,.419,.113,.166,'@454454')
		a.box(-.278,1.026,-.084,.087,.102,.132,'@333544')
		a.box(-.278,.92,-.084,.012,.111,.014,'@b8c4bd')
		a.box(-.141,1.227,-.088,.073,.094,.072,'d86f59')
		for i in 3: a.box(.316,.882+i*.051,-.111,.326,.049,.24,CLOTH[i])
	else:
		a.box(-.142,.944,-.097,.52,.166,.171,'383a42')
		a.box(-.142,1.105,-.107,.356,.224,.017,'f0e2bf')
		for j in 3:
			a.box(-.161,1.175-j*.033,-.092,.263,.01,.009,'716458')
			for i in 7: a.box(-.33+i*.061,.875,.028+j*.052,.047,.029,.042,'e5ccb2')
		a.box(.357,.902,-.126,.256,.083,.193,'a05c46')

static func _counter(a,id,stall = {}):
	var trim = TRIM[id-FIRST] if stall.is_empty() else StallArt.ink(stall)
	a.box(0,.365,0,1.186,.73,.69,trim)
	a.box(0,.759,0,1.243,.074,.746,'d2a574')
	for y in [.121,.656]: a.box(0,y,.353,1.183,.029,.021,'eac78c')
	a.box(.259,.866,0,.504,.14,.401,'d6c8a9')
	a.box(.259,.99,.083,.469,.19,.214,'ede3c8')
	a.box(.259,1,.196,.356,.096,.017,'293e45')
	for i in 5: a.box(.15+i*.055,1,.209,.031,.044,.011,'a4ffb926')
	for i in 6: a.box(.121+i*.055,.945,-.109,.043,.022,.053,'ba4934' if i==5 else '564749')
	if not stall.is_empty():
		StallArt.product(a,stall.group,-.29,.796,0,stall.item.hash())
	elif id == PRODUCE:
		a.box(-.305,.913,0,.306,.234,.275,'ac4539')
		a.box(-.305,1.044,0,.413,.042,.348,'bcc1b6')
		a.box(-.305,.919,.145,.198,.138,.018,'f3e5c3')
		a.box(-.305,.923,.158,.018,.101,.012,'362f38')
	else:
		for i in 4: a.box(-.29,.815+i*.038,0,.388,.037,.303,'bd935e' if id==BAKERY else CLOTH[i])
		a.box(-.29,.957,0,.111,.022,.317,'f1e8c6')

static func _shelves(a,id,seed):
	a.box(0,.807,-.217,.964,1.614,.051,'694231')
	for s in [-1,1]: a.box(s*.465,.807,0,.049,1.614,.484,'8b5435')
	for row in 4:
		var y = .149+row*.373
		a.box(0,y,0,.916,.052,.471,'d39155')
		_match_stock(a,id,y+.026,.036,seed+row)
	a.box(0,1.624,0,.985,.077,.49,TRIM[id-FIRST])
	a.box(0,1.58,.193,.842,.023,.059,'ffdb871d' if id==BAKERY else 'fff4ca20')
	for row in 4:
		var y = .149+row*.373
		a.box(0,y,.24,.923,.049,.023,'73452e')
		for i in [-1,0,1]:
			a.box(i*.281,y,.258,.156,.069,.017,'ffebc8')
			a.box(i*.281,y,.269,.097,.019,.01,'b74632')

static func _porthole(a,x,y,z,d):
	for k in 5:
		var w = d*[.55,.88,1,.88,.55][k]
		a.box(x,y+(k-2)*d*.2,z,w,d*.2,.027,'dce4d9')
		a.box(x,y+(k-2)*d*.15,z+.016,w*.75,d*.15,.019,'24475e')
	a.box(x-d*.113,y+d*.148,z+.029,d*.298,d*.064,.01,'91c4d4')

static func _washers(a):
	for row in 2:
		var y = row*.829
		a.box(0,y+.414,0,.968,.821,.476,'d6ded5')
		a.box(0,y+.712,.245,.938,.168,.028,'397394')
		a.box(-.203,y+.71,.266,.362,.085,.018,'243540')
		for i in 3: a.box(.128+i*.095,y+.713,.268,.057,.057,.024,'ff865329' if i==2 else 'c4e4d8')
		_porthole(a,0,y+.342,.255,.532)
		a.box(.34,y+.336,.256,.048,.206,.042,'@637681')
		for j in 3: a.box(-.284+j*.072,y+.713,.278,.041,.047,.012,'88f5d324')
		a.box(.358,y+.712,.273,.104,.099,.031,'@adb7b0')
		a.box(.358,y+.733,.293,.074,.019,.018,'2b3d4c')
		for k in 3: a.box(-.36,y+.109+k*.048,.244,.136,.019,.017,'@627282')
