extends RefCounted

const Art = preload('res://art.gd')
const Bag = preload('res://bag.gd')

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
		_facilities(fixed,farm.facilities.built)
		fixed.finish()
	if structure and not farm.expanded:
		var north = root.get_node_or_null('Row%d' % farm.ROWS)
		if north: north.free()
	for row in farm.plots.size()/farm.COLS:
		if not (rows & (1 << row)): continue
		var strip = _batch(root,'Row%d' % row)
		for col in farm.COLS:
			var i: int = row*farm.COLS+col
			var p: Vector2 = farm.point(i)
			var soil = farm.plots[i]
			_soil(strip,p.x,p.y,soil,soil.watered == farm.day,i)
			if soil.crop: _plant(strip,p.x,p.y,soil.crop,farm.SPECIES[soil.crop.seed])
		strip.finish()
	var overlay = _batch(root,'Selection')
	if target < 0: return
	var center = farm.point(target)
	if target >= farm.SALE: _marker(overlay,center,.56,.44,.31,'fff2a9')
	else: _marker(overlay,center,.16,.46,.46,'fff2a9')
	for i in plan:
		if i != target: _marker(overlay,farm.point(i),.15,.43,.43,'8fe5bf')
	overlay.finish()

func _soil(a,x: float,z: float,s,wet: bool,i: int):
	var tone: String = ['c89765','c18d60','b88359'][i%3]
	if not s.tilled:
		a.box(x,.034,z,.97,.042,.96,'a27556' if wet else tone)
		a.box(x-.21,.064,z+.13,.17,.023,.065,'dcad77')
		a.box(x+.25,.064,z-.21,.085,.023,.12,'ad794e')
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

func _facilities(a,built: Dictionary):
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
			for z in [-1.97,2.97]: a.box(x,.56,z,.055,1.12,.055,'abcdbb')
			a.box(x,1.13,.5,.048,.04,5.02,'b9e6dc')
		for z in [-1.97,2.97]: a.box(4,1.13,z,6.05,.045,.045,'d8f4ef')
		if 'extension' in built:
			for x in [1.03,6.97]: a.box(x,.56,-4.5,.055,1.12,.055,'abcdbb')
			a.box(4,1.13,-4.5,6.05,.045,.045,'d8f4ef')
	if 'sprinkler' in built:
		for x in [2.,4.,6.]:
			for z in [-1.,2.]:
				a.box(x,.19,z,.065,.38,.065,'50646a')
				a.box(x,.38,z,.21,.08,.09,'83cbd1')
	if 'fence' in built:
		for i in 7: a.box(1+i,.21,3.08,.076,.42,.08,'8d6041')
		for y in [.16,.335]: a.box(4,y,3.08,6.1,.068,.06,'cd9566')
	if 'scarecrow' in built:
		a.box(4,.6,3.1,.08,1.2,.08,'7f523c')
		a.box(4,.66,3.1,.65,.15,.16,'53778d')
		a.box(4,.94,3.1,.285,.29,.25,'f8cb8e')
		a.box(4,1.1,3.1,.5,.065,.38,'c38840')
		for x in [3.94,4.06]: a.box(x,.96,3.23,.035,.05,.02,'543b32')
	if 'trellis' in built:
		for x in [4.6,5.1]: a.box(x,.32,3.12,.045,.64,.045,'936044')
		for y in [.26,.45,.6]: a.box(4.85,y,3.12,.67,.04,.04,'e2be87')
	for id in ['well','barrel','compost','nursery','hive','granary','rack','shed']:
		if not id in built: continue
		var x: float = {'well':2.15,'barrel':2.95,'compost':3.62,'nursery':5.46,'hive':1.46,'granary':2.55,'rack':5.73,'shed':6.65}[id]
		var z := -2.24 if id in ['well','barrel','compost','nursery'] else 3.18
		var color: String = {'well':'948986','barrel':'855036','compost':'795b37','nursery':'74975e','hive':'e7a443','granary':'cf9467','rack':'d89e6d','shed':'895b4b'}[id]
		a.box(x,.22,z,.53,.44,.36,color)
		for h in [.1,.31]: a.box(x,h,z,.55,.047,.38,'674938')
		if id in ['well','barrel']: a.box(x,.45,z,.42,.03,.27,'81b1c7')
		elif id in ['granary','shed']:
			a.box(x,.52,z,.56,.25,.38,color)
			a.box(x,.67,z,.69,.1,.49,'4f605e')
			a.box(x,.75,z,.52,.08,.28,'76837a')
		else: a.box(x,.46,z,.61,.07,.43,'e3b675')

func _chest(a,point: Vector2,sale: bool):
	var x := point.x
	var z := point.y
	a.box(x,.23,z,.86,.45,.61,'77503b')
	for i in 3: a.box(x,.09+i*.14,z+.31,.86,.116,.03,'bb8352' if i != 1 else 'ac744c')
	a.box(x,.48,z,.92,.07,.66,'d8aa70')
	for i in 4: a.box(x,.522,z-.24+i*.16,.9,.018,.148,'c89158' if i%2 else 'e3b675')
	for dx in [-.34,.34]:
		a.box(x+dx,.24,z+.31,.075,.46,.04,'6f6250')
		a.box(x+dx,.535,z,.075,.025,.65,'665347')
	var trim := 'ffbd51' if sale else '74cabb'
	a.box(x,.41,z+.34,.18,.21,.045,'543b32')
	a.box(x,.39,z+.37,.11,.12,.035,trim)
	a.box(x,.397,z+.394,.035,.06,.015,'543b32')
	a.box(x,.54,z,.24,.025,.16,trim)

func _marker(a,p: Vector2,y: float,w: float,d: float,color: String):
	for sx in [-1,1]:
		for sz in [-1,1]:
			a.box(p.x+sx*(w-.07),y,p.y+sz*d,.19,.025,.05,color)
			a.box(p.x+sx*w,y,p.y+sz*(d-.07),.05,.025,.19,color)
