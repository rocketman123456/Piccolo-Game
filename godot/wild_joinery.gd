extends RefCounted

# Local +Z is the front. Each part goes into the chunk's shared multimesh.
const WOOD = '985832'
const DARK = '57392e'
const CEDAR = 'ce8d51'
const VERMILION = 'be4327'
const GOLD = 'ebb958'
const STONE = '8b8980'
const PAPER = 'f0e4bf'
const IRON = '414049'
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
	match id:
		'木地板','缘侧','木桥':
			for i in 5: _b(0,-.046,i*.2-.4,.997,.092,.191,[CEDAR,'b87540','d49860'][i%3])
			for s in [-1,1]:
				_b(.34*s,-.135,0,.105,.095,1,DARK)
				if id=='木桥':
					_b(.45*s,.23,0,.09,.58,.11,VERMILION)
					_b(.45*s,.55,0,.12,.08,1,VERMILION)
					_b(.45*s,.61,0,.11,.06,.11,GOLD)
		'榻榻米':
			_b(0,-.05,0,1,.09,1,'cfba79')
			for s in [-1,1]: _b(.46*s,-.043,0,.075,.086,1,'476456')
			for i in 10: _b(0,-.005,i*.1-.45,.84,.008,.024,'e0cd8a')
		'石地板','石板路','碎石路':
			var n = 4 if id=='碎石路' else (2 if id=='石板路' else 1)
			var span = 1./n
			for i in n:
				for j in n: _b((i+.5)*span-.5,-.05,(j+.5)*span-.5,span-.018,.1,span-.018,[STONE,'a5a29a','77777a'][(i+j*2)%3])
		'木楼梯','石阶':
			for i in 5:
				_b(0,.1*i-.08,.4-.2*i,1,.16+.2*i,.2,WOOD if id=='木楼梯' else STONE)
				_b(0,.2*i-.02,.4-.2*i,1,.04,.212,CEDAR if id=='木楼梯' else 'b6b5a4')
		'茅草屋顶','瓦屋顶','铜屋顶': _roof(id)
		'石柱','木柱','朱柱':
			var beam = {'木柱':WOOD,'石柱':STONE,'朱柱':VERMILION}[id]
			_b(0,1.1,0,.24,2.2,.24,beam)
			_b(0,.1,0,.38,.22,.38,STONE)
			_b(0,2.06,0,.46,.14,.38,beam)
			_b(0,2.17,0,.72,.12,.43,DARK)
			if id=='朱柱': _b(0,.25,0,.27,.08,.27,GOLD)
			_b(0,.235,0,.303,.047,.31,'b7a282')
			_b(0,1.938,0,.314,.094,.31,beam)
			for s in [-1,1]: _b(.213*s,2.105,0,.117,.136,.427,STONE if id=='石柱' else CEDAR)
		'木墙','石墙','白灰墙','障子窗','格子窗','拉门','木门','屏风': _wall(id,opened)
		'栅栏门','木栅栏','木栏杆','朱栏杆','竹篱':
			var beam = VERMILION if id=='朱栏杆' else ('8e9355' if id=='竹篱' else WOOD)
			for s in [-1,1]:
				_b(.45*s,.47,0,.1,.94,.14,beam)
				_b(.45*s,.96,0,.13,.08,.17,GOLD if id=='朱栏杆' else DARK)
			if not opened:
				for h in [.28,.73]: _b(0,h,0,.99,.12,.09,beam)
				if id=='竹篱' or id.ends_with('栏杆'):
					for i in 5: _b(.16*i-.32,.5,0,.055,.52,.06,beam)
				if id=='栅栏门': _b(.28,.61,.081,.16,.14,.09,IRON)
		'火把','行灯','石灯笼','提灯','灵灯': _lamp(id,off)
		'鸟居','注连绳':
			for s in [-1,1]:
				_b(.43*s,1.12,0,.13,2.24,.17,VERMILION if id=='鸟居' else WOOD)
				_b(.43*s,.11,0,.16,.22,.21,IRON)
			if id=='鸟居':
				_b(0,1.93,0,1.32,.1,.18,VERMILION)
				_b(0,2.22,0,1.45,.17,.26,VERMILION)
				_b(0,2.35,0,1.53,.1,.31,IRON)
				_b(0,2.06,.11,.2,.29,.07,GOLD)
				_b(0,2.06,.153,.151,.235,.024,DARK)
				for s in [-1,1]:
					_b(.43*s,.081,0,.253,.162,.258,STONE)
					_b(.43*s,.238,0,.185,.045,.216,GOLD)
					_b(.65*s,2.415,0,.255,.074,.343,'53626a')
					_b(.777*s,2.45,0,.071,.075,.356,GOLD)
			else:
				for j in 7:
					var h = 1.88+absf(j-3)*.057
					_b(j*.13-.39,h,0,.14,.074,.08,'cba05b')
					if j%2:
						_b(j*.13-.39,h-.08,0,.07,.15,.025,PAPER)
						_b(j*.13-.35,h-.2,0,.065,.12,.025,PAPER)
		'鸡舍','牛棚','马厩','宠物窝','蜂箱','饲料槽','饮水槽','鸡窝','干草堆','孵化箱','稻草人': _farm(id)
		_: _room(id)
	rotate(a,k,start,turn)
	art = null

func _roof(id):
	var color = {'茅草屋顶':'b08a48','瓦屋顶':'505867','铜屋顶':'46736b'}[id]
	var edge = {'茅草屋顶':'ddba64','瓦屋顶':'747f8c','铜屋顶':'7cab91'}[id]
	_b(0,2.18,0,1,.11,1,DARK)
	for s in [-1,1]:
		for j in 4:
			var h = 2.53-j*.095
			_b(0,h,s*(.076+j*.15),1,.13,.18,color)
			var z = s*(.076+j*.15)
			match id:
				'茅草屋顶':
					for i in 8:
						var strand = posmod(i*5+j*3,7)
						_b((i-3.5)*.125,h+.068,z+s*strand*.005,.103,.036,.201+strand*.007,'c7a059' if strand<4 else edge)
				'瓦屋顶':
					for i in 5:
						_b(.2*i-.4,h+.074,z,.069,.058,.187,edge)
						if j==3: _b(.2*i-.4,h+.057,z+s*.103,.087,.078,.028,'a5a8a0')
				'铜屋顶':
					for i in 2: _b(i*.5-.25,h+.074,z,.038,.049,.186,edge)
					_b(0,h+.064,z+s*.083,.995,.024,.039,'a2805a')
		_b(0,2.19,.59*s,1,.07,.072,edge)
		for i in 3: _b((i-1)*.36,2.132,s*.502,.085,.081,.253,CEDAR)
	_b(0,2.65,0,1,.14,.18,color)
	_b(0,2.74,0,1,.042,.22,edge)

func _wall(id,opened):
	if id=='石墙':
		for j in 7:
			var n = 2+j%2
			for i in n: _b((i+.5)/n-.5,.158+j*.314,0,1./n-.014,.303,.24,[STONE,'736e69','a09e92'][(i+j)%3])
		return
	var h = 1.48 if id=='屏风' else 2.2
	for s in [-1,1]: _b(.45*s,h*.5,0,.1,h,.17,DARK)
	_b(0,h-.07,0,1,.14,.17,WOOD)
	for side in [-1,1]:
		_b(.45*side,.118,0,.124,.236,.202,IRON)
		_b(.45*side,h-.196,0,.131,.064,.195,CEDAR)
		_b(.45*side,h-.193,0,.039,.038,.219,GOLD)
	if opened:
		_b(-.36,1.03,0,.1,2.04,.42,WOOD)
		return
	if id in ['木门','木墙']:
		for i in 6: _b((i-2.5)*.137,1.03,0,.132,2.06,.104,WOOD if i%2 else CEDAR)
		for y in [.26,1.8]: _b(0,y,0,.87,.11,.15,DARK)
		if id=='木门': _b(.27,1,.095,.12,.08,.08,GOLD)
		return
	_b(0,h*.5,0,.89,h-.04,.065,'95bcc2' if id=='格子窗' else PAPER)
	_b(0,.12,0,.93,.24,.13,WOOD)
	if id=='白灰墙':
		for i in 4: _b(0,i*.105+.26,0,.94,.1,.12,WOOD)
	else:
		for i in 4: _b(.17*i-.255,h*.49,0,.024,h-.15,.095,WOOD)
		for i in 4: _b(0,h*(i+1)/5,0,.88,.033,.1,WOOD)
		if id=='拉门': _b(.35,.87,.07,.052,.19,.04,IRON)

func _lamp(id,off):
	var stone = id=='石灯笼'
	var torch = id=='火把'
	var h = .55 if id=='行灯' else 1.28
	var core = '91f6ed' if id=='灵灯' else ('ff8542' if torch else 'ffe49f')
	var beam = STONE if stone else DARK
	_b(0,.06,0,.38,.12,.38,beam)
	_b(0,(h-.2)*.5,0,.14,h-.2,.14,beam)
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
			_b(0,1.31,0,.35,.36,.34,'e1b65c')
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
				_b(.43*s,h*.5,.38,.09,h,.1,DARK)
				for j in 4: _b(.43*s,h*(j+.5)/4,0,.08,h*.15,.9,CEDAR)
				for j in 3: _b(.18*s*(j+.5),h+.24-j*.1,0,.195,.14,1.07,'80503b' if id=='马厩' else 'ae8741')
			_b(0,h+.34,0,.16,.1,1.08,DARK)
			_b(0,.048,0,.77,.096,.76,GOLD)
			if id=='鸡舍': _b(0,.55,.3,.84,.06,.09,WOOD)
			if id=='马厩': _b(0,h-.16,.43,.43,.22,.07,WOOD)
			for s in [-1,1]:
				_b(.43*s,.09,.38,.147,.18,.155,STONE)
				for j in 3: _b(s*(j+.5)*.17,h+.213-j*.098,.555,.178,.09,.055,CEDAR)
			_b(0,h-.045,.39,.99,.103,.127,DARK)
			match id:
				'马厩':
					for s in [-1,1]: _b(.143*s,h-.16,.481,.05,.054,.026,GOLD)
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
		_b(0,.35,.26*s,.92,.18,.06,frame)
		_b(.43*s,.35,0,.06,.18,.51,frame)
	_b(0,.334,0,.8,.07,.45,'639dab' if water else GOLD)

func _room(id):
	match id:
		'矮桌','木椅':
			var w = .56 if id=='木椅' else .9
			for i in [-1,1]:
				for j in [-1,1]: _b(i*w*.4,.2,.23*j,.07,.4,.07,DARK)
			_b(0,.42,0,w,.1,.63,CEDAR)
			if id=='木椅': _b(0,.68,-.27,w,.52,.08,WOOD)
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
					_b(0,.25+.36*i,.33,.18,.05,.05,GOLD)
			_b(0,.2+.36*n,0,.93,.095,.63,CEDAR)
			if id=='赛钱箱':
				for i in 6: _b(0,.627,i*.1-.25,.78,.05,.04,DARK)
			elif id=='木箱':
				for s in [-1,1]: _b(.29*s,.31,0,.055,.62,.63,IRON)
		'神龛':
			_b(0,.32,0,.77,.64,.5,WOOD)
			_b(0,.66,0,.98,.09,.64,DARK)
			_b(0,1.,0,.63,.71,.41,VERMILION)
			for s in [-1,1]:
				_b(.15*s,1.,.22,.25,.59,.05,DARK)
				_b(.06*s,1.,.26,.07,.084,.04,GOLD)
				for i in 3: _b(s*(i+.5)*.15,1.57-i*.1,0,.17,.12,.67,IRON)
			_b(0,1.67,0,.12,.11,.71,GOLD)
		'花瓶':
			_b(0,.17,0,.28,.34,.28,'426875')
			_b(0,.38,0,.15,.14,.15,'77a69c')
			for i in 3:
				_b((i-1)*.078,.54,0,.025,.34,.028,'658442')
				_b((i-1)*.1,.67+i*.065,0,.13,.1,.11,'db827c' if i%2 else PAPER)
		'手水钵':
			_basin(true)
			_b(0,.55,-.24,.09,.75,.09,'95955b')
			_b(0,.89,-.055,.09,.09,.48,'bdad5b')
			_b(0,.6,.169,.026,.5,.026,'97d6dc')
