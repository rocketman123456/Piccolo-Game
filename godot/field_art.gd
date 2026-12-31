extends RefCounted

const Art = preload('res://art.gd')
const Bag = preload('res://bag.gd')
const FINISHES = {
	'well':'948986','barrel':'855036','compost':'795b37','nursery':'74975e',
	'hive':'e7a443','granary':'cf9467','shed':'895b4b',
}

# Each row, the farm structures and the cursor have independent MultiMeshes.
# Replacing a highlight never rebuilds the crop or chest geometry.
func _batch(root,name: String):
	var old = root.get_node_or_null(name)
	if old: old.free()
	var layer = Art.new()
	layer.name = name
	layer.cube = root.cube
	layer.sight = root.sight
	root.add_child(layer)
	return layer

func update(farm,root,structure: bool,rows: int,target: int,plan: Array):
	if structure:
		var fixed = _batch(root,'Structures')
		fixed.box(4,.011,.5,6.04,.022,5.04,'80523d')
		if farm.expanded: fixed.box(4,.011,-4.5,6.04,.022,1.04,'80523d')
		for i in farm.CHESTS.size(): _chest(fixed,farm.CHESTS[i],i == 0)
		_facilities(fixed,farm.facilities)
		fixed.finish()
	if structure and not farm.expanded:
		var north = root.get_node_or_null('Row%d' % farm.ROWS)
		if north: north.free()
	draw_rows(farm,root,rows)
	var overlay = _batch(root,'Selection')
	if target < 0: return
	var center = farm.point(target)
	if target >= farm.SALE: _marker(overlay,center,.56,.44,.31,'fff2a9')
	else: _marker(overlay,center,.16,.46,.46,'fff2a9')
	for i in plan:
		if i != target: _marker(overlay,farm.point(i),.15,.43,.43,'8fe5bf')
	overlay.finish()

func draw_rows(farm,root,rows: int,count := -1):
	for row in (farm.plots.size()/farm.COLS if count < 0 else count):
		if not (rows & (1 << row)): continue
		var strip = _batch(root,'Row%d' % row)
		for col in farm.COLS:
			var i: int = row*farm.COLS+col
			var p: Vector2 = farm.point(i)
			var soil = farm.plots[i]
			_soil(strip,p.x,p.y,soil,soil.watered == farm.day,i)
			if soil.crop: _plant(strip,p.x,p.y,soil.crop,farm.SPECIES[soil.crop.seed])
		strip.finish()

func _soil(a,x: float,z: float,s,wet: bool,i: int):
	var tone: String = ['be9066','bb8963','b48560','bf9269'][posmod(hash(i+17),4)]
	if not s.tilled:
		a.box(x,.034,z,.985,.042,.985,'8c6751' if wet else tone)
		for j in 5:
			var seed = hash(i*5+j)
			var dx = posmod(seed,83)*.01-.41
			var dz = posmod(seed>>8,85)*.01-.42
			var mark = '765441' if wet else 'a77653'
			if j%2: mark = 'a87c5c' if wet else 'd2a67a'
			a.box(x+dx,.058+j*.001,z+dz,.05+.024*j,.012,.044,mark)
		return
	a.box(x,.042,z,.95,.06,.92,'694334' if wet else '9e6344')
	for r in range(-1,2): a.box(x,.088,z+r*.28,.87,.07,.19,'855641' if wet else tone)
	a.box(x-.19,.125,z+.31,.32,.009,.03,'b39678' if wet else 'ddb07c')
	if s.fertilized:
		for dx in [-.03,.05,.13]: a.box(x+dx+.2,.14,z+.33,.04,.035,.05,'f6df9b')
	if s.vine >= 0:
		var side := 1 if s.vine > i else -1
		a.box(x+side*.3,.15,z,.45,.04,.045,'527842')
		a.box(x+side*.18,.18,z-.08,.25,.07,.2,'77a55a')

func _plant(a,x: float,z: float,c,spec):
	if not c.progress and c.picks == spec.picks:
		for dx in [-.2,.2]: a.box(x+dx,.145,z,.082,.045,.07,'dfb97f')
		return
	var scale: float = .55+.45*float(c.progress)/c.cycle
	if c.picks < spec.picks: scale = .95
	var y := .15
	if c.ripe:
		var color: String = spec.color
		match c.seed:
			Bag.STRAWBERRY_SEED,Bag.TOMATO_SEED,Bag.CUCUMBER_SEED:
				y = .29
				for side in [-1,1]:
					a.box(x+side*.14,.27+side*.025,z+.04,.14,.26 if c.seed == Bag.CUCUMBER_SEED else .15,.15,color)
					a.box(x+side*.14,.35+side*.025,z+.04,.13,.035,.09,'679b41')
			Bag.PUMPKIN_SEED,Bag.CABBAGE_SEED:
				y = .44
				a.box(x,.28,z,.56,.24,.49,color)
				for j in [-1,0,1]: a.box(x+j*.165,.30,z,.135,.295,.535,'ffc05c' if c.seed == Bag.PUMPKIN_SEED else 'b5df8c')
			_:
				y = .33
				var width := .2 if c.seed == Bag.CARROT_SEED else .32
				a.box(x,.19,z,width-.05,.13,width-.06,color)
				a.box(x,.265,z,width,.12,width-.04,color)
				a.box(x-.06,.33,z+.025,.08,.025,.14,'fff0c3')
	elif c.progress*2 >= c.cycle:
		a.box(x+.12,.33,z+.06,.07,.08,.07,'ffe1a4')
	var w := .09 if c.seed == Bag.CARROT_SEED else .155
	a.box(x,y+.07*scale,z,.09,.18*scale,.08,'56764a')
	a.box(x-.1*scale,y+.12*scale,z+.024,.19*scale,.072,w,'77a55a')
	a.box(x+.096*scale,y+.16*scale,z-.022,.19*scale,.083,w,'558a4b')
	a.box(x+.15*scale,y+.21*scale,z-.03,.11*scale,.06,w,'98b465')
	if c.seed == Bag.CUCUMBER_SEED:
		for dx in [-.23,.23]: a.box(x+dx,.43,z-.16,.04,.65,.04,'91613d')
		a.box(x,.69,z-.16,.56,.046,.04,'e2b879')

func _facilities(a,facilities):
	var built: Dictionary = facilities.built
	if 'ferment' in built:
		var jar = preload('res://gameplay/life/kitchen.gd').FERMENT
		a.box(jar.x,.26,jar.y,.44,.52,.44,'88513b')
		for y in [.1,.4]: a.box(jar.x,y,jar.y,.46,.05,.46,'473a39')
		a.box(jar.x,.54,jar.y,.48,.06,.48,'d29b60')
		a.box(jar.x,.6,jar.y,.14,.06,.08,'794539')
		for side in [-1,1]:
			a.box(jar.x+side*.183,.577,jar.y,.024,.022,.455,'84553a')
			a.box(jar.x+side*.232,.337,jar.y,.051,.08,.13,'c0814c')
		a.box(jar.x,.478,jar.y,.47,.055,.47,'a43734')
		a.box(jar.x,.49,jar.y,.478,.016,.478,'efc175')
		a.sign_text('醸',Vector3(jar.x,.26,jar.y+.23),.16)
	for x in [1.06,6.94]:
		for z in [-1.95,2.94]:
			a.box(x,.14,z,.105,.28,.105,'866247')
			a.box(x,.286,z,.11,.027,.11,'dfb480')
	a.box(1.45,.22,-2.12,.09,.44,.09,'845e43')
	a.box(1.45,.46,-2.12,.47,.26,.08,'c49867')
	a.box(1.45,.45,-2.071,.106,.1,.021,'fff1ca')
	a.box(1.48,.52,-2.071,.07,.06,.021,'648552')
	if 'greenhouse' in built:
		for x in [1.03,4.,6.97]:
			for z in [-1.97,2.97]: a.box(x,.56,z,.055,1.12,.055,'@abcdbb')
			a.box(x,1.13,.5,.048,.04,5.02,'@b9e6dc')
		for z in [-1.97,2.97]: a.box(4,1.13,z,6.05,.045,.045,'@d8f4ef')
		var back = -4.5 if 'extension' in built else -1.97
		var length = 2.97-back
		var mid = (2.97+back)*.5
		for side in [-1,1]:
			var x = 4+side*2.97
			a.box(x,1.164,mid,.118,.096,length+.16,'@587c78')
			a.box(x,1.219,mid,.122,.021,length+.19,'@d5e1cf')
			# Suspended grow tubes and clips, leaving the roof open to the camera.
			var rail: float = 4+side*1.55
			for z in [back+.65,2.32]:
				a.box(rail,1.389,z,.038,.155,.039,'@526265')
				a.box(rail,1.304,z,.126,.057,1.01,'@536f6a')
				a.box(rail,1.257,z,.074,.041,.93,'ffedaf42')
			for z in [back+.12,mid,2.85]:
				a.box(x,1.16,z,.148,.125,.055,'@466164')
			for z in [back,2.97]:
				a.box(x,.094,z,.152,.188,.152,'8c9086')
				for j in 6: a.box(4+side*(j+.5)*.495,1.741-j*.099,z,.515,.112,.088,'@9ab7aa')
		a.box(4,1.81,mid,.12,.077,length+.14,'@dddfcf')
		for x in [2.45,5.55]: a.box(x,1.48,mid,.068,.069,length+.09,'@b1cdba')
		if 'extension' in built:
			for x in [1.03,6.97]: a.box(x,.56,-4.5,.055,1.12,.055,'@abcdbb')
			a.box(4,1.13,-4.5,6.05,.045,.045,'@d8f4ef')
	if 'sprinkler' in built:
		for x in [2.,4.,6.]:
			for z in [-1.,2.]:
				a.box(x,.19,z,.065,.38,.065,'@50646a')
				a.box(x,.38,z,.21,.08,.09,'83cbd1')
				a.box(x,.318,z,.103,.05,.107,'@b9773e')
				for side in [-1,1]: a.box(x+side*.109,.385,z,.034,.065,.076,'@344a56')
	if 'fence' in built:
		for i in 7: a.box(1+i,.21,3.08,.076,.42,.08,'8d6041')
		for y in [.16,.335]: a.box(4,y,3.08,6.1,.068,.06,'cd9566')
	if 'scarecrow' in built:
		a.box(4,.6,3.1,.08,1.2,.08,'7f523c')
		a.box(4,.66,3.1,.65,.15,.16,'53778d')
		a.box(4,.94,3.1,.285,.29,.25,'f8cb8e')
		a.box(4,1.1,3.1,.5,.065,.38,'c38840')
		a.box(4,1.185,3.1,.291,.111,.27,'dba350')
		a.box(4,1.15,3.1,.302,.031,.283,'783f32')
		a.box(4,.794,3.1,.255,.068,.225,'bb4136')
		a.box(4.076,.699,3.202,.082,.173,.038,'e56641')
		for side in [-1,1]:
			for i in 3: a.box(4+side*.351,.622+i*.037,3.1,.096+.03*(i%2),.026,.086,'e8b562')
		for x in [3.94,4.06]: a.box(x,.96,3.23,.035,.05,.02,'543b32')
	if 'trellis' in built:
		for x in [4.6,5.1]: a.box(x,.32,3.12,.045,.64,.045,'936044')
		for y in [.26,.45,.6]: a.box(4.85,y,3.12,.67,.04,.04,'e2be87')
	for id in facilities.FIELD_EDGE:
		if not id in built: continue
		var point: Vector2 = facilities.FIELD_EDGE[id]
		var x := point.x
		var z := point.y
		if id == 'rack':
			_drying_rack(a,x,z)
			continue
		var color: String = FINISHES[id]
		a.box(x,.22,z,.53,.44,.36,color)
		for h in [.1,.31]: a.box(x,h,z,.55,.047,.38,'674938')
		if id in ['well','barrel']:
			_water_supply(a,x,z,id == 'well')
		elif id in ['granary','shed']:
			a.box(x,.52,z,.56,.25,.38,color)
			a.box(x,.67,z,.69,.1,.49,'4f605e')
			a.box(x,.75,z,.52,.08,.28,'76837a')
			for side in [-1,1]:
				a.box(x+side*.25,.31,z+.177,.052,.601,.064,'624735')
				for j in 3: a.box(x,.788-j*.045,z+side*(.036+.077*j),.727,.055,.085,'818d84' if id=='granary' else '915d4e')
			a.box(x,.847,z,.761,.051,.09,'414e51')
			if id=='granary':
				for i in 4: a.box(x,.386+i*.045,z+.199,.306,.021,.029,'664b39')
				a.box(x,.319,z+.207,.363,.041,.035,'ead099')
				if 'feeder' in built:
					a.box(x,.207,z+.215,.2,.16,.074,'45565a')
					a.box(x,.144,z+.264,.157,.054,.117,'92a49c')
					a.box(x,.068,z+.279,.445,.113,.173,'946441')
					a.box(x,.126,z+.279,.397,.015,.129,'614539')
					a.box(x+.066,.219,z+.257,.029,.033,.022,'a6ec9144')
			else:
				a.box(x,.279,z+.191,.286,.481,.031,'504138')
				for i in 3: a.box(x+(i-1)*.09,.274,z+.213,.081,.446,.021,'a47c5d')
				a.box(x+.075,.278,z+.235,.035,.085,.031,'d5b77b')
				a.box(x,.58,z+.21,.366,.089,.067,'423d39')
				a.box(x,.563,z+.246,.327,.048,.035,'ffd07f31')
		elif id == 'hive':
			a.box(x,.459,z,.613,.067,.436,'fff0bb')
			a.box(x,.505,z,.633,.033,.448,'446260')
			a.box(x,.163,z+.187,.283,.036,.022,'342c30')
			a.box(x,.135,z+.235,.363,.027,.125,'eec47a')
			for h in [.238,.388]: a.box(x,h,z+.182,.119,.038,.032,'996235')
		else:
			for side in [-1,1]:
				a.box(x,.447,z+side*.175,.571,.082,.056,'daa56d')
				a.box(x+side*.253,.447,z,.063,.082,.296,'b97c51')
			a.box(x,.445,z,.45,.026,.297,'493331')
			if id == 'nursery':
				for i in 4:
					var u := x-.171+i*.109
					a.box(u,.505,z,.021,.107,.021,'92a954')
					for side in [-1,1]: a.box(u+side*.027,.543+side*.018,z,.062,.033,.073,'aace57' if i%2 else '689541')
			elif 'recycler' in built:
				a.box(x,.516,z,.443,.116,.295,'517776')
				a.box(x,.586,z,.458,.047,.316,'adc3ad')
				a.box(x,.612,z,.332,.012,.109,'293e45')
				for i in 5: a.box(x-.128+.064*i,.62,z,.027,.022,.105,'748d89')
				a.box(x,.52,z+.15,.119,.029,.018,'a6ec9144')
			else:
				for i in 5: a.box(x+(i-2)*.08,.463,z+.032*(i%3-1),.076,.026,.122,'a09844' if i%2 else '765333')

func _water_supply(a,x: float,z: float,well: bool):
	var rim := 'c4b8a5' if well else 'aa7146'
	for side in [-1,1]:
		a.box(x,.463,z+side*.166,.553,.067,.055,rim)
		a.box(x+side*.245,.463,z,.062,.067,.281,rim)
	a.box(x,.45,z,.424,.025,.269,'6191a0')
	a.box(x-.041,.466,z+.05,.198,.01,.026,'bce8db')
	if well:
		for side in [-1,1]:
			a.box(x+side*.247,.681,z,.056,.527,.068,'754634')
			a.box(x+side*.247,.888,z,.079,.091,.09,'c49456')
		a.box(x,.882,z,.66,.048,.053,'@3d4448')
		a.box(x,.882,z,.201,.117,.108,'daa568')
		a.box(x,.682,z+.055,.018,.41,.019,'eec88c')
		a.box(x+.319,.814,z,.035,.173,.042,'@555863')
		a.box(x+.355,.739,z,.091,.041,.048,'c78144')
	else:
		for i in 5: a.box(x+(i-2)*.099,.22,z+.18,.088,.429,.015,'a6683e' if i%2 else '945738')
		a.box(x,.205,z+.224,.057,.055,.108,'@adb7ac')
		a.box(x,.173,z+.269,.056,.093,.053,'@72868a')
		a.box(x,.26,z+.229,.118,.038,.042,'@bc4837')

func _drying_rack(a,x: float,z: float):
	for side in [-1,1]:
		a.box(x+side*.25,.363,z,.051,.727,.052,'805237')
		a.box(x+side*.25,.035,z,.081,.07,.367,'694230')
		a.box(x+side*.25,.65,z,.068,.087,.084,'e9c388')
	a.box(x,.659,z,.617,.044,.056,'d89e6d')
	for y in [.211,.431]:
		a.box(x,y,z,.536,.041,.357,'d6a25e')
		for j in 5: a.box(x+(j-2)*.091,y+.031,z,.076,.023,.343,'efc989')
	for j in 5:
		var u := x+(j-2)*.082
		a.box(u,.652,z,.024,.068,.073,'83522b')
		a.box(u,.563,z,.051,.123-.021*(j%2),.067,'d3793e' if j%2 else 'ffdc87')

func _chest(a,point: Vector2,sale: bool):
	var x := point.x
	var z := point.y
	a.box(x,.23,z,.86,.45,.61,'77503b')
	for i in 3: a.box(x,.09+i*.14,z+.31,.86,.116,.03,'bb8352' if i != 1 else 'ac744c')
	a.box(x,.48,z,.92,.07,.66,'d8aa70')
	for i in 4: a.box(x,.522,z-.24+i*.16,.9,.018,.148,'c89158' if i%2 else 'e3b675')
	for dx in [-.34,.34]:
		a.box(x+dx,.24,z+.31,.075,.46,.04,'@6f6250')
		a.box(x+dx,.535,z,.075,.025,.65,'@665347')
	var trim := 'ffbd51' if sale else '74cabb'
	a.box(x,.41,z+.34,.18,.21,.045,'@543b32')
	a.box(x,.39,z+.37,.11,.12,.035,'@'+trim)
	a.box(x,.397,z+.394,.035,.06,.015,'543b32')
	a.box(x,.54,z,.24,.025,.16,trim)

func _marker(a,p: Vector2,y: float,w: float,d: float,color: String):
	for sx in [-1,1]:
		for sz in [-1,1]:
			a.box(p.x+sx*(w-.07),y,p.y+sz*d,.19,.025,.05,color)
			a.box(p.x+sx*w,y,p.y+sz*(d-.07),.05,.025,.19,color)
