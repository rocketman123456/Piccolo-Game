extends RefCounted

const Windows = preload('res://shop_windows.gd')
const TRIM = ['42634c','9f394c','197d92','13736d','b43334','487b6d']
const FRAME = ['483629','48263c','194858','673831','493338','344c48']
const LIGHT = ['ffce71','ff8651','68fff1','55ffcf','ff6852','ffaca6']
const BLADE = ['茶','L\nP','氷','川\n口','〒','花']

static func facade(a,home,item):
	var id = home.shop_id
	var axes = Windows.frame(a)
	var trim = TRIM[id]
	var tube = LIGHT[id]+'14'
	if item.kind == home.DOOR:
		Windows.entrance(a,home,axes,trim,tube)
		if id == 3: _market(a,axes,item.inscription,home.DECK)
		else: _marquee(a,axes,item.inscription,id,trim,tube)
		return
	var side = -1 if item.rect.get_center().x < home.lot.get_center().x else 1
	Windows.display(a,home,item,axes,trim,tube)
	if id == 3:
		if side > 0: _vending(a,axes,home.DECK)
		else: _produce(a,home.DECK)
		return
	_wing(a,axes,side,id,trim,tube)
	_stall(a,id,side,trim,home.DECK)
	_samples(a,axes,id,side,item.sill*home.CELL,item.panes*home.CELL)

# Use the low masonry below the displays, leaving the sliding leaves clear.
static func _stall(a,id,side,trim,deck):
	var frame = FRAME[id]
	var y = -deck
	if id == 4:
		# Twin collection slots with raised rain lips and a recessed pickup card.
		a.box(0,y+.218,.297,.884,.436,.358,'9a2d30')
		a.box(0,y+.451,.314,.927,.045,.398,'e14938')
		for s in [-1,1]:
			a.box(s*.216,y+.338,.482,.347,.064,.024,'412d39')
			a.box(s*.216,y+.381,.5,.368,.028,.086,'ec8e60')
			a.box(s*.216,y+.184,.481,.25,.168,.019,'f9e8be')
			for i in 3: a.box(s*.216,y+.229-i*.043,.494,.17,.016,.009,trim if i==0 else frame)
		return
	if id == 5 or id == 0:
		# Cut flowers in enamel pails, or tea shoots in a slatted cedar trough.
		a.box(0,y+.056,.386,.959,.112,.49,frame)
		for j in 3:
			var x = (j-1)*.304
			var pot = '66918a' if id else 'aa643e'
			a.box(x,y+.217,.393,.254,.21,.254,pot)
			a.box(x,y+.31,.393,.283,.049,.284,'ced8c6' if id else 'dd9954')
			for k in 3:
				var u = x+(k-1)*.087
				var v = .459 if k==1 else .346
				var h = .105+.043*posmod(j+k+side,3)
				a.box(u,y+.331+h*.5,v,.104,h,.135,'87ab56' if k else '3e7757')
				if id: a.box(u,y+.348+h,v,.108,.081,.112,['f5d288','f37a83','f6e4cc'][posmod(j+side,3)])
		return
	# Returned record bins and stackable syrup crates.
	for s in [-1,1]:
		var x = s*.239
		a.box(x,y+.127,.349,.457,.254,.405,trim)
		for j in 2: a.box(x,y+.084+j*.104,.556,.395,.064,.021,frame)
		for j in 4:
			var dye = ['db6857','ffcf73','689ab3','e8e0bd'][posmod(j+side+s,4)]
			if id == 1:
				a.box(x,y+.308,.224+j*.083,.352,.108,.063,dye)
				a.box(x-.118,y+.37,.224+j*.083,.09,.022,.04,'fff0c2')
			else:
				var u = x+(j-1.5)*.097
				a.box(u,y+.289,.37,.08,.078,.08,dye)
				a.box(u,y+.345,.37,.055,.034,.055,'ffefc9')

static func _market(a,axes,title,deck):
	# Continuous backlit fascia with folded returns, diffuser and a ribbed soffit.
	a.box(0,2.204,.567,4.96,.62,.94,'243645')
	a.box(0,2.214,.577,5,.545,.96,'168e814c')
	for band in [[1.974,.049,'ffba2630'],[2.043,.044,'ffefb211'],[2.374,.084,'9dffe818'],[2.466,.034,'d6ffff09']]:
		a.box(0,band[0],.579,5.01,band[1],.981,band[2])
	a.box(0,2.5,.58,5.04,.045,1.027,'879ba8')
	for k in 8: a.box(0,1.881,.205+k*.105,4.94,.03,.099,'a0b4b6')
	for s in [-1,1]:
		a.box(s*1.21,1.859,.76,2.27,.027,.096,'fff5c509')
		a.box(s*2.4,.939,.389,.108,1.878,.27,'284753')
		a.box(s*2.4,.96,.53,.072,1.78,.025,'a2b5b5')
		a.box(s*1.115,2.215,1.084,.022,.56,.034,'d7ece1')
	a.box(0,2.217,1.079,2.18,.545,.042,'eefbe462')
	a.box(0,2.217,1.106,2.092,.468,.02,'075452c4')
	_text(a,axes,title,.21,2.218,1.129,.309)
	for k in 3:
		a.box(-.82+k*.103,2.202,1.131,.067,.177+k*.049,.02,'ffd54f15' if k==1 else '65ffd619')
	_text(a,axes,'24 OPEN',1.79,2.21,1.087,.164)
	_text(a,axes,'お弁当　酒',-1.79,2.21,1.087,.153)
	# Pole-mounted light box, visible above the sign even at a grazing angle.
	a.box(-2.136,2.956,.655,.084,1.04,.089,'303947')
	a.box(-2.136,3.22,.794,.78,.935,.21,'324958')
	a.box(-2.136,3.22,.911,.72,.883,.043,'99ffdb29')
	a.box(-2.136,3.31,.94,.675,.643,.019,'09695e9e')
	_text(a,axes,'川',-2.136,3.32,.963,.454)
	a.box(-2.136,2.89,.942,.675,.169,.023,'da612167')
	_text(a,axes,'24 H',-2.136,2.89,.968,.126)
	a.box(0,.035-deck,1.326,1.49,.016,.514,'164d4b')
	for k in 9: a.box(0,.045-deck,1.13+k*.048,1.387,.006,.021,'368977')
	a.glow(0,1.627,.802,'ffd397',1.87)
	a.glow(-1.643,1.48,.55,'fff0b5',1.13)

static func _text(a,axes,text,x,y,z,size,angle := 0.0):
	a.art.sign_text(text,axes*Vector3(x,y,z),size,axes.basis.get_euler().y+angle)

static func _marquee(a,axes,title,id,trim,tube):
	var frame = FRAME[id]
	for side in [-1,1]:
		a.box(side*.87,2.15,.397,.067,.072,.666,frame)
		a.box(side*1.003,2.18,.891,.051,.346,.026,tube)
		# Pleated paper lanterns, suspended outside the sliding door tracks.
		var x = side*1.047
		a.box(x,1.67,.677,.023,.372,.023,frame)
		for j in 7:
			var w = .178-.011*abs(j-3)
			a.box(x,1.472+j*.042,.677,w,.04,w,'ffae5422' if j%2 else 'ffe49939')
		for y in [1.442,1.755]: a.box(x,y,.677,.105,.036,.105,frame)
		a.box(x,1.384,.677,.034,.092,.033,trim)
	a.box(0,2.184,.748,2.205,.53,.238,frame)
	a.box(0,2.184,.873,2.134,.456,.026,trim+'87')
	for y in [1.964,2.405]: a.box(0,y,.892,2.115,.027,.023,tube)
	a.box(0,2.465,.739,2.22,.049,.34,'96948c')
	_text(a,axes,title,0,2.188,.913,.292)
	a.glow(0,1.61,.954,'ffbc77' if id != 2 else 'ffdb9d',2.12)

static func _wing(a,axes,side,id,trim,tube):
	var frame = FRAME[id]
	var x = -side*.054
	a.box(x,2.21,.385,.073,.083,.636,frame)
	a.box(x,2.187,.745,1.166,.474,.219,frame)
	a.box(x,2.187,.859,1.104,.408,.035,trim+'91')
	a.box(x,2.456,.735,1.197,.061,.327,'898f8a')
	for y in [2.007,2.359]: a.box(x,y,.889,1.091,.025,.024,tube)
	for k in 3:
		a.box(x+side*(.115+.12*k),2.18,.887,.076,.053+k*.063,.022,'ffd17431')
	var icon = x-side*.219
	if id == 1: _vinyl(a,icon,2.186,.896,.265,'ffbd431a')
	elif id == 2: _sundae(a,icon,2.185,.929,'ff5c63')
	else: _text(a,axes,['茶','','','米','〒','花'][id],icon,2.19,.902,.259)
	if side > 0:
		# Copper downspout and wall straps at the end of each run.
		a.box(.624,1.151,.18,.08,2.302,.082,'4d4650')
		for y in [.216,1.38,2.227]: a.box(.624,y,.173,.106,.045,.169,'b5987b')
		return
	# A projecting light box reads from both directions along the arcade.
	for y in [2.245,3.099]: a.box(-.494,y,.622,.052,.062,1.146,frame)
	a.box(-.494,2.68,1.183,.159,1.046,.473,frame)
	for y in [2.2,3.16]: a.box(-.494,y,1.183,.195,.043,.494,tube)
	a.box(-.494,2.68,1.427,.066,.88,.023,tube)
	for face in [-1,1]:
		a.box(-.494+face*.082,2.68,1.183,.026,.889,.432,tube)
		a.box(-.494+face*.103,2.68,1.183,.022,.851,.392,trim+'93')
		_text(a,axes,BLADE[id],-.494+face*.123,2.68,1.183,.299,face*PI*.5)

static func _vinyl(a,x,y,z,d,label):
	for i in 5:
		var w = d*[.56,.88,1,.88,.56][i]
		a.box(x,y+(i-2)*d*.2,z,w,d*.2,.02,'211e30')
	a.box(x,y,z+.014,d*.36,d*.36,.014,label)
	a.box(x,y,z+.025,d*.09,d*.09,.01,'3c2637')
	a.box(x-d*.28,y+d*.18,z+.013,d*.18,d*.054,.009,'9c96aa')

static func _sundae(a,x,y,z,syrup):
	a.box(x,y-.085,z,.109,.054,.09,'98dbf352')
	a.box(x,y-.042,z,.204,.056,.143,'3e98bc')
	a.box(x,y-.008,z,.232,.025,.163,'fffac031')
	a.box(x,y+.029,z,.184,.054,.138,'f8ffff4c')
	a.box(x,y+.077,z,.122,.046,.103,syrup)
	a.box(x-.037,y+.05,z+.07,.038,.058,.02,syrup)

static func _samples(a,axes,id,side,sill,h):
	const PAINT = [['668553','b57b43','a64b3b'],['d65952','597e9b','eabc56'],['fd525a','ffcf37','8acf47'],
		['b54a37','97bc59','f4a33d'],['ca4843','368795','dec372'],['ff8784','ffe087','a6a2ee']]
	for row in 2:
		var y = sill+(.036 if not row else h*.43+.02)
		if row and id == 1 and side > 0:
			a.box(0,y+.223,.153,.546,.433,.042,'ffd89d')
			a.box(0,y+.223,.182,.51,.404,.019,'414561')
			_vinyl(a,0,y+.179,.204,.244,'ff6447')
			_text(a,axes,'LIVE 96',0,y+.353,.215,.092)
			continue
		for j in 3:
			var x = (j-1)*.288
			var dye = PAINT[id][posmod(j+row+side,3)]
			var top = y+.22+.035*posmod(j+side,3)
			match id:
				0:
					a.box(x,(y+top)*.5,.183,.192,top-y,.174,dye)
					a.box(x,top+.018,.183,.155,.036,.14,'47343b')
					a.box(x,y+.118,.275,.164,.087,.014,'ffeac5')
					a.box(x,y+.128,.286,.094,.025,.011,dye)
				1:
					for k in 3: a.box(x,y+.14+k*.033,.199-.054*k,.265,.266,.038,['f3d28a','625671','aff4df'][k] if k else dye)
					_vinyl(a,x,y+.132,.232,.195,'f8b544')
				2:
					a.box(x,y+.031,.186,.247,.062,.177,'226178')
					_sundae(a,x,y+.171,.186,dye)
				4:
					a.box(x,y+.136,.143,.237,.272,.156,'bd875a')
					a.box(x,y+.136,.233,.211,.244,.03,'fff2cb')
					a.box(x+.057,y+.206,.254,.055,.059,.011,dye)
					for k in 3: a.box(x-.019,y+.138-k*.031,.254,.13-k*.021,.011,.012,'915f4a')
				5:
					a.box(x,y+.056,.17,.175,.112,.168,'b87347')
					a.box(x,y+.119,.17,.196,.03,.195,'e79c69')
					for k in 3:
						var u = x+.061*(k-1)
						var bud = top+.056 if k == 1 else top
						a.box(u,(y+.126+bud)*.5,.16,.021,bud-y-.126,.032,'507648')
						a.box(u,bud,.16,.091,.083,.092,dye)
						a.box(u,bud,.21,.036,.03,.016,'fff2ba')
			a.box(x,y-.028,.393,.155,.064,.02,'f9e5ba')
			a.box(x-.007,y-.026,.406,.088,.018,.01,'ab4930')
	if id in [1,2,4]:
		a.box(0,.273,.16,.828,.158,.047,FRAME[id])
		_text(a,axes,{1:'中古盤  ¥500',2:'かき氷  ¥200',4:'郵便・貯金'}[id],0,.273,.193,.099)

static func _produce(a,deck):
	# Wheeled delivery skid below the stacked produce boxes.
	a.box(0,-.032,.618,.998,.064,.397,'b98450')
	for s in [-1,1]:
		a.box(s*.356,-.088,.618,.127,.048,.374,'596270')
		for z in [.496,.741]:
			a.box(s*.356,-(deck+.112)*.5,z,.097,deck-.112,.133,'34303d')
			a.box(s*.356,-(deck+.112)*.5,z,.106,.066,.059,'b4afa1')
	for j in 3:
		var x = (j-1)*.322
		a.box(x,.166,.618,.313,.332,.338,'85513a')
		for y in [.073,.216,.33]: a.box(x,y,.798,.307,.061,.031,'c6854b')
		for k in 4: a.box(x-.069+.138*(k%2),.383,.531+.141*(k>>1),.131,.116,.127,'f8a32e' if j != 1 else 'b4c756')
		a.box(x,.245,.818,.164,.09,.014,'fff1bf')
		for k in 3: a.box(x-.043+k*.042,.245,.828,.024,.04,.01,'af392c')

static func _vending(a,axes,deck):
	# Two illuminated banks beneath the grocer's right-hand awning.
	for side in [-1,1]: a.box(side*.32,(.066-deck)*.5,.676,.162,.066+deck,.431,'353240')
	a.box(0,.767,.676,.963,1.414,.525,'a12f36')
	a.box(0,.767,.935,.934,1.379,.063,'df403b')
	a.box(0,1.499,.676,.973,.05,.55,'ef614d')
	a.box(0,1.111,.977,.852,.691,.04,'39273b')
	a.box(0,1.111,1.002,.787,.632,.024,'b6faff17')
	const CANS = ['ed6454','2085a4','f5a835','449471','f8f0cc','6c4e50']
	for row in 2:
		var y = .807+row*.309
		a.box(0,y,1.016,.8,.083,.045,'364360')
		a.box(0,y+.054,1.027,.798,.02,.047,'fffddd00')
		for i in 6:
			var u = (i-2.5)*.126
			a.box(u,y+.148,1.021,.086,.161,.058,CANS[(i+row*2)%6])
			a.box(u,y+.234,1.021,.079,.014,.052,'dee1df')
			a.box(u,y+.16,1.053,.068,.047,.011,'fff2c7' if i != 4 else '368da2')
			a.box(u,y,1.045,.079,.033,.018,'ff574213' if i == 5 and row == 0 else '5dddff0a')
	a.box(-.142,.585,.98,.496,.233,.04,'ae2638')
	_text(a,axes,'ラムネ',-.142,.586,1.011,.136)
	a.box(.28,.57,.985,.219,.319,.058,'333440')
	a.box(.28,.665,1.02,.169,.065,.02,'80ff9835')
	a.box(.28,.578,1.023,.122,.026,.03,'ccc4a2')
	a.box(.315,.486,1.023,.076,.078,.037,'faac32')
	a.box(0,.293,.978,.758,.191,.04,'762639')
	a.box(0,.303,1.002,.684,.141,.025,'272538')
	a.box(0,.37,1.023,.684,.034,.045,'d6d4bf')
	for i in 10: a.box(-.332+i*.074,.147,.974,.033,.057,.021,'792735')
	a.glow(0,1.11,1.153,'a6edff',1.14)
