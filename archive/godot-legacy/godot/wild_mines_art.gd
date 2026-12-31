extends RefCounted

# Dark seam, freshly broken facet, glint.
const ORE = {
	'煤炭':['212532','343845','69788b'],'铁矿':['703d37','@a95837','@efad6e'],
	'铜矿':['236c6a','@40a793','@a0e4b9'],'金矿':['a86a29','@efb83d','@fff0a1'],
	'灵石':['514585','7194ef55','acfaff17']
}
const ROCK = {
	'青石':['384d59','4e6b73','819998'],'花岗岩':['775e5d','a4857a','d9bca8'],
	'岩石':['585450','77736c','aba99a']
}
const BED = {'细沙':['b69a67','ddc392','f5e2bc'],'黏土':['96583e','bd7556','df9a75'],'砂砾':['666463','8e8780','bbad99']}

static func node(a,k: Vector3i,y: float,id: String,fraction: float):
	var x = k.x
	var z = k.z
	if id == '树枝':
		for j in 3:
			var dx = x-.23+j*.2
			a.box(dx,y+.078,z-.11+j*.11,.26,.105,.095,'76472c')
			a.box(dx,y+.14,z-.11+j*.11,.26,.026,.085,'c7884d')
		a.box(x+.09,y+.084,z-.16,.09,.1,.29,'91572e')
		a.box(x+.16,y+.131,z-.29,.19,.05,.12,'9fac4a')
		a.box(x-.29,y+.075,z+.16,.33,.094,.1,'c18752')
		return
	if id == '碎石':
		for j in 3:
			var dx = x-.21+j*.21
			var dz = z+.1 if j==1 else z-.08
			var h = .24 if j==1 else .15
			a.box(dx,y+h*.38,dz,.255,h,.21,'737375')
			a.box(dx-.015,y+h*.92,dz,.18,.055,.16,'d6d3ba')
		return
	if id in BED:
		var bed = BED[id]
		a.box(x,y+.015,z,.91,.1,.79,bed[0])
		a.box(x-.05,y+.086,z,.7,.05,.64,bed[1])
		for j in 7:
			var dx = x-.3+.14*(j*3%5)
			var dz = z-.22+.15*(j%4)
			a.box(dx,y+.12,dz,.13,.07 if id=='砂砾' else .028,.1,bed[2] if j%2 else bed[0])
		return
	var stone = ROCK.get(id,ROCK['岩石'])
	var scale = .28+fraction*.72
	var sign_x = -1 if (x+z)%2 else 1
	a.box(x,y+.11,z,.94,.39,.83,stone[0])
	a.box(x-.05*sign_x,y+.35*scale,z,.8,.69*scale,.75,stone[1])
	a.box(x+.05*sign_x,y+.74*scale,z-.02,.61,.16*scale,.55,stone[2])
	a.box(x-.32*sign_x,y+.37*scale,z+.17,.28,.36*scale,.49,stone[2])
	if id in ORE:
		var colors = ORE[id]
		for j in 4:
			var dx = x+sign_x*(j*.123-.14)
			var dz = z+(j%2)*.17-.1
			var rise = (.33 if id=='灵石' else .09)*(1+(j%3)*.5)*scale
			a.box(dx,y+.81*scale+rise*.5,dz,.14,rise,.16,colors[1])
			a.box(dx,y+.81*scale+rise,dz,.1,.055,.1,colors[2])
			a.box(dx,y+(.37+j*.074)*scale,z+.38,.135,.15*scale,.06,colors[j%3])
	else:
		for j in 5: a.box(x-.21+j*.1,y+.83*scale,z+.075*(j%3),.07,.024,.04,stone[j%2])

static func soil(a,k: Vector3i,y: float):
	a.box(k.x,y+.028,k.z,.44,.08,.44,'664938')
	for i in [-1,1]: a.box(k.x+i*.2,y+.08,k.z+.15*i,.16,.09,.14,'9e7452')

# Angled timbers stay in the same cube batch as the rock courses.
static func _brace(a,p: Vector3,run: float,rise: float,width: float,color: String):
	var axis = Basis(Vector3.BACK,atan2(rise,run))
	var size = Vector3(Vector2(run,rise).length(),width,width)
	a.transforms.append(Transform3D(axis*Basis.from_scale(size),p))
	a.colors.append(Color(color))

static func _winch(a,x,y,z):
	# Cable runs up the mast, over the head block and out to the hook.
	var iron = '@393844'
	var rope = 'c7a579'
	_brace(a,Vector3(x+2.35,y+2.36,z+1.4),-.98,.97,.16,'825537')
	for h in [.27,1.23,1.97,2.91]:
		a.box(x+2.86,y+h,z+1.4,.283,.127,.276,iron)
		a.box(x+2.86,y+h,z+1.548,.059,.058,.026,'@ad9173')
	a.box(x+2.86,y+.09,z+1.4,.46,.22,.445,'535258')
	a.box(x+2.86,y+1.27,z+1.618,.24,.32,.203,'765338')
	a.box(x+2.86,y+1.28,z+1.755,.63,.25,.25,iron)
	for j in range(-3,4): a.box(x+2.86+j*.054,y+1.28,z+1.755,.046,.299,.299,rope)
	for side in [-1,1]: a.box(x+2.86+side*.212,y+1.28,z+1.755,.049,.37,.37,iron)
	a.box(x+2.529,y+1.18,z+1.755,.055,.262,.062,'@948f84')
	a.box(x+2.435,y+1.064,z+1.755,.171,.069,.078,'603e2e')
	a.box(x+2.962,y+2.088,z+1.618,.044,1.596,.044,rope)
	a.box(x+1.806,y+2.976,z+1.618,2.104,.043,.045,rope)
	for dx in [.752,2.86]:
		a.box(x+dx,y+2.87,z+1.55,.194,.194,.244,iron)
		a.box(x+dx,y+2.87,z+1.678,.095,.094,.026,'@db9d45')
	a.box(x+.783,y+2.093,z+1.618,.057,.128,.079,iron)

static func yard(a,k: Vector3i,y: float,cave: bool):
	var x = k.x
	var z = k.z
	var base = '464655' if cave else '7e7267'
	var mid = '575967' if cave else 'ac9685'
	var edge = '79798a' if cave else 'cfb59c'
	var lamp = '82edff17' if k.y else 'ffb44b19'
	var paint = '728dbb' if k.y else 'dda447'
	# Stepped rock strata with broken turf and moss at the lip.
	for j in range(-4,2):
		for i in range(-3,4):
			if j != -4 and absi(i)<3: continue
			var h = (3.5 if cave else 1.9)-maxi(0,j+2)*.35+posmod(i+2*j,3)*.13
			a.box(x+i,y+h*.25,z+j,1.01,h*.56,1.01,base)
			a.box(x+i,y+h*.71,z+j,1,h*.41,.98,mid)
			a.box(x+i,y+h*.95,z+j,.99,h*.1,.96,edge)
			a.box(x+i,y+h,z+j,.92,.075,.86,'5b7155' if not k.y else '65639c')
			if (i+j)%2: a.box(x+i-.24,y+h-.16,z+j+.46,.21,.46,.13,'475a7a' if k.y else '58664c')
			if k.y and (i+j)%3==0:
				for n in 3:
					var rise = .11+posmod(i+j+n,3)*.096
					var dx = x+i+.123*n
					a.box(dx,y+h+rise*.5,z+j,.115,rise,.13,'557cbb66')
					a.box(dx,y+h+rise,z+j,.083,.052,.096,lamp)
	if cave:
		# Cutaway roof: keep both rows of ore visible from above.
		for i in [-1,1]:
			a.box(x+2.7*i,y+2.58,z-1.2,.64,.98,5.42,base)
			a.box(x+2.67*i,y+3.12,z-1.3,.8,.34,5.18,mid)
		a.box(x,y+2.85,z+1.34,5.5,.78,.68,mid)
		a.box(x,y+3.21,z+1.34,5.7,.18,.72,'596e4b')
		a.box(x,y+3.14,z-3.85,5,.77,.88,base)
		# The rails disappear into a dark, timber-lined tunnel mouth.
		a.box(x,y+1.12,z-3.49,2.74,2.32,.08,'1b1925')
		for i in [-1,1]: a.box(x+1.36*i,y+1.11,z-3.39,.22,2.25,.22,'704830')
		a.box(x,y+2.22,z-3.39,3.08,.25,.23,'936543')
		for j in [-2.1,1.5]:
			for i in [-1,1]:
				a.box(x+2.6*i,y+1.14,z+j,.19,2.3,.24,'54392e')
				a.box(x+2.6*i,y+.19,z+j,.24,.37,.28,'3d3533')
				_brace(a,Vector3(x+2.29*i,y+1.85,z+j),-.66*i,.682,.143,'906443')
				for rise in [.371,1.54,2.24]:
					a.box(x+2.6*i,y+rise,z+j,.251,.14,.298,'@353546')
					a.box(x+2.6*i,y+rise,z+j+.157,.064,.063,.024,'@c5945a')
			a.box(x,y+2.26,z+j,5.5,.26,.26,'75503b')
			a.box(x-1.18,y+2.02,z+j,.22,.32,.22,lamp)
			for rise in [1.84,2.19]: a.box(x-1.18,y+rise,z+j,.3,.055,.3,'@403136')
			for dx in [-.11,.11]: a.box(x-1.18+dx,y+2.02,z+j,.021,.332,.246,'@3c4146')
			a.box(x-1.18,y+2.02,z+j,.242,.022,.243,'85593b')
		for j in 13:
			var dz = z-3.3+j*.46
			a.box(x,y+.022,dz,1.06,.067,.16,'785540' if j%3 else '593f35')
			for side in [-1,1]: a.box(x+.36*side,y+.064,dz,.195,.034,.125,'@343443')
		for i in [-1,1]:
			a.box(x+.36*i,y+.087,z-.56,.048,.07,5.78,'@52484a')
			a.box(x+.36*i,y+.124,z-.56,.077,.023,5.78,'@b8b5a8')
		# Striped caps on the mine portal, readable even from the ridge.
		for j in range(-4,5):
			a.box(x+j*.3,y+3.04,z+1.59,.3,.59,.39,paint if j%2 else '352e31')
			a.box(x+j*.3,y+3.31,z+1.34,.3,.06,.66,paint if j%2 else '352e31')
		for side in [-1,1]:
			a.box(x+side*1.83,y+2.87,z+1.704,.674,.365,.119,'34313a')
			a.box(x+side*1.83,y+2.87,z+1.771,.573,.243,.055,lamp)
			for n in range(-2,3): a.box(x+side*1.83+n*.11,y+2.87,z+1.805,.026,.274,.021,'@43373a')
	else:
		# Saw-cut benches and split marks on the quarry's rear wall.
		for j in 3:
			for i in range(-2,3):
				a.box(x+i,y+.55+j*.51,z-3.47-j*.04,.97,.44,.32,edge if (i+j)%2 else mid)
				for dx in [-.26,.26]:
					a.box(x+i+dx,y+.66+j*.51,z-3.3-j*.04,.045,.22,.04,base)
		# Stonecutter's timber derrick, rope and lifting hook.
		a.box(x+2.86,y+1.5,z+1.4,.22,3.1,.22,'674939')
		a.box(x+1.73,y+2.87,z+1.4,2.82,.22,.22,'91633d')
		_winch(a,x,y,z)
		a.box(x+.65,y+2.43,z+1.618,.05,.83,.05,'c7a579')
		a.box(x+.71,y+2.04,z+1.618,.18,.08,.1,'@413a36')
	for i in [-1,1]: a.box(x+2.4+i*.52,y+.58,z+2,.105,1.19,.12,'613e2b')
	a.box(x+2.4,y+1.06,z+2,1.74,.49,.15,'6d4735')
	a.box(x+2.4,y+1.34,z+2,1.91,.085,.34,'403b3c')
	a.box(x+2.4,y+1.397,z+1.956,1.835,.039,.219,'687078')
	a.box(x+2.4,y+1.276,z+2.136,1.26,.036,.053,lamp)
	for side in [-1,1]:
		a.box(x+2.4+side*.774,y+1.063,z+2.08,.08,.444,.023,paint)
		a.box(x+2.4+side*.52,y+.134,z+2,.168,.29,.168,'414250')
	a.sign_text('旧矿洞' if cave else '采石场',Vector3(x+2.4,y+1.07,z+2.086),.29)
