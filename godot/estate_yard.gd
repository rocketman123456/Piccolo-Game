extends RefCounted

# Fronts face +Z. Leave a through path on both sides of the courtyard.
const Plan = preload('res://estate_plan.gd')
const WEST = Plan.CENTERS[1]+Vector2(-39,-1.5)
const EAST = Plan.CENTERS[1]+Vector2(-34,-1.5)
const LOCAL_BLOCKS = [
	Rect2(16.23,-2.17,.34,.34),
	Rect2(17.38,3.93,2.54,.44), Rect2(20.29,3.94,.32,.32),
	Rect2(17.92,6.44,2.86,1.12),
	Rect2(21.55,4.03,4.7,2.35), Rect2(22.93,7.65,2.14,.8),
	Rect2(26.99,6.04,.32,.32),
	Rect2(28.3,4.49,4.58,1.22), Rect2(33.69,4.21,3.22,2.08),
	Rect2(31.47,7.46,2.86,1.12), Rect2(35.13,7.7,2.14,.8),
	Rect2(37.74,4.39,.32,.32), Rect2(38.97,5.39,2.86,1.12),
	Rect2(42.5,3.81,1.4,.96), Rect2(42.03,7.58,2.14,.8),
	Rect2(45.29,5.84,.32,.32), Rect2(46.71,3.94,3.08,1.12),
	Rect2(50.47,5.59,2.86,1.12)]
const LOCAL_SIGHTS = {
	'团地路标':Vector2(16.4,-1.82), '自治会公告栏':Vector2(18.65,4.38),
	'樱花坛':Vector2(19.35,7.57), '自行车棚':Vector2(23.9,6.39),
	'车棚前的长椅':Vector2(24,8.46), '公园街灯':Vector2(27.15,6.37),
	'红滑梯':Vector2(30.6,5.72), '双人秋千':Vector2(35.3,6.3),
	'儿童花坛':Vector2(32.9,8.59), '公园长椅':Vector2(36.2,8.51),
	'树下花坛':Vector2(40.4,6.52), '自动贩卖机':Vector2(43.2,4.78),
	'售货机旁的长椅':Vector2(43.1,8.39), '垃圾分类站':Vector2(48.25,5.07),
	'东侧花坛':Vector2(51.9,6.72)}
const NOTES = {
	'团地路标':'去旧商街请在全局地图选择传送。面包房、果蔬店和洗衣房都在南门外。',
	'自治会公告栏':'四月号回览板：「周日早上八点，公园大扫除。请自带手套，雨天顺延。」',
	'樱花坛':'一块小木牌藏在花丛里：昭和五十一年，第一批住户合植。',
	'自行车棚':'红色自行车的前筐里放着一双小雨靴。车铃擦得亮亮的。',
	'车棚前的长椅':'木条上有两行铅笔字。「学会骑车了！」下面一行小小的：「还不会停。」',
	'公园街灯':'灯柱上的黄漆标着「朝日 02」。孩子们捉迷藏，都从这里开始数。',
	'红滑梯':'扶手露出了底下的蓝漆。滑道尽头，两行粉笔格子一直通到花坛边。',
	'双人秋千':'一高一低两块坐板。高的那块，链条往上多扣了两环。',
	'儿童花坛':'一人认领一株花。插在土里的冰棒棍上，名字都写成了平假名。',
	'公园长椅':'椅子上搁着一顶小黄帽，帽檐内侧写着「二号楼」。',
	'树下花坛':'树干上系着细绳。再过几个月，这里就会挂起夏祭的灯笼。',
	'自动贩卖机':'罐装咖啡一百一十日元。最下排的蜜柑汽水亮着红色的售罄灯。',
	'售货机旁的长椅':'扶手上有一圈浅浅的印子，刚好能放下一罐热咖啡。',
	'垃圾分类站':'周一、周四收可燃垃圾。周三收空罐和玻璃瓶，记得先冲洗干净。',
	'东侧花坛':'花坛边留着小小的猫脚印，踩过湿水泥，一直朝着洗衣房。'}

static var BLOCKS = []
static var SIGHTS = {}

static func _static_init():
	for rect in LOCAL_BLOCKS:
		BLOCKS.append(Rect2(rect.position+(WEST if rect.position.x < 37 else EAST),rect.size))
	for label in LOCAL_SIGHTS:
		var point = LOCAL_SIGHTS[label]
		SIGHTS[label] = point+(WEST if point.x < 37 else EAST)

# Move a complete group, including sloped beams, lettering, lights and shadows.
static func place(a,start: int,child: int,offset: Vector2):
	var d = Vector3(offset.x,0,offset.y)
	for i in range(start,a.transforms.size()): a.transforms[i].origin += d
	for i in range(child,a.get_child_count()): a.get_child(i).position += d

static func draw(a):
	var start = a.transforms.size()
	var child = a.get_child_count()
	_directions(a)
	_bulletin(a,18.65,4.15)
	_lamp(a,20.45,4.1,'01')
	_bed(a,19.35,7,'fff2aa')
	a.tree(19.35,7,3.7,true)
	_shelter(a,23.9,5.2)
	_bench(a,24,8.05)
	_lamp(a,27.15,6.2,'02')
	_slide(a,30.6,5.1)
	_swings(a,35.3,5.25)
	_bed(a,32.9,8.02,'ffa497')
	for i in 5: a.box(31.96+i*.47,.42,8.25,.066,.35,.023,'eac18d')
	_bench(a,36.2,8.1)
	a.box(36.72,.51,8.19,.32,.036,.26,'ec9e2d')
	a.box(36.72,.576,8.15,.23,.11,.21,'ffcb40')
	a.box(36.72,.644,8.15,.165,.04,.155,'ffdb5c')
	place(a,start,child,WEST)
	start = a.transforms.size()
	child = a.get_child_count()
	_lamp(a,37.9,4.55,'03')
	_bed(a,40.4,5.95,'b0b5f1')
	a.tree(40.4,5.95,4.4,false)
	_vending(a,43.2,4.25)
	_bench(a,43.1,7.98)
	_lamp(a,45.45,6,'04')
	_recycling(a,48.25,4.5)
	_bed(a,51.9,6.15,'fff1d7')
	a.tree(51.9,6.15,4.2,true)
	place(a,start,child,EAST)

# Sloped members share Art's instance batch. Depth spans the slide and wheel treads.
static func _beam(a,p: Vector3,q: Vector3,thickness: float,color: String,depth := 0.0):
	var axis = q-p
	var scale = Vector3(axis.length(),thickness,depth if depth else thickness)
	var basis = Basis(Quaternion(Vector3.RIGHT,axis.normalized()))*Basis.from_scale(scale)
	a.transforms.append(Transform3D(basis,(p+q)*.5))
	a.colors.append(preload('res://art.gd').pigment(color))

static func _directions(a):
	a.box(16.4,.15,-2,.32,.25,.32,'868581')
	a.box(16.4,1.31,-2,.112,2.55,.112,'@485463')
	for side in [-1,1]:
		var x = 16.4+side*.49
		var y = 2.06+side*.19
		var paint = '335d78' if side<0 else '387566'
		a.box(x,y,-1.91,1.17,.34,.075,paint)
		for i in 4: a.box(x+side*(.61+i*.05),y,-1.91,.05,.34-i*.08,.075,paint)
		a.sign_text('鳴坂商店街' if side<0 else '朝日団地',Vector3(x,y,-1.864),.19)
		a.sign_text('鳴坂商店街' if side<0 else '朝日団地',Vector3(x+side*.07,y,-1.955),.17,PI)

static func _bulletin(a,x,z):
	for side in [-1,1]:
		a.box(x+side*1.11,.16,z,.26,.27,.33,'878784')
		a.box(x+side*1.11,1.18,z,.126,2.12,.138,'@466966')
	a.box(x,1.38,z,2.24,1.32,.11,'305557')
	a.box(x,1.26,z+.06,2.05,.96,.035,'76968a')
	a.sign_text('朝日団地　自治会',Vector3(x,1.886,z+.065),.164)
	for i in 5:
		var u = x+(i-2)*.394
		var y = 1.37+.06*sin(i*4.0)
		a.box(u,y,z+.091,.35,.46,.022,['f9edca','ffd8b6','afdeea','f7f1d9','f5d7d2'][i])
		a.box(u,y+.198,z+.115,.035,.035,.026,'b73536')
		a.box(u,y+.12,z+.107,.277,.056,.01,'be513d' if i%2 else '3e607d')
		for j in 4: a.box(u,y+.028-j*.056,z+.107,.24 if j!=3 else .145,.016,.01,'68656a')
		a.box(u,.94,z+.094,.32,.14,.026,'fff0c1')
		a.box(u,.94,z+.112,.21,.026,.013,'537575')
	a.box(x,2.15,z,2.72,.11,.68,'36505c')
	for i in 17: a.box(x-1.28+i*.16,2.22,z,.042,.042,.68,'547381')
	a.box(x,2.06,z+.235,1.68,.053,.085,'fff3cb22')
	for dx in [-.862,.862]: a.box(x+dx,2.065,z+.235,.063,.085,.137,'394955')
	a.box(x,.751,z+.099,2.321,.074,.171,'c6ae80')
	for dx in [-1.048,1.048]: a.box(x+dx,1.313,z+.167,.032,1.053,.024,'@a0bcb3')
	a.box(x,.809,z+.132,2.12,.051,.049,'@9bafa8')
	a.box(x-1.009,1.309,z+.141,.047,.222,.061,'@ddb777')

static func _lamp(a,x,z,number):
	a.box(x,.17,z,.3,.29,.3,'686a6d')
	a.box(x,1.62,z,.113,3.2,.113,'@344759')
	a.box(x,.52,z,.17,.55,.17,'@405462')
	for y in [.33,.76,2.87]: a.box(x,y,z,.188,.047,.188,'@b78b50')
	a.box(x,1.52,z+.058,.16,.2,.021,'344359')
	a.sign_text(number,Vector3(x,1.52,z+.076),.105)
	a.box(x,3.12,z,.42,.13,.42,'@283e4d')
	a.box(x,3.39,z,.36,.44,.36,'ffe6a80a')
	for dx in [-.184,.184]:
		for dz in [-.184,.184]: a.box(x+dx,3.39,z+dz,.037,.48,.037,'@3e5562')
	for i in 3: a.box(x,3.64+i*.066,z,.64-i*.18,.075,.64-i*.18,'@395264')
	a.glow(x,3.26,z+.22,'ffdb9b',2.8)

static func _bed(a,x,z,bloom):
	a.box(x,.14,z,2.75,.23,1.04,'805750')
	a.box(x,.26,z,2.56,.06,.8,'563e36')
	for side in [-1,1]:
		a.box(x+side*1.32,.28,z,.167,.108,.82,'c68e67')
		for i in 8: a.box(x+(i-3.5)*.35,.28,z+side*.469,.338,.112,.16,'d49c78' if i%3 else 'b2765f')
	for i in 18:
		var u = x+(i%9-4)*.266+.046*cos(i*2.7)
		var v = z+(.226 if i<9 else -.226)+.06*sin(i*1.7)
		var h = .52+.083*cos(i*2.2)
		a.box(u,.365,v,.225,.19,.208,['558450','48734a','69974f'][i%3])
		a.box(u,.41,v,.03,h-.27,.033,'608343')
		a.box(u,h,v,.168,.063,.081,bloom)
		a.box(u,h+.009,v,.08,.065,.157,bloom)
		a.box(u,h+.05,v,.051,.032,.055,'fba541')

static func _bench(a,x,z):
	for side in [-1,1]:
		var u = x+side*.808
		a.box(u,.083,z,.173,.115,.69,'878688')
		a.box(u,.364,z,.09,.52,.096,'@365256')
		a.box(u,.393,z,.098,.078,.65,'@365256')
		a.box(u,.633,z,.097,.066,.574,'@426866')
		a.box(u,.71,z-.305,.08,.61,.08,'@3d5959')
		a.box(u,.531,z+.238,.067,.188,.078,'@365256')
		a.box(u,.676,z,.114,.045,.574,'ad774f')
	for i in 4:
		a.box(x,.46,z-.16+i*.133,2.06,.063,.12,'bc8053' if i%2 else 'd19561')
		for dx in [-.81,.81]: a.box(x+dx,.494,z-.16+i*.133,.027,.008,.027,'@645547')
	for i in 3:
		a.box(x,.62+i*.155,z-.23,2.06,.136,.079,'ac6749' if i==0 else 'c98a5b')
		for side in [-1,1]: a.box(x+side*.81,.62+i*.155,z-.185,.028,.028,.016,'@5f5141')

static func _slide(a,x,z):
	var top = x-1.05
	a.box(top,1.54,z,.84,.11,.98,'de5239')
	_beam(a,Vector3(top+.4,1.54,z),Vector3(x+1.71,.27,z),.09,'@becbd2',.86)
	a.box(x+1.955,.27,z,.52,.09,.86,'@becbd2')
	for side in [-1,1]:
		var v = z+side*.47
		a.box(top,1.16,v,.093,2.27,.092,'@4083a5')
		a.box(top,.118,v,.226,.18,.214,'868383')
		_beam(a,Vector3(top-.42,1.54,v),Vector3(x-2.2,.08,v),.097,'@3386a1')
		_beam(a,Vector3(top+.4,1.62,v),Vector3(x+1.71,.35,v),.21,'e65336',.086)
		a.box(x+1.96,.35,v,.52,.21,.086,'e65336')
		a.box(x+1.84,.151,v,.14,.25,.113,'34759a')
		for dx in [-.39,.39]: a.box(top+dx,1.87,v,.072,.742,.081,'@f2b741')
		a.box(top,2.25,v,.936,.09,.09,'@ffcb4c')
		a.box(top,1.818,v,.83,.38,.072,'e4603a')
		_beam(a,Vector3(top,1.05,v),Vector3(x+.36,1.08,v),.066,'@407592')
	for i in 6: a.box(x-2.105+i*.122,.27+i*.233,z,.16,.071,.93,'f2be57')
	for i in 8:
		var u = x-.87+(i%2)*.416
		var v = z+.98+floori(i*.5)*.405
		for side in [-1,1]:
			a.box(u+side*.19,.036,v,.022,.008,.39,'f3dfbc')
			a.box(u,.037,v+side*.19,.38,.008,.022,'f3dfbc')

static func _swings(a,x,z):
	a.box(x,2.49,z,3.18,.135,.141,'dd5833')
	for side in [-1,1]:
		var u = x+side*1.405
		for dz in [-.905,.905]:
			_beam(a,Vector3(u,.08,z+dz),Vector3(u,2.5,z),.104,'@267f88')
			a.box(u,.111,z+dz,.235,.17,.226,'838286')
		a.box(u,1,z,.104,.096,1.16,'@dfb148')
		u = x+side*.65
		var h = .51+side*.065
		a.box(u,h,z,.636,.079,.34,'b76644')
		a.box(u,h+.047,z,.64,.035,.327,'e3a765')
		for dx in [-.28,.28]:
			a.box(u+dx,2.466,z,.099,.202,.189,'@e7b755')
			_beam(a,Vector3(u+dx,h,z),Vector3(u+dx,2.41,z),.032,'@51606a')
			for i in 12: a.box(u+dx,h+.13+i*.144,z,.046,.048,.05,'@a6a9a7')

static func _shelter(a,x,z):
	a.box(x,.09,z,4.66,.13,2.3,'84878a')
	for side in [-1,1]:
		var u = x+side*2.21
		for dz in [-1,1]:
			a.box(u,1.21,z+dz,.104,2.36,.104,'@526974')
			a.box(u,.266,z+dz,.211,.26,.209,'a3a09b')
			_beam(a,Vector3(u,1.91,z+dz),Vector3(u,2.29,z+dz*.54),.069,'@647983')
		a.box(u,.75,z,.064,.077,2,'@617f85')
		a.box(x,2.326,z+side,4.7,.123,.115,'@385161')
	a.box(x,.66,z-1,4.44,.077,.074,'@637781')
	a.box(x,2.415,z,4.94,.083,2.61,'@698f99')
	for i in 25: a.box(x-2.4+i*.2,2.476,z,.043,.046,2.61,'@94b5ba')
	a.box(x,2.31,z+1.23,1.51,.28,.081,'335969')
	a.sign_text('朝日　駐輪場',Vector3(x,2.31,z+1.279),.174)
	a.box(x,2.28,z+.37,1.46,.052,.124,'dffffb16')
	for side in [-1,1]:
		a.box(x+side*2.416,2.385,z,.113,.162,2.636,'@416372')
		a.box(x+side*2.266,1.309,z-.953,.078,2.22,.074,'@889899')
		for y in [.51,1.918]: a.box(x+side*2.266,y,z-.953,.094,.063,.094,'@445867')
		a.box(x+side*1.512,2.303,z+1.074,1.255,.075,.065,'cef5fa42')
	a.box(x,2.377,z-1.272,4.806,.112,.104,'@34505e')
	for i in 6:
		var u = x-1.85+i*.74
		a.box(u,.161,z+.935,.63,.019,.094,'d7bc6d')
		a.box(u,.179,z+.935,.26,.02,.109,'d9dec9')
	a.glow(x,2.08,z+.5,'bce2ee',1.62)
	_bike(a,x-1.07,z-.58,'6097aa')
	_bike(a,x+1.01,z-.31,'d8bb6d')
	_bike(a,x-.59,z+.58,'c54639',true)

static func _bike(a,x,z,paint,boots := false):
	for side in [-1,1]:
		var u = x+side*.546
		var hub = Vector3(u,.504,z)
		a.box(u,.504,z,.083,.083,.112,'@9cabad')
		var p = hub+Vector3.RIGHT*.32
		for i in 16:
			var theta = TAU*(i+1)/16
			var q = hub+Vector3(cos(theta),sin(theta),0)*.32
			_beam(a,p,q,.047,'262e39',.058)
			if i%2: _beam(a,hub,q,.011,'@b8bdb9')
			p = q
	var rear = Vector3(x-.546,.504,z)
	var crank = Vector3(x-.08,.456,z)
	var saddle = Vector3(x-.22,1.014,z)
	var fork = Vector3(x+.425,.961,z)
	_beam(a,rear,saddle,.036,paint)
	_beam(a,rear,crank,.044,'@637479')
	_beam(a,crank,saddle,.047,paint)
	_beam(a,crank,fork,.06,paint)
	_beam(a,fork,Vector3(x+.546,.504,z),.044,paint)
	_beam(a,fork,Vector3(x+.375,1.253,z),.037,'@c3c5bb')
	a.box(x-.207,1.039,z,.254,.077,.16,'46343a')
	a.box(x-.56,.88,z,.454,.033,.166,'@a4a9a7')
	a.box(x-.771,.91,z,.071,.052,.097,'c43d2c')
	a.box(x-.08,.456,z,.17,.154,.074,'@818988')
	a.box(x-.08,.456,z,.034,.034,.36,'@b7b3ad')
	a.box(x+.375,1.253,z,.041,.042,.56,'@c0c3be')
	a.box(x+.354,1.302,z+.159,.071,.056,.068,'d1d6cc')
	a.box(x+.403,.843,z,.141,.105,.098,'5b6064')
	a.box(x+.482,.843,z,.032,.083,.088,'ffde9078')
	_beam(a,Vector3(x-.546,.504,z),Vector3(x-.724,.854,z),.021,'@91999b')
	_beam(a,Vector3(x-.546,.504,z),Vector3(x-.358,.854,z),.021,'@91999b')
	for side in [-1,1]:
		a.box(x+.315,1.253,z+side*.26,.155,.052,.05,'43353a')
		a.box(x-.08,.456,z+side*.19,.095,.042,.065,'393438')
	a.box(x+.6,.938,z,.367,.033,.31,'@657781')
	for i in 3:
		for side in [-1,1]:
			a.box(x+.6,.98+i*.085,z+side*.155,.364,.019,.018,'@94a2a1')
			a.box(x+.6+side*.178,.98+i*.085,z,.018,.019,.317,'@94a2a1')
			a.box(x+.6+(i-1)*.178,1.039,z+side*.155,.018,.245,.018,'@728184')
	if boots:
		for side in [-1,1]:
			a.box(x+.61,1.04,z+side*.07,.206,.097,.099,'de9b30')
			a.box(x+.553,1.141,z+side*.07,.11,.203,.099,'f2bb3b')
			a.box(x+.553,1.245,z+side*.07,.082,.01,.075,'815339')

static func _vending(a,x,z):
	a.box(x,.101,z,1.375,.152,.874,'838384')
	a.box(x,.992,z,1.297,1.755,.781,'b32e2b')
	a.box(x,1.876,z,1.336,.062,.803,'df4c38')
	for side in [-1,1]:
		var u = x+side*.65
		a.box(u,1.391,z,.024,.726,.528,'fff5d88c')
		a.box(u+side*.019,1.533,z,.021,.161,.536,'c93634')
		for i in 5: a.box(u+side*.018,1.137+i*.052,z,.019,.025,.412-i*.044,'42859b')
		for i in 5: a.box(u,.323+i*.051,z-.144,.022,.024,.254,'74252c')
	a.box(x,1.815,z+.437,1.283,.053,.129,'842732')
	a.box(x,1.786,z+.472,1.149,.027,.065,'f2fffe14')
	a.box(x,1.351,z+.398,1.202,.89,.047,'492f36')
	a.box(x,1.351,z+.426,1.134,.835,.026,'c6ebff48')
	var cans = ['e392314a','ba3a38a0','4182a871','eeda8f85','58996280','70403ea2']
	for row in 3:
		var y = 1.662-row*.272
		a.box(x,y-.104,z+.454,1.14,.069,.055,'496578')
		for i in 8:
			var u = x+(i-3.5)*.14
			a.box(u,y,z+.45,.091,.14,.059,cans[(row*3+i)%6])
			a.box(u,y+.074,z+.45,.093,.016,.062,'@ebf1ef')
			a.box(u,y+.014,z+.484,.082,.035,.012,'fff2bd55')
			a.box(u,y-.105,z+.487,.068,.022,.02,'ff351900' if row==2 and i==2 else '73e1ff14')
	a.sign_text('朝日サイダー',Vector3(x-.217,.742,z+.401),.114)
	a.box(x-.198,.597,z+.406,.693,.09,.04,'703038')
	a.sign_text('¥110',Vector3(x-.197,.602,z+.434),.078)
	a.box(x-.09,.535,z+.449,.921,.036,.111,'ec5640')
	a.box(x-.09,.504,z+.472,.741,.022,.037,'f6c27346')
	a.box(x+.401,.715,z+.413,.35,.307,.079,'493841')
	a.box(x+.405,.8,z+.461,.238,.046,.021,'82eb9228')
	a.box(x+.396,.697,z+.461,.191,.047,.019,'@bac4bb')
	a.box(x+.484,.614,z+.465,.067,.053,.027,'e35c32')
	a.box(x-.09,.401,z+.398,.908,.248,.04,'392c36')
	a.box(x-.09,.436,z+.425,.807,.141,.023,'606574')
	for i in 5: a.box(x+.494,.287+i*.039,z+.401,.164,.017,.024,'582c36')
	a.glow(x,1.266,z+.61,'bbdeff',1.62)

static func _recycling(a,x,z):
	a.box(x,.102,z,3.018,.15,1.061,'868586')
	for side in [-1,1]: a.box(x+side*1.398,.831,z-.41,.076,1.63,.077,'@506b6c')
	a.box(x,1.437,z-.41,2.91,.44,.084,'396967')
	a.sign_text('資源回収　毎週水曜日',Vector3(x,1.438,z-.357),.191)
	a.box(x,1.701,z-.41,3.055,.083,.37,'@53656d')
	for i in 3:
		var u = x+(i-1)*.938
		var tint = ['b3513d','416c92','427a61'][i]
		a.box(u,.567,z+.07,.818,.782,.728,'a6b2ad')
		a.box(u,.973,z+.07,.867,.112,.782,tint)
		a.box(u,1.034,z+.093,.46,.026,.247,'303944')
		a.box(u,.716,z+.44,.714,.236,.033,tint)
		a.sign_text(['可燃','カン','ビン'][i],Vector3(u,.716,z+.466),.148)
		for j in 5: a.box(u+(j-2)*.133,.392,z+.438,.047,.309,.026,'778583')
