extends RefCounted

# All measurements are local to a construction piece, including the light anchors.
const RED = 'bd4028'
const GOLD = 'eebc62'
const GILT = '@'+GOLD
const WOOD = '653234'
const INK = '343445'
const PAPER = 'fff1cc'

# The entrance frame carries the canopy even with all surrounding roof pieces removed.
static func portico(a):
	for s in [-1,1]:
		var x = s*.952
		a.box(x,.917,.082,.16,1.834,.235,'a73625')
		a.box(x,.133,.082,.203,.266,.272,INK)
		for y in [.281,1.553]: a.box(x,y,.082,.185,.047,.265,'@d2994e')
		a.box(x,1.624,.148,.252,.099,.34,WOOD)
		a.box(x,1.718,.231,.36,.091,.49,RED)
		a.box(x,1.816,.359,.223,.111,.79,WOOD)
		a.box(x,1.815,.764,.147,.073,.023,GILT)
		a.box(x,1.897,.419,.498,.067,.674,RED)
		# Paper glows through the bronze cage, separate from the votive flames.
		var lamp = s*1.118
		a.box(lamp,1.774,.623,.03,.218,.03,'@'+INK)
		a.box(lamp,1.462,.623,.235,.339,.235,'ffb44e26')
		for y in [1.287,1.637]:
			a.box(lamp,y,.623,.287,.046,.287,'@'+INK)
			a.box(lamp,y+.012,.623,.298,.016,.298,GILT)
		for u in [-.111,.111]:
			for v in [-.111,.111]: a.box(lamp+u,1.462,.623+v,.026,.338,.026,'@'+WOOD)
		a.box(lamp,1.462,.623,.247,.025,.247,'@bd6128')
		a.box(lamp,1.228,.623,.056,.076,.056,GILT)
		a.box(lamp,1.126,.623,.065,.13,.065,RED)
	a.box(0,1.948,.449,2.89,.108,.79,WOOD)
	# Exposed rafter tails, with gilt caps beneath the projecting canopy.
	for j in range(-6,7):
		var x = j*.207
		a.box(x,2.031,.53,.098,.082,.922,'a5472b')
		a.box(x,2.031,.997,.086,.066,.022,GILT)
		a.box(x,2.031,1.012,.034,.031,.014,WOOD)
	a.box(0,1.961,.856,2.941,.042,.044,GILT)
	a.box(0,2.176,.773,2.663,.37,.446,RED)
	for i in 4:
		a.box(0,2.486-i*.031,.326+i*.232,2.92+i*.072,.104,.232,'344459')
	for i in range(-7,8):
		a.box(i*.205,2.549,.442,.069,.063,.464,'758994')
		a.box(i*.205,2.484,.906,.069,.063,.464,'758994')
		a.box(i*.205,2.421,1.13,.092,.097,.046,'b89a67')
	# Karahafu brow: a raised centre and two returning tips over the plaque.
	for j in range(-10,11):
		var x = j*.15
		var y = 2.49+.36*exp(-x*x*2.8)+.09*pow(x/1.5,6)
		a.box(x,(2.36+y)*.5,1.046,.15,y-2.36,.137,WOOD)
		a.box(x,y-.04,1.124,.15,.073,.035,'df9c48')
		a.box(x,y+.047,1.006,.15,.103,.414,'26394a')
		a.box(x,y+.113,1.008,.054,.05,.433,'809596')
		a.box(x,y+.05,1.221,.078,.081,.028,GILT)
	for j in 8:
		var angle = j*TAU/8
		a.box(.108*cos(angle),2.607+.108*sin(angle),1.145,.066,.066,.049,GILT)
	a.box(0,2.607,1.163,.101,.101,.05,'fff0ad')
	# Split, short noren: keep the middle of the walkway open.
	for i in 6:
		var x = (i-2.5)*.273
		var h = .202+.056*absf(i-2.5)
		a.box(x,1.893-h*.5,.474,.261,h,.037,'822635' if i%2 else '9c3034')
		a.box(x,1.926-h,.474,.263,.022,.046,'e3ae63')
		a.box(x,1.813,.474,.076,.076,.05,'f4ce88')
		a.box(x,1.813,.474,.035,.035,.056,'8b2831')

static func table(a,finish,preview):
	match finish:
		1,2,3,4: _offering(a,finish,preview)
		5,7: _basin(a,finish == 7)
		6: _mirror(a)
		8: _altar(a)

static func _offering(a,stage,preview):
	var broken = stage == 1
	var frame = '73605a' if broken else WOOD
	var plank = '95765c' if broken else RED
	for side in [-1,1]:
		a.box(side*.33,.085,.06,.105,.17,.49,frame)
		a.box(side*.392,.32,.06,.066,.38,.46,frame)
	a.box(0,.305,.06,.72,.34,.4,plank)
	a.box(0,.135,.06,.89,.062,.5,frame)
	a.box(0,.485,.06,.76,.035,.405,INK)
	for i in 8:
		if broken and i in [2,5]: continue
		a.box((i-3.5)*.098,.522,.06,.055,.04,.42,'a38a68' if broken else 'de9551')
	for side in [-1,1]: a.box(0,.516,.06+side*.243,.92,.085,.064,frame)
	if broken:
		for i in 4: a.box(.05+.033*(i%2),.425-i*.069,.266,.046,.073,.02,'43333b')
		for i in [0,2,3,5]:
			a.box((i-2.5)*.119,.193,.271,.089,.046+.037*(i%3),.026,'646345')
		a.box(-.22,.385,.271,.164,.069,.026,'604942')
		a.box(-.22,.385,.291,.044,.042,.019,'a58950')
		return
	for side in [-1,1]:
		a.box(side*.388,.516,.31,.082,.089,.055,GILT)
		a.box(side*.331,.322,.268,.047,.318,.029,WOOD)
		for h in [.213,.427]:
			a.box(side*.331,h,.288,.123,.061,.022,'bf7938')
			a.box(side*.331,h,.307,.037,.035,.019,GILT)
		for h in [.25,.362]: a.box(side*.222,h,.264,.174,.012,.017,'862f28')
	for i in range(-2,3): a.box(0,.308+i*.044,.267,.27-abs(i)*.088,.044,.02,GILT)
	a.box(0,.308,.28,.073,.072,.014,RED)
	if stage < 3: return
	for side in [-1,1]: a.box(side*.39,.836,-.276,.083,1.672,.09,RED)
	a.box(0,1.65,-.276,.97,.098,.13,WOOD)
	a.box(0,1.518,-.276,.166,.173,.16,GILT)
	a.box(0,1.433,-.276,.22,.053,.21,'@cd853c')
	a.box(0,1.481,-.276,.183,.025,.183,'@ffdd8a')
	a.box(0,1.445,-.276,.029,.086,.224,WOOD)
	for side in [-1,1]:
		a.box(side*.39,.123,-.276,.115,.246,.123,INK)
		a.box(side*.39,1.581,-.276,.121,.052,.141,GILT)
	for i in 10: a.box(0,1.38-i*.059,-.276,.06,.06,.06,PAPER if i%2 else RED)
	a.box(0,.773,-.276,.1,.084,.097,GILT)
	a.box(0,.683,-.276,.12,.113,.112,RED)
	if stage == 4:
		for side in [-1,1]:
			var x = side*.25
			a.box(x,1.516,-.276,.024,.18,.024,GILT)
			a.box(x,1.303,-.276,.166,.236,.166,'ffbd5200')
			for u in [-.078,.078]:
				for v in [-.078,.078]: a.box(x+u,1.303,-.276+v,.018,.236,.018,WOOD)
			a.box(x,1.303,-.276,.176,.019,.176,'d57a2c')
			a.box(x,1.129,-.276,.054,.067,.054,GILT)
			for y in [1.18,1.426]: a.box(x,y,-.276,.187,.04,.187,INK)
			if not preview: a.glow(x,1.3,-.17,'ffac42',.72)

static func _basin(a,well):
	a.box(0,.075,0,.88,.15,.67,'596173')
	a.box(0,.296,0,.79,.32,.57,'747b86')
	a.box(0,.485,0,.92,.11,.69,'465069')
	a.box(0,.55,0,.82,.032,.61,'6fdbff40' if well else '68b5ba')
	for side in [-1,1]:
		a.box(0,.582,side*.303,.95,.148,.101,'a2aaab')
		a.box(side*.428,.582,0,.094,.148,.505,'919ba0')
		a.box(side*.344,.299,0,.083,.296,.607,'667282')
		a.box(0,.314,side*.289,.53,.194,.031,'515c70')
		for i in range(-2,3):
			a.box(i*.091,.32,side*.309,.058,.124-.039*absi(i),.018,'83e6f64a' if well else '96a2a2')
		a.box(0,.644,side*.353,.896,.017,.012,'c1c3b6')
	if well:
		for i in range(-2,3): a.box(0,.57,.054*i,.34-.048*abs(i),.016,.054,'fffbd405')
		a.box(-.063,.58,-.035,.225,.01,.225,'6fdbff40')
	else:
		a.box(.29,.806,-.305,.086,.36,.086,'789749')
		a.box(.29,.954,-.15,.1,.089,.39,'aac76c')
		for h in [.72,.838]: a.box(.29,h,-.305,.106,.026,.106,'526237')
		for z in [-.262,-.013]: a.box(.29,.954,z,.112,.102,.025,'718349')
		a.box(.29,.954,.051,.072,.059,.018,'3e5236')
		a.box(.29,.76,.063,.03,.396,.03,'c9f7ee')
		for side in [-1,1]:
			a.box(.29,.569,.063+side*.074,.115,.008,.022,'ace4dc')
			a.box(.29+side*.075,.569,.063,.024,.008,.096,'ace4dc')
		# Twin bamboo rests carry the dipper above the water.
		for z in [-.215,.21]: a.box(0,.677,z,.916,.042,.046,'8d9956')
		a.box(-.18,.718,0,.036,.04,.72,'c68c4b')
		a.box(-.18,.746,-.17,.145,.105,.145,'e9b76f')
		a.box(-.18,.801,-.17,.112,.013,.112,'825b36')
		a.box(-.18,.81,-.17,.09,.009,.09,'8dd3ce')

static func _mirror(a):
	a.box(0,.09,0,.8,.18,.48,WOOD)
	a.box(0,.197,0,.93,.056,.52,GILT)
	a.box(0,.31,0,.256,.19,.164,RED)
	for side in [-1,1]:
		a.box(side*.271,.343,0,.085,.252,.134,WOOD)
		a.box(side*.271,.458,0,.113,.066,.158,GILT)
		a.box(side*.419,.795,0,.095,.138,.191,'@ca8637')
		a.box(side*.419,.795,0,.059,.059,.208,PAPER)
		a.box(side*.419,.64,0,.018,.205,.018,GILT)
		a.box(side*.419,.493,0,.064,.144,.062,RED)
		a.box(side*.419,.55,0,.076,.028,.074,GILT)
	for i in range(-6,7):
		var w = sqrt(42.25-i*i)*.126
		var y = .796+.063*i
		a.box(0,y,0,w+.099,.063,.136,GILT)
		a.box(0,y,0,w,.063,.159,'8fd7ef38')
		if abs(i) < 5: a.box(i*.039-.103,y,.085,.092,.063,.013,'fffce400')

static func _altar(a):
	for side in [-1,1]: a.box(side*.35,.268,0,.124,.536,.49,WOOD)
	a.box(0,.48,0,.88,.114,.594,RED)
	a.box(0,.556,0,.98,.054,.692,GILT)
	a.box(0,.6,0,1,.06,.73,WOOD)
	a.box(0,.364,0,.647,.13,.118,WOOD)
	for side in [-1,1]:
		a.box(side*.35,.064,0,.16,.128,.552,INK)
		a.box(side*.35,.149,0,.139,.035,.527,GILT)
		a.box(side*.35,.39,0,.198,.081,.558,RED)
		a.box(side*.35,.392,0,.067,.053,.573,GILT)
		a.box(0,.598,side*.364,.32,.043,.024,'@dfad54')
	a.box(0,.652,0,.41,.044,.54,RED)
	a.box(0,.72,0,.284,.104,.251,PAPER)
	a.box(0,.815,0,.204,.09,.204,'ffffe7')
	a.box(0,.903,0,.09,.086,.09,'f69934')
	for side in [-1,1]:
		a.box(side*.36,.714,0,.144,.166,.144,'e3eada')
		a.box(side*.36,.835,0,.08,.088,.08,PAPER)
		for i in 3: a.box(side*(.36+(i%2-.5)*.065),.916+i*.078,0,.133,.098,.082,'528153' if i%2 else '729849')

static func screen(a,chimes):
	for side in [-1,1]:
		a.box(side*.536,.043,0,.146,.086,.25,WOOD)
		a.box(side*.536,.78,0,.081,1.56,.094,RED)
	a.box(0,1.489,0,1.205,.092,.162,WOOD)
	a.box(0,1.557,0,1.25,.086,.245,INK)
	a.box(0,1.599,0,1.179,.032,.139,'586879')
	for side in [-1,1]:
		a.box(side*.536,.173,0,.111,.171,.119,INK)
		a.box(side*.536,.268,0,.116,.025,.125,GILT)
		a.box(side*.536,1.415,0,.156,.061,.141,WOOD)
		a.box(side*.536,1.418,0,.054,.042,.162,GILT)
	if chimes:
		const GLASS = ['7cdbcc7f','e784697f','95c8fa7f']
		for i in 5:
			var x = (i-2)*.191
			var y = 1.25-.135*((i+1)%3)
			a.box(x,(1.46+y)*.5,0,.019,1.46-y,.02,GOLD)
			a.box(x,y,0,.115,.109,.117,GLASS[i%3])
			a.box(x,y-.064,0,.156,.051,.156,GLASS[i%3])
			a.box(x,y-.152,0,.023,.138,.023,WOOD)
			a.box(x,y-.36,0,.083,.285,.021,PAPER if i%2 else 'ee8072')
			a.box(x-.029,y+.015,0,.021,.042,.124,'ddfff8')
			a.box(x,y-.148,0,.056,.049,.056,GILT)
			for n in 3: a.box(x,y-.286-.043*n,0,.049-.011*n,.021,.026,INK)
	else:
		for row in 3:
			var h = 1.342-.38*row
			a.box(0,h,0,1.08,.046,.057,GILT)
			for i in 4:
				var x = (i-1.5)*.24
				a.box(x,h-.056,0,.027,.13,.03,RED)
				a.box(x,h-.122,0,.123,.05,.041,GILT)
				a.box(x,h-.223,0,.208,.16,.047,'edb36e' if (i+row)%2 else 'f7d89c')
				a.box(x,h-.167,0,.183,.025,.053,'b96e3c')
				a.box(x,h-.207,0,.066,.047,.055,RED)
				for n in 2: a.box(x,h-.251-n*.023,0,.115-.038*((row+i+n)%3),.012,.054,WOOD)

static func fence(a,finish):
	match finish:
		1:
			for i in roundi(a.width*4): a.box((i+.5)*.25-a.width*.5,.36,0,.08,.72,.1,RED)
			for y in [.14,.435,.73]: a.box(0,y,0,a.width,.088,.142,RED)
			a.box(0,.797,0,a.width,.046,.162,WOOD)
		2:
			a.box(0,.119,0,.246,.238,.246,INK)
			a.box(0,1.053,0,.191,1.714,.191,RED)
			a.box(0,.204,0,.236,.059,.236,WOOD)
			a.box(0,1.751,0,.318,.074,.23,'923322')
			for side in [-1,1]:
				a.box(side*.244,1.84,0,.165,.124,.245,'a73e29')
				a.box(side*.244,1.84,0,.071,.066,.249,GILT)
			for y in [.256,1.69]: a.box(0,y,0,.221,.065,.221,GILT)
			a.box(0,1.81,0,a.width,.134,.234,WOOD)
			a.box(0,1.939,0,a.width,.122,.25,RED)
			a.box(0,1.823,0,.191,.093,.53,WOOD)
			a.box(0,1.922,0,.263,.103,.697,RED)
			for face in [-1,1]:
				a.box(0,1.923,face*.355,.166,.076,.026,GILT)
				a.box(0,1.815,face*.271,.104,.077,.023,'@eec690')
			a.box(0,.065,0,.313,.13,.313,'797578')
			a.box(0,.147,0,.272,.034,.272,'ada295')
		3:
			var n = roundi(a.width*8)
			for i in n:
				var x = (i+.5)*.125-a.width*.5
				var h = 1.582+.54*x*x
				a.box(x,h,0,.126,.091,.094,GOLD if i%2 else 'c49252')
				if i%4 == 1:
					for j in 4: a.box(x+.041*(j%2),h-.073-j*.069,0,.083,.078,.039,PAPER)
