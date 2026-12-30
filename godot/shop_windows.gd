extends RefCounted

# The sign lettering, tilted canvas and glass use the same local frame as CabinArt.box.
static func frame(a) -> Transform3D:
	var p = a.center+a.offset
	var axes = Basis(Vector3(a.right.x,0,a.right.y),Vector3.UP,Vector3(a.front.x,0,a.front.y))
	return Transform3D(axes,Vector3(p.x,a.base,p.y))

static func batch(a,glass: ShaderMaterial,count: int) -> MultiMesh:
	var quad = QuadMesh.new()
	quad.material = glass
	return a.art._batch(quad,count)

static func pane(panes: MultiMesh,n: int,axes: Transform3D,x,y,z,w,h,runoff := false,light := Color.BLACK):
	var local = Transform3D(Basis.from_scale(Vector3(w,h,1)),Vector3(x,y,z))
	panes.set_instance_transform(n,axes*local)
	# RGB carries the local tube or blind light; alpha selects the falling beads.
	panes.set_instance_color(n,Color(light,0 if runoff else 1))

static func entrance(a,home,axes,trim,tube):
	var rise = home.RISE
	var h = rise-.16
	var jamb = a.width*.5-.05
	a.box(0,rise-.075,0,a.width,.14,.26,'4e3637')
	a.box(0,h,.115,a.width,.066,.17,'b77f49')
	a.box(0,h-.03,.209,a.width+.51,.064,.19,trim)
	a.box(0,.009,.18,a.width+.51,.018,.17,'574951')
	for z in [.16,.24]: a.box(0,.021,z,a.width+.51,.011,.019,'c3ae91')
	for side in [-1,1]: a.box(jamb*side,h*.5,0,.1,h,.25,'5e3731')
	var door = preload('res://sliding_door.gd').new()
	door.mount(a,axes,false,trim)
	var light := Color(tube).srgb_to_linear()
	for leaf in door.get_children():
		var quad = QuadMesh.new()
		quad.material = home.glazing
		pane(leaf._batch(quad,1),0,Transform3D.IDENTITY,0,1.08,0,.82,1.3,false,light)
	var panes = batch(a,home.glazing,1)
	a.box(0,h+.063,.497,2.2,.076,.83,trim)
	a.box(0,h+.104,.497,2.2,.018,.83,'90989b')
	a.box(0,h+.012,.873,2.15,.026,.062,tube)
	pane(panes,0,axes,0,(h+home.DECK)*.5-home.DECK,.916,2.17,h+home.DECK,true,light)

static func upstairs(a,home,item):
	var w = a.width
	var h = item.panes*home.CELL
	var sill = item.sill*home.CELL
	var y = sill+h*.5
	var lit = item.finish == 1
	var steel = '@45526a' if home.shop_id in [2,3] else '@593e42'
	# Sliding sash with a recessed blind, metal sill and folded rain hood.
	a.box(0,y,-.045,w,h,.028,'f4b67187' if lit else '304261')
	for side in [-1,1]:
		a.box(side*(w*.5-.02),y,.018,.045,h,.207,steel)
		a.box(0,y+side*h*.5,.045,w+.09,.065,.24,steel)
		a.box(side*w*.25,y,.006,w*.5-.055,h-.09,.019,'ffce8680' if lit and side==1 else ('d698688d' if lit else '41516a'))
	for k in (4 if lit else 9):
		a.box(0,sill+h-.064-k*.084,.029,w-.06,.047,.018,'9e775b' if lit else '65717e')
	a.box(0,y,.079,.044,h,.098,steel)
	a.box(0,sill-.05,.11,w+.14,.064,.323,'@939697')
	a.box(0,sill+h+.075,.135,w+.21,.068,.42,steel)
	a.box(0,sill+h+.042,.344,w+.22,.043,.022,'9badaf')
	var light := Color('ffbf78').srgb_to_linear() if lit else Color.BLACK
	pane(batch(a,home.glazing,1),0,frame(a),0,y,.065,w-.052,h-.055,false,light)

static func display(a,home,item,axes,trim,tube):
	var sill = item.sill*home.CELL
	var h = item.panes*home.CELL
	var w = a.width
	var middle = sill+h*.5
	for side in [-1,1]:
		a.box(side*(w*.5-.023),middle,0,.046,h,.218,'734132')
		a.box(side*(w*.5-.018),middle,.24,.036,h,.258,trim)
		a.box(side*(w*.5-.018),middle,.374,.016,h,.012,'dba768')
	for y in [sill,sill+h]:
		a.box(0,y,.135,w+.046,.07,.492,'563333')
		a.box(0,y,.381,w+.064,.048,.039,'ca8e54')
	a.box(0,sill-.059,.163,w+.088,.061,.498,trim)
	a.box(0,sill+h-.053,.267,w-.1,.029,.06,'ffe5aa05')
	var panes = batch(a,home.glazing,2)
	var light := Color(tube).srgb_to_linear()
	pane(panes,0,axes,0,middle,.362,w-.04,h-.05,false,light)
	if home.shop_id == 3:
		pane(panes,1,axes,0,(1.86-home.DECK)*.5,1.073,1.4,1.86+home.DECK,true,light)
		_market_shelves(a,sill,h,w)
		return
	a.box(0,sill+h*.43,.168,w-.066,.038,.345,'855037')
	a.box(0,sill+h*.43,.346,w-.054,.022,.016,'ffc56b33')
	# One sloping sheet per stripe. Fold the fabric over a rail and stitch the hem.
	var pitch = Basis(Vector3.RIGHT,.32)
	var stripe = (w+.33)/7.0
	for k in 7:
		var x = (k-3)*stripe
		var dye = trim if k%2 == 0 else 'f5dfa9'
		var sheet = Transform3D(pitch*Basis.from_scale(Vector3(stripe,.045,.892)),Vector3(x,1.828,.507))
		a.art.transforms.append(axes*sheet)
		a.art.colors.append(Color(dye))
		a.box(x,1.625,.922,stripe,.159,.046,dye)
		a.box(x,1.549,.949,stripe-.003,.023,.012,'e8bf81')
		a.box(x+.084,1.631,.948,.009,.135,.009,'8a5a43')
		a.box(x,1.584,.954,.021,.018,.01,'b78c57')
	a.box(0,1.67,.849,w+.34,.038,.052,tube)
	pane(panes,1,axes,0,(1.538-home.DECK)*.5,.958,w+.33,1.538+home.DECK,true,light)

static func _market_shelves(a,sill,h,w):
	const LABELS = ['de5146','3867a4','ed9830','66ad6b','ffe5a8','af4351','2da9b0']
	for row in 4:
		var y = sill+.046+row*h*.215
		a.box(0,y,.12,w-.07,.034,.393,'d3c6a0')
		a.box(0,y,.327,w-.056,.048,.022,'efbd753c')
		a.box(0,y-.024,.293,w-.085,.012,.029,'fffcc407')
		for col in 7:
			var x = (col-3)*.125
			var dye = LABELS[(col+row*3)%7]
			var height = .151+.019*((row+col*2)%4)
			a.box(x,y+.021+height*.5,.199,.103,height,.134,dye+'aa')
			a.box(x,y+.102,.271,.093,.062,.015,'fff1c7a9')
			a.box(x,y+.106,.282,.061,.024,.012,dye)
			a.box(x,y+.036+height,.199,.064 if row%2 else .105,.031,.098,'fff3ca')
			a.box(x,y,.345,.079,.039,.012,'fff8dd')
			a.box(x,y,.354,.041,.014,.008,'be4133')
