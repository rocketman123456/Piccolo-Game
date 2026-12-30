extends RefCounted

const Blueprint = preload('res://blueprints.gd')
const Yard = preload('res://estate_yard.gd')
const TRACK = -54.0
const STATION = -75.0

# The whole line north of -49 is closed. Only the forecourt needs individual footprints.
const BLOCKS = [
	Rect2(-86.86,-37.56,2.86,1.12), Rect2(-66,-37.56,2.86,1.12),
	Rect2(-81.16,-37.16,.32,.32), Rect2(-69.16,-37.16,.32,.32),
	Rect2(-87.35,-33.54,4.7,1.88), Rect2(-66.07,-33.4,2.14,.8),
	Rect2(-81.54,-33.22,1.08,.44), Rect2(-69.68,-33.22,1.36,.44)]
const SIGHTS = {'鸣坂站出租车候车处':Vector2(-81,-32.4),'站前公交时刻表':Vector2(-69,-32.4)}
const NOTES = {
	'鸣坂站出租车候车处':'司机把晚报折成四折，夹在遮阳板下。车顶灯亮着，挡风玻璃后竖着「空车」。',
	'站前公交时刻表':'一九九六年四月改点。经商店街开往北山，首班 06:10，末班 20:35。末班车旁有人用红笔画了个圈。'}

static func draw(world):
	world.finish()
	var fence = Blueprint.new()
	fence.railing(1)
	for x in range(-127,-15,4):
		if x < -83 or x >= -67: fence.install(world,Vector2(x,-49.25))
	for x in range(-136,-8,16):
		_track_span(world,x)
	world.finish()
	_platform(world)
	for direction in [-1,1]: _coach(world,STATION+direction*9.25,direction)
	world.box(STATION,2.45,TRACK,.54,2.16,1.16,'35343c')
	world.finish()
	_forecourt(world)

static func _track_span(a,x):
	# Stepped wooded cut, open on the track side for the catenary.
	for i in 4:
		var u = x+i*4+2
		var h = 3.7+1.4*sin(u*.16)+.65*cos(u*.39)
		a.box(u,h*.5-.12,-63,4,h,7,'486451')
		a.box(u,h*.25-.1,-59.2,4,h*.5,1.5,'657853')
		a.tree(u,-57.9+.28*sin(u),h+2.2,i==1 and h<3.2)
	for i in 3: a.box(x+8,.04+i*.06,TRACK,16,.12,3.85-i*.44,['756e66','615960','4c4c51'][i])
	for side in [-1,1]:
		var z = TRACK+side*.54
		a.box(x+8,.374,z,16,.146,.073,'@814f3c')
		a.box(x+8,.455,z,16,.035,.088,'@c6c5b9')
	for i in 24:
		var u = x+(i+.5)*16/24
		a.box(u,.266,TRACK,.216,.112,2.22,'5c4034' if i%3 else '775648')
		for side in [-1,1]:
			a.box(u,.337,TRACK+side*.54,.18,.052,.29,'@403e42')
			a.box(u,.175,TRACK+side*(1.34+.31*cos(u*9)),.18,.128,.16,'88827a' if i%2 else '645f60')
		a.box(u+.31,.224,TRACK+sin(u*13),.125,.074,.21,'91897f')
	var pole = x+4
	a.box(pole,3.33,-56.6,.18,6.78,.18,'838385')
	a.box(pole,.43,-56.6,.4,.94,.4,'605b5b')
	a.box(pole,6.53,-55.12,.115,.12,3.22,'@474b55')
	Yard._beam(a,Vector3(pole,5.33,-56.6),Vector3(pole,6.5,-54.63),.085,'@575859')
	for i in 4: a.box(pole,6.42-i*.087,TRACK,.158,.054,.158,'bfd0bb')
	a.box(pole,6.16,TRACK,.054,.62,.054,'@42434b')
	a.box(pole,6.75,-56.6,.098,.19,.098,'b7c3b2')
	a.box(x+8,5.86,TRACK,16,.033,.033,'@41383c')
	a.box(x+8,6.81,-56.6,16,.032,.032,'@393944')

static func _platform(a):
	a.box(STATION,.64,-50.85,48,1.38,3.16,'655e60')
	a.box(STATION,1.39,-50.85,48,.12,3.24,'aaa49b')
	a.box(STATION,1.46,-52.34,48,.024,.15,'f7ecd3')
	for i in 48:
		var x = STATION+i-23.5
		a.box(x,1.46,-51.99,.98,.03,.31,'e7ab39')
		for j in 4: a.box(x+(j-1.5)*.22,1.48,-51.99,.125,.017,.19,'ffda62')
		if absf(x-STATION)>8: a.box(x,1.93,-49.35,.063,1.02,.075,'@465765')
	for side in [-1,1]:
		var x = STATION+side*16
		_platform_canopy(a,STATION+side*11.4)
		for y in [1.8,2.39]: a.box(x,y,-49.35,16,.074,.08,'@526272')
		for u in [x-1.07,x+1.07]: a.box(u,2.44,-49.82,.083,2,.092,'@435466')
		a.box(x,3.13,-49.82,2.47,.74,.12,'264858')
		a.box(x,2.875,-49.751,2.44,.084,.024,'e37b39')
		a.sign_text('鸣 坂',Vector3(x,3.19,-49.746),.36)
		a.sign_text('鸣 坂',Vector3(x,3.19,-49.895),.36,PI)
		a.box(x,3.53,-49.82,2.56,.084,.32,'@536375')
		a.box(x,3.466,-49.704,2.28,.052,.064,'fff2b933')
		var mark = STATION+side*21
		a.box(mark,2.86,-50,.095,2.86,.095,'@44505d')
		a.box(mark,4.26,-50,.44,.13,1.24,'@515760')
		a.box(mark,4.16,-50,.38,.078,1.16,'ffe7a428')
		a.glow(mark,4,-50,'ffdda1',2.45)

# Cantilever the rain roof from the rear rail, clear of the platform edge and wires.
static func _platform_canopy(a,x):
	for side in [-1,1]:
		var u = x+side*2.45
		a.box(u,2.79,-49.62,.136,2.68,.15,'@35515a')
		a.box(u,1.63,-49.62,.28,.36,.31,'918877')
		a.box(u,4.07,-50.73,.135,.15,2.81,'@3d505c')
		Yard._beam(a,Vector3(u,3.09,-49.62),Vector3(u,4.04,-51.35),.103,'@657c80')
		a.box(u,2.68,-49.53,.141,.32,.032,'d98536')
		a.box(x+side*1.42,4.005,-51.3,1.87,.123,.31,'@535865')
		a.box(x+side*1.42,3.926,-51.3,1.73,.051,.21,'fff7da1a')
	a.box(x,4.19,-50.72,6.64,.117,2.98,'@53717a')
	for j in 15: a.box(x+(j-7)*.466,4.268,-50.72,.048,.052,2.98,'@829795')
	a.box(x,4.14,-49.231,6.69,.206,.114,'@354756')
	a.box(x,4.176,-49.166,6.69,.043,.028,'df984a')
	a.box(x,4.131,-52.21,6.69,.155,.137,'@364952')

# Paired local electric cars. The outer ends have driving cabs; the inner ends share a gangway.
static func _coach(a,x,direction):
	a.box(x,1.29,TRACK,18,.31,2.64,'@383945')
	a.box(x,2.78,TRACK,18,2.68,2.76,'f6deae')
	a.box(x,1.83,TRACK,18.02,.76,2.78,'206261')
	a.box(x,2.31,TRACK,18.03,.105,2.79,'cb5235')
	a.box(x,4.13,TRACK,18.09,.115,2.87,'@455460')
	a.box(x,4.26,TRACK,17.98,.16,2.62,'@8d9692')
	for i in 5:
		var u = x+(i-2)*3.02
		a.box(u,.99,TRACK,1.84,.46,1.67,'@49464a')
		a.box(u,4.46,TRACK,1.6,.25,1.36,'@c1bbb2')
		for j in 6: a.box(u+(j-2.5)*.207,4.592,TRACK,.112,.028,1.08,'@505763')
	for side in [-1,1]:
		var z = TRACK+side*1.399
		for bogie in [-6.32,6.32]:
			for axle in [-.87,.87]:
				a.box(x+bogie+axle,.837,TRACK+side*.54,.73,.73,.17,'@2e3038')
			a.box(x+bogie,.936,TRACK+side*.94,2.64,.32,.223,'@4a4444')
		for offset in [-6.8,0,6.8]:
			var door = x+offset
			a.box(door,2.66,z,1.51,2.42,.065,'@505459')
			a.box(door,3.942,z+side*.043,1.63,.055,.092,'@726557')
			a.box(door,1.487,z+side*.048,1.57,.061,.115,'@d7b46a')
			a.box(door+.847,3.843,z+side*.024,.114,.092,.038,'ae342c')
			for leaf in [-1,1]:
				var u = door+leaf*.364
				a.box(u,2.66,z+side*.04,.685,2.33,.04,'@c1bcab')
				a.box(u,3.06,z+side*.068,.474,1.02,.03,'364855')
				a.box(u,3.06,z+side*.087,.39,.932,.016,'ffdb9396')
		for i in 8:
			var u = x+(i-3.5)*1.3+signf(i-3.5)*.8
			a.box(u,3.05,z,1.22,1.21,.061,'@394051')
			a.box(u,3.05,z+side*.038,1.115,1.09,.024,'ffdfa47e' if i%3 else 'ffc98698')
			a.box(u,3.21,z+side*.054,1.14,.043,.018,'@726f6a')
			a.box(u,2.61,z+side*.055,.92,.18,.02,'876250')
			a.box(u,3.523,z+side*.061,.93,.047,.014,'fff4b73c')
			for dx in [-.31,.31]:
				a.box(u+dx,3.422,z+side*.064,.019,.164,.018,'85765d')
				a.box(u+dx,3.341,z+side*.068,.095,.04,.023,'fff5cd')
		a.box(x+direction*8.28,3.01,z,.94,1.29,.053,'@384252')
		a.box(x+direction*8.28,3.17,z+side*.032,.79,.88,.027,'89a8b4')
	var nose = x+direction*9
	a.box(nose,3.11,TRACK,.076,1.35,2.57,'303644')
	a.box(nose+direction*.05,3.91,TRACK,.045,.289,.95,'31323b')
	a.sign_text('普通',Vector3(nose+direction*.083,3.91,TRACK),.211,direction*PI*.5)
	for side in [-1,1]:
		a.box(nose+direction*.046,3.11,TRACK+side*.64,.04,1.16,1.133,'739099')
		a.box(nose+direction*.026,1.92,TRACK+side*.97,.112,.29,.4,'343a41')
		a.box(nose+direction*.09,1.92,TRACK+side*.97,.047,.184,.275,'ffedbd19' if direction>0 else 'ff462635')
	if direction>0:
		var p = x-4.5
		a.box(p,4.41,TRACK,1.05,.14,1.58,'@474655')
		for side in [-1,1]:
			var elbow = Vector3(p+side*.91,5.13,TRACK)
			Yard._beam(a,Vector3(p,4.48,TRACK),elbow,.058,'@49424a')
			Yard._beam(a,elbow,Vector3(p,5.802,TRACK),.054,'@49424a')
		a.box(p,5.806,TRACK,.15,.074,1.58,'@49424a')

static func _forecourt(a):
	Yard._bed(a,-85.43,-37,'ff9b98')
	Yard._bed(a,-64.57,-37,'fff4aa')
	Yard._lamp(a,-81,-37,'01')
	Yard._lamp(a,-69,-37,'02')
	Yard._bench(a,-65,-33)
	# The rear uprights share the bench footprint; the front stays open for boarding.
	for side in [-1,1]:
		var u = -65+side*.997
		a.box(u,1.22,-33.338,.086,2.39,.086,'@356068')
		a.box(u,.16,-33.338,.131,.27,.12,'858384')
		Yard._beam(a,Vector3(u,1.83,-33.338),Vector3(u,2.368,-32.434),.064,'@527375')
	a.box(-65,2.42,-32.9,2.54,.103,1.53,'@397477')
	for j in 9: a.box(-66.2+j*.3,2.49,-32.9,.034,.041,1.52,'@72918a')
	a.box(-65,2.35,-32.147,2.57,.182,.085,'a44032')
	a.box(-65,2.339,-32.43,1.74,.065,.139,'fff0b526')
	a.box(-65,1.66,-33.34,1.97,.69,.08,'365361')
	a.box(-65,1.66,-33.291,1.84,.56,.026,'eddcbc')
	a.box(-65,1.64,-33.268,1.59,.044,.026,'b84536')
	for j in 7:
		var u = -65.78+j*.26
		a.box(u,1.64,-33.247,.091,.096,.027,'354861')
		a.box(u,1.78 if j%2 else 1.5,-33.265,.155,.053,.028,'756c60')
	_stop(a,-81,false)
	_stop(a,-69,true)
	_taxi(a,-85,-32.6)
	for side in [-1,1]:
		a.box(-85,.035,-32.6+side*1.18,5.34,.014,.09,'f2dfbc')
		a.box(-85+side*2.63,.035,-32.6,.08,.014,2.27,'f2dfbc')
		for i in 5: a.box(STATION+side*6,.035,-31.56+i*.5,.84,.014,.08,'ebbd62')

static func _stop(a,x,bus):
	var color = 'ad4032' if bus else '276264'
	a.box(x,.15,-33,.43,.24,.43,'847e77')
	a.box(x,1.27,-33,.094,2.43,.101,'@4e5660')
	a.box(x,2.22,-33,1.31 if bus else 1.06,.58,.128,color)
	a.box(x,2.51,-33,1.36 if bus else 1.08,.045,.17,'f7e7c7')
	for side in [-1,1]:
		a.sign_text('鸣坂站前' if bus else '出租车',Vector3(x,2.23,-33+side*.076),.241,0 if side>0 else PI)
	if not bus:
		a.box(x,1.53,-32.931,.58,.32,.055,'e2ac4d')
		a.box(x,1.53,-32.89,.52,.266,.035,'354653')
		a.sign_text('TAXI',Vector3(x,1.53,-32.86),.14)
		return
	a.box(x,1.3,-32.92,1.15,1.06,.104,'354753')
	a.sign_text('北山方向',Vector3(x,1.677,-32.854),.168)
	a.box(x,1.175,-32.852,1.04,.704,.041,'f5ecd3')
	for row in 6:
		var y = 1.46-row*.114
		a.box(x-.42,y,-32.82,.103,.054,.022,'b94538')
		for col in 6-row%3:
			a.box(x-.263+col*.132,y,-32.82,.083,.046,.022,'4d5362')
	a.box(x+.133,.89,-32.806,.144,.093,.016,'c43c30')
	a.box(x+.133,.89,-32.789,.094,.055,.021,'ffebba')

static func _taxi(a,x,z):
	# Yellow-and-ivory saloon with wing mirrors out on the front fenders.
	a.box(x,.61,z,4.48,.59,1.68,'e6aa39')
	a.box(x,.884,z,4.39,.146,1.65,'fcce61')
	a.box(x-.16,1.134,z,2.7,.47,1.49,'364451')
	a.box(x-.16,1.407,z,2.45,.106,1.55,'ffebbb')
	a.box(x-.16,1.524,z,.53,.19,.32,'fff2ac24')
	a.box(x-.16,1.531,z+.17,.43,.096,.024,'c04e32')
	for side in [-1,1]:
		var v = z+side*.845
		a.box(x,.704,v,4.44,.136,.024,'fff4cf')
		a.box(x,.598,v,4.44,.052,.026,'2c6a61')
		for axle in [-1.43,1.43]:
			a.box(x+axle,.341,v,.626,.454,.123,'242331')
			a.box(x+axle,.341,v,.454,.626,.118,'242331')
			a.box(x+axle,.341,v+side*.07,.326,.326,.065,'@b3b7ac')
			a.box(x+axle,.341,v+side*.112,.16,.16,.023,'@545766')
		for i in 2:
			var u = x-.78+i*1.24
			a.box(u,1.149,z+side*.747,1.13,.371,.022,'658087')
			a.box(u-.45,.837,v,.183,.048,.036,'@514748')
		a.box(x+1.64,1.035,z+side*.74,.044,.18,.044,'@4b4642')
		a.box(x+1.64,1.126,z+side*.74,.117,.122,.202,'373b46')
		a.box(x+side*2.24,.417,z,.116,.136,1.72,'@bbbcb4')
		a.box(x+side*2.25,.562,z,.058,.142,.431,'225449')
		a.box(x+2.249,.746,z+side*.584,.046,.19,.405,'fff1cc71')
		a.box(x-2.249,.74,z+side*.59,.046,.201,.42,'cc3527')
	for i in 4: a.box(x+2.251,.684+i*.049,z,.042,.023,.696,'44434a')
	a.box(x+1.21,1.055,z+.378,.05,.172,.423,'a5322d')
	a.sign_text('空车',Vector3(x+1.245,1.055,z+.378),.103,PI*.5)
