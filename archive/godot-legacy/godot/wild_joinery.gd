extends RefCounted

# Local +Z is the front. Each part goes into the chunk's shared multimesh.
const Facilities = preload('res://data/buildings/facilities.gd')
const WOOD = '985832'
const DARK = '57392e'
const CEDAR = 'ce8d51'
const VERMILION = 'be4327'
const GOLD = 'ebb958'
const GILT = '@'+GOLD
const STONE = '8b8980'
const PAPER = 'f0e4bf'
const IRON = '414049'
const HARDWARE = '@'+IRON
var art
var origin: Vector3
var tint: String

func _b(x,y,z,w,h,d,color):
	art.box(origin.x+x,origin.y+y,origin.z+z,w,h,d,tint if tint else color)

func rotate(a,k,start,turn):
	if not turn: return
	var axis = Basis(Vector3.UP,turn*PI*.5)
	var center = Vector3(k.x,0,k.z)
	var transform = Transform3D(axis,center-axis*center)
	for i in range(start,a.transforms.size()): a.transforms[i] = transform*a.transforms[i]

func draw(a,k,y,id,turn,opened=false,off=false,color=''):
	art = a
	origin = Vector3(k.x,y,k.z)
	tint = color
	var start = a.transforms.size()
	var entry = Facilities.definition(id)
	if entry and entry.layer=='roof': _roof(id)
	elif entry and entry.shape=='thin': _wall(id,opened)
	elif entry and entry.shape=='fence': _fence(id,opened)
	elif entry and entry.action=='light': _lamp(id,off)
	elif entry and (entry.action=='animals' or id=='稻草人'): _farm(id)
	else: _piece(id)
	rotate(a,k,start,turn)
	art = null

func _fence(id,opened):
	var beam = VERMILION if id=='朱栏杆' else ('8e9355' if id=='竹篱' else WOOD)
	for s in [-1,1]:
		_b(.45*s,.46,0,.1,.92,.14,beam)
		_b(.45*s,.96,0,.1,.08,.17,GILT if id=='朱栏杆' else DARK)
	if not opened:
		for h in [.28,.73]: _b(0,h,0,.99,.12,.09,beam)
		if id=='竹篱' or id.ends_with('栏杆'):
			for i in 5: _b(.16*i-.32,.5,0,.055,.52,.06,beam)
		if id=='栅栏门': _b(.28,.61,.081,.16,.14,.09,HARDWARE)

func _piece(id):
	match id:
		'剖墙': _b(0,.13,0,1,.26,.15,WOOD)
		'草坪':
			_b(0,-.04,0,1,.08,1,'6b964a')
			for i in 7: _b((i%3-1)*.31,.03,(i*3%7-3)*.133,.037,.07,.04,'b7c863')
		'梯口':
			for side in [-1,1]: _b(.41*side,-.05,0,.18,.1,1,WOOD)
			_b(0,-.05,-.38,.64,.1,.24,CEDAR)
		'室内梯':
			for i in 10:
				_b(0,.205+i*.232,.405-i*.09,.68,.07,.145,CEDAR)
				for side in [-1,1]: _b(side*.35,.18+i*.232,.405-i*.09,.07,.232,.111,DARK)
		'庭石':
			_b(0,.17,0,.85,.34,.52,STONE)
			_b(-.06,.4,0,.55,.2,.41,'809078')
			_b(.26,.1,.27,.31,.16,.28,'686a68')
		'长椅':
			for i in 3: _b(0,.42,.145*(i-1),.94,.07,.128,CEDAR)
			for s in [-1,1]:
				_b(s*.33,.2,0,.1,.4,.37,DARK)
				_b(s*.33,.56,-.2,.075,.48,.07,WOOD)
			_b(0,.72,-.16,.93,.17,.065,CEDAR)
		'双门冰箱':
			_b(0,.82,0,.74,1.64,.64,'98b6ac')
			_b(0,.56,.34,.735,1.08,.07,'e4ece3')
			_b(0,1.38,.34,.735,.5,.07,'e4ece3')
			for h in [1.01,1.21]: _b(-.17,h,.4,.29,.054,.054,IRON)
			_b(.17,1.46,.39,.16,.18,.02,'ffc975')
		'显像管电视','微波炉':
			var tv = id=='显像管电视'
			_b(0,.185,0,.87,.37,.53,WOOD)
			_b(0,.65,0,.89,.56,.53,IRON if tv else PAPER)
			_b(-.08,.65,.28,.62,.42,.045,'6bb7cf' if tv else '35353c')
			for h in [.58,.74]: _b(.335,h,.3,.09,.09,.06,HARDWARE)
			if tv:
				_b(-.08,.515,.31,.6,.12,.025,'6a9b62')
				_b(.07,.73,.31,.11,.11,.025,GOLD)
				for i in 4: _b(-.18,.597+i*.044,.31,.32-i*.07,.044,.024,'516b86')
				for side in [-1,1]: _b(.13*side,1.075,0,.02,.29,.02,HARDWARE)
		'收音机':
			_b(0,.18,0,.73,.36,.26,'a43a31')
			for i in 6: _b(-.28+i*.055,.175,.14,.033,.245,.025,IRON)
			_b(.178,.22,.14,.29,.103,.028,PAPER)
			_b(.23,.22,.16,.02,.1,.018,DARK)
			_b(.29,.64,0,.017,.56,.017,HARDWARE)
		'被炉':
			_b(0,.11,0,.96,.22,.96,'8b3637')
			_b(0,.265,0,.825,.13,.825,'d47d50')
			for s in [-1,1]: _b(.27*s,.175,0,.055,.13,.97,PAPER)
			_b(0,.365,0,.87,.07,.87,CEDAR)
		'桧木浴桶':
			_b(0,.265,0,.88,.53,.88,CEDAR)
			for h in [.13,.41]: _b(0,h,0,.9,.053,.9,DARK)
			_b(0,.535,0,.73,.013,.73,'88ced6')
			_b(-.15,.55,.1,.26,.01,.06,PAPER)
		'电风扇':
			_b(0,.035,0,.51,.07,.44,PAPER)
			_b(0,.46,0,.059,.88,.055,STONE)
			_b(0,.88,0,.54,.54,.17,'83bec5')
			for i in 7: _b((i-3)*.08,.88,.1,.018,.54,.018,PAPER)
			_b(0,.88,.121,.14,.14,.043,'37718d')
		'木地板','缘侧','木桥':
			for i in 5: _b(0,-.046,i*.2-.4,.997,.092,.191,[CEDAR,'b87540','d49860'][i%3])
			for s in [-1,1]:
				_b(.34*s,-.135,0,.105,.095,1,DARK)
				if id=='木桥':
					_b(.45*s,.23,0,.09,.58,.11,VERMILION)
					_b(.45*s,.55,0,.1,.08,1,VERMILION)
					_b(.45*s,.61,0,.096,.06,.11,GILT)
		'榻榻米':
			_b(0,-.05,0,1,.09,1,'cfba79')
			for s in [-1,1]: _b(.46*s,-.043,0,.075,.086,.984,'476456')
			for i in 10: _b(0,-.005,i*.1-.45,.84,.008,.024,'e0cd8a')
		'石地板','石板路','碎石路':
			var n = 4 if id=='碎石路' else (2 if id=='石板路' else 1)
			var span = 1./n
			for i in n:
				for j in n: _b((i+.5)*span-.5,-.05,(j+.5)*span-.5,span-.018,.1,span-.018,[STONE,'a5a29a','77777a'][(i+j*2)%3])
		'木楼梯','石阶':
			for i in 5:
				# The cap owns the last 4 cm up to the walkable surface.
				_b(0,.1*i-.1,.4-.2*i,.98,.12+.2*i,.2,WOOD if id=='木楼梯' else STONE)
				_b(0,.2*i-.02,.4-.2*i,1,.04,.2,CEDAR if id=='木楼梯' else 'b6b5a4')
		'石柱','木柱','朱柱':
			var beam = {'木柱':WOOD,'石柱':STONE,'朱柱':VERMILION}[id]
			_b(0,1.1,0,.24,2.2,.24,beam)
			_b(0,.1,0,.38,.22,.38,STONE)
			_b(0,2.06,0,.46,.14,.38,beam)
			_b(0,2.17,0,.72,.12,.43,DARK)
			if id=='朱柱': _b(0,.25,0,.27,.08,.27,GILT)
			_b(0,.235,0,.303,.047,.31,'b7a282')
			_b(0,1.938,0,.314,.094,.31,beam)
			for s in [-1,1]: _b(.213*s,2.105,0,.117,.136,.427,STONE if id=='石柱' else CEDAR)
		'鸟居','注连绳':
			for s in [-1,1]:
				_b(.43*s,1.22,0,.13,2.04,.17,VERMILION if id=='鸟居' else WOOD)
				_b(.43*s,.11,0,.16,.22,.21,HARDWARE)
			if id=='鸟居':
				_b(0,1.93,0,1.32,.1,.18,VERMILION)
				_b(0,2.22,0,1.45,.17,.26,VERMILION)
				_b(0,2.35,0,1.53,.1,.31,HARDWARE)
				_b(0,2.06,.11,.2,.29,.07,GILT)
				_b(0,2.06,.153,.151,.235,.024,DARK)
				for s in [-1,1]:
					_b(.43*s,.066,0,.253,.192,.258,STONE)
					_b(.43*s,.238,0,.185,.045,.216,GILT)
					_b(.65*s,2.415,0,.255,.074,.343,'53626a')
					_b(.777*s,2.45,0,.071,.075,.356,GILT)
			else:
				for j in 7:
					var h = 1.88+absf(j-3)*.057
					_b(j*.13-.39,h,0,.13,.074,.08,'cba05b')
					if j%2:
						_b(j*.13-.39,h-.08,0,.07,.15,.025,PAPER)
						_b(j*.13-.35,h-.215,0,.065,.12,.025,PAPER)
		_: _room(id)

func _roof(id):
	var color = {'茅草屋顶':'b08a48','瓦屋顶':'505867','铜屋顶':'@46736b'}[id]
	var edge = {'茅草屋顶':'ddba64','瓦屋顶':'747f8c','铜屋顶':'@7cab91'}[id]
	_b(0,2.18,0,.972,.11,.91,DARK)
	for s in [-1,1]:
		for j in 4:
			var h = 2.53-j*.095
			var z = s*(.06+j*.12)
			_b(0,h,z,.996,.13,.12,color)
			match id:
				'茅草屋顶':
					for i in 8:
						var strand = posmod(i*5+j*3,7)
						_b((i-3.5)*.125,h+.068,z+s*strand*.002,.103,.036,.108+strand*.004,'c7a059' if strand<4 else edge)
				'瓦屋顶':
					for i in 5:
						_b(.2*i-.4,h+.074,z,.069,.058,.112,edge)
						if j==3: _b(.2*i-.4,h+.057,z+s*.066,.087,.078,.028,'a5a8a0')
				'铜屋顶':
					for i in 2: _b(i*.5-.25,h+.074,z,.038,.049,.112,edge)
					_b(0,h+.064,z+s*.053,.995,.024,.039,'@a2805a')
		_b(0,2.19,.472*s,.99,.07,.056,edge)
		for i in 3: _b((i-1)*.36,2.132,s*.384,.085,.081,.222,CEDAR)
	_b(0,2.655,0,.984,.13,.18,color)
	_b(0,2.741,0,1,.042,.22,edge)

func _wall(id,opened):
	if id=='石墙':
		for j in 7:
			var n = 2+j%2
			for i in n: _b((i+.5)/n-.5,.158+j*.314,0,1./n-.014,.303,.24,[STONE,'736e69','a09e92'][(i+j)%3])
		return
	var h = 1.48 if id=='屏风' else 2.2
	for s in [-1,1]: _b(.45*s,h*.5+.03,0,.1,h-.34,.17,DARK)
	_b(0,h-.07,0,1,.14,.17,WOOD)
	for side in [-1,1]:
		_b(.435*side,.118,0,.12,.236,.202,HARDWARE)
		_b(.434*side,h-.196,0,.131,.064,.195,CEDAR)
		_b(.45*side,h-.193,0,.039,.038,.219,GILT)
	if opened:
		_b(-.36,1.03,0,.1,2.04,.42,WOOD)
		return
	if id in ['木门','木墙']:
		for i in 6: _b((i-2.5)*.134,1.035,0,.13,2.05,.104,WOOD if i%2 else CEDAR)
		for y in [.26,1.8]: _b(0,y,0,.87,.11,.15,DARK)
		if id=='木门': _b(.27,1,.095,.12,.08,.08,GILT)
		return
	_b(0,h*.5,0,.89,h-.04,.065,'95bcc2' if id=='格子窗' else PAPER)
	_b(0,.12,0,.75,.24,.13,WOOD)
	if id=='白灰墙':
		for i in 4: _b(0,i*.105+.26,0,.94,.1,.12,WOOD)
	else:
		for i in 4: _b(.17*i-.255,h*.49,0,.024,h-.15,.095,WOOD)
		for i in 4: _b(0,h*(i+1)/5,0,.88,.033,.1,WOOD)
		if id=='拉门': _b(.35,.87,.07,.052,.19,.04,HARDWARE)

func _lamp(id,off):
	var stone = id=='石灯笼'
	var torch = id=='火把'
	var h = .55 if id=='行灯' else 1.28
	var core = '91f6ed' if id=='灵灯' else ('ff8542' if torch else 'ffe49f')
	var beam = STONE if stone else DARK
	_b(0,.06,0,.38,.12,.38,beam)
	_b(0,(h-.08)*.5,0,.14,h-.32,.14,beam)
	_b(0,h-.22,0,.42 if not torch else .21,.11,.42 if not torch else .21,beam)
	_b(0,h,0,.18 if torch else .33,.38,.18 if torch else .33,'756d60' if off else core)
	if not torch:
		for i in [-1,1]:
			for j in [-1,1]: _b(i*.16,h,j*.16,.041,.4,.041,VERMILION if id=='提灯' else beam)
		_b(0,h+.22,0,.54 if stone else .41,.09,.54 if stone else .41,beam)
		_b(0,h+.31,0,.23,.1,.23,beam)
	elif not off: _b(.023,h+.22,0,.1,.18,.11,GOLD)
	if not off and not tint: art.glow(origin.x,origin.y+h,origin.z,core,2.4)

func _farm(id):
	match id:
		'稻草人':
			_b(0,.64,0,.1,1.28,.1,WOOD)
			_b(0,1.05,0,.98,.13,.13,CEDAR)
			_b(0,.88,0,.44,.55,.34,'546580')
			_b(0,1.31,0,.35,.36,.36,'e1b65c')
			_b(0,1.51,0,.65,.08,.59,'c08b3b')
			_b(0,1.59,0,.38,.1,.37,GOLD)
			for s in [-1,1]: _b(.08*s,1.33,.18,.04,.045,.033,IRON)
		'干草堆','鸡窝':
			var h = .36 if id=='干草堆' else .12
			for i in 4: _b(0,(i+.5)*h*.5,0,.88-i*.07,h*.48,.76-i*.05,GOLD if i%2 else 'c79143')
			for s in [-1,1]:
				if id=='鸡窝': _b(.09*s,.29,0,.13,.16,.14,PAPER)
				else: _b(.22*s,h,0,.055,2*h+.02,.79,WOOD)
		'饮水槽','饲料槽': _basin(id=='饮水槽')
		'蜂箱','孵化箱':
			_b(0,.13,0,.59,.26,.53,DARK)
			for j in 3: _b(0,.34+j*.17,0,.77,.159,.66,GOLD if id=='蜂箱' else '8cabb2')
			_b(0,.81,0,.87,.1,.76,WOOD)
			_b(0,.36,.34,.23,.059,.05,IRON)
			_b(0,.3,.38,.34,.05,.18,CEDAR)
		_:
			var h = {'宠物窝':.62,'鸡舍':1.,'牛棚':1.73,'马厩':1.96}[id]
			_b(0,h*.5,-.43,.98,h,.1,WOOD)
			for s in [-1,1]:
				_b(.43*s,h*.5+.07,.38,.09,h-.14,.1,DARK)
				for j in 4: _b(.43*s,h*(j+.5)/4,0,.08,h*.15,.9,CEDAR)
				for j in 3: _b(.18*s*(j+.5),h+.24-j*.1,0,.18,.14,1.07,'80503b' if id=='马厩' else 'ae8741')
			_b(0,h+.34,0,.16,.1,1.08,DARK)
			_b(0,.048,0,.7,.096,.76,GOLD)
			if id=='鸡舍': _b(0,.55,.3,.84,.06,.09,WOOD)
			if id=='马厩': _b(0,h-.16,.43,.43,.22,.07,WOOD)
			for s in [-1,1]:
				_b(.43*s,.09,.38,.147,.18,.155,STONE)
				for j in 3: _b(s*(j+.5)*.17,h+.213-j*.098,.5625,.17,.09,.055,CEDAR)
			_b(0,h-.045,.39,.99,.103,.127,DARK)
			match id:
				'马厩':
					for s in [-1,1]: _b(.143*s,h-.16,.481,.05,.054,.026,GILT)
				'牛棚':
					_b(-.303,.285,.33,.21,.164,.433,WOOD)
					for j in 4: _b(-.31,.39,.19+j*.092,.174,.065,.071,'b0a353')
				'鸡舍':
					_b(.267,.25,-.24,.225,.055,.252,CEDAR)
					_b(.267,.308,-.24,.102,.097,.086,PAPER)
				'宠物窝':
					_b(0,.101,-.092,.53,.088,.45,'9a5751')

func _basin(water):
	var frame = STONE if water else WOOD
	_b(0,.15,0,.92,.3,.57,frame)
	for s in [-1,1]:
		_b(0,.37,.26*s,.92,.14,.06,frame)
		_b(.43*s,.37,0,.06,.14,.46,frame)
	_b(0,.334,0,.8,.07,.45,'639dab' if water else GOLD)

func _room(id):
	match id:
		'矮桌','木椅':
			var w = .56 if id=='木椅' else .9
			for i in [-1,1]:
				for j in [-1,1]: _b(i*w*.4,.2,.23*j,.07,.4,.07,DARK)
			_b(0,.42,0,w,.1,.63,CEDAR)
			if id=='木椅': _b(0,.705,-.27,w,.47,.08,WOOD)
			else:
				_b(.18,.49,0,.26,.04,.26,IRON)
				_b(.18,.57,0,.11,.13,.11,PAPER)
		'座垫','被褥':
			_b(0,.067,0,.76,.135,.96 if id=='被褥' else .7,'525678')
			_b(0,.132,0,.68,.023,.66,'99616d')
			if id=='被褥': _b(0,.19,-.31,.47,.15,.24,PAPER)
		'木箱','箪笥','书架','赛钱箱':
			var n = 4 if id in ['箪笥','书架'] else 1
			_b(0,.1+.18*n,0,.86,.2+.36*n,.56,DARK)
			for i in n:
				if id=='书架':
					for j in 7: _b(j*.1-.3,.25+.36*i,.28,.085,.245+.02*(j%3),.13,[PAPER,'5c7976',VERMILION,WOOD][(i+j)%4])
				else:
					_b(0,.25+.36*i,.291,.78,.325,.04,WOOD)
					_b(0,.25+.36*i,.33,.18,.05,.05,GILT)
			_b(0,.2+.36*n,0,.93,.095,.63,CEDAR)
			if id=='赛钱箱':
				for i in 6: _b(0,.627,i*.1-.25,.78,.05,.04,DARK)
			elif id=='木箱':
				for s in [-1,1]: _b(.29*s,.32,0,.055,.6,.65,HARDWARE)
		'神龛':
			_b(0,.32,0,.77,.64,.5,WOOD)
			_b(0,.66,0,.98,.09,.64,DARK)
			_b(0,1.,0,.63,.71,.41,VERMILION)
			for s in [-1,1]:
				_b(.15*s,1.,.22,.25,.58,.05,DARK)
				_b(.06*s,1.,.265,.07,.084,.04,GILT)
				for i in 3: _b(s*(i+.5)*.15,1.57-i*.1,0,.15,.12,.67,IRON)
			_b(0,1.67,0,.12,.11,.71,GILT)
		'花瓶':
			_b(0,.17,0,.28,.34,.28,'426875')
			_b(0,.38,0,.15,.14,.15,'77a69c')
			for i in 3:
				_b((i-1)*.078,.54,0,.025,.34,.028,'658442')
				_b((i-1)*.1,.67+i*.065,0,.1,.1,.11,'db827c' if i%2 else PAPER)
		'手水钵':
			_basin(true)
			_b(0,.55,-.24,.09,.75,.08,'95955b')
			_b(0,.89,-.055,.11,.09,.48,'bdad5b')
			_b(0,.6,.169,.026,.5,.026,'97d6dc')
