extends RefCounted

# Draw in local metres; +Z faces the front of a cabinet or the foot of a stair.
var art
var center: Vector2
var base: float
var right: Vector2
var front: Vector2
var width: float
var depth: float

func align_piece(item):
	var bounds = item.bounds()
	center = bounds.get_center()
	base = item.elevation()
	right = [Vector2.RIGHT,Vector2.DOWN,Vector2.LEFT,Vector2.UP][item.turn]
	front = Vector2(-right.y,right.x)
	width = absf(bounds.size.dot(right))
	depth = absf(bounds.size.dot(front))

func box(x,y,z,w,h,d,color):
	var p = center+right*x+front*z
	art.box(p.x,base+y,p.y,d if right.y else w,h,w if right.y else d,color)

func floorboards():
	var bottom = -.28 if base == .25 else -.10
	box(0,(bottom-.04)*.5,0,width,-.04-bottom,depth,'854739')
	for j in roundi(depth*4):
		var z = j*.25-depth*.5+.125
		box(0,-.02,z,width,.04,.25,'cb9259' if j%2 else 'dfaa6a')
		for side in [-1,1]: box(side*(width*.5-.06),.002,z,.025,.006,.025,'874c37')

func wall(item,windows,rise):
	var count = roundi(width*4)
	var lintel = rise-.14
	box(0,.09,0,width,.18,.25,'754236')
	for i in count:
		var x = i*.25-width*.5+.125
		var sill = lintel
		for opening in windows:
			if opening.level != item.level or not opening.bounds().has_point(center+right*x): continue
			sill = opening.sill*.25
			var top = sill+opening.panes*.25
			box(x,(lintel+top)*.5,0,.25,lintel-top,.18,'f8daa1')
			break
		box(x,(sill+.18)*.5,0,.25,sill-.18,.18,'f8daa1')
		if sill == lintel and (i == 0 or i == count-1):
			box(x+(-.08 if i == 0 else .08),(lintel+.18)*.5,0,.084,lintel-.18,.23,'774130')
	box(0,rise-.07,0,width,.14,.25,'633735')

func window(item):
	var h = item.panes*.25
	var sill = item.sill*.25
	for y in [sill,sill+h]: box(0,y,0,width,.08,.29,'814633')
	for j in roundi(width*4)+1:
		box(j*.25-width*.5,sill+h*.5,0,.04,h,.1,'834737')
	for j in range(1,item.panes,2): box(0,sill+j*.25,0,width,.026,.10,'b76b3f')
	box(0,sill-.06,0,width+.06,.07,.36,'ca8853')

func door(opened,rise):
	var h = rise-.14
	for s in [-1,1]: box(s*.95,h*.5,0,.10,h,.25,'603632')
	box(0,rise-.07,0,width,.14,.25,'613431')
	box(0,h-.045,0,width,.09,.29,'cd8642')
	if opened: return
	for s in [-1,1]:
		box(s*.45,h*.5,0,.89,h,.13,'ac633e')
		box(s*.45,1.15,0,.78,.96,.15,'ffe2a3')
		for i in 5: box(s*(.06+i*.195),1.15,0,.032,1.0,.185,'834531')
		for y in [.16,.67,1.15,1.63]: box(s*.45,y,0,.9,.06,.19,'774131')
		box(s*.12,.8,0,.056,.26,.225,'ecc36a')

func tiles(low,rise):
	if low:
		for s in [-1,1]:
			box(s*(width*.5-.04),.38,0,.08,.05,depth,'486b89')
			box(0,.38,s*(depth*.5-.04),width,.05,.08,'486b89')
		return
	box(0,rise+.035,0,width,.07,depth,'624038')
	for j in roundi(depth*4):
		var z = j*.25-depth*.5+.125
		box(0,rise+.12,z,width,.10,.25,'344762')
		box(0,rise+.17,z+.103,width,.04,.05,'758899')
		for k in roundi(width*4):
			box(k*.25-width*.5+.045,rise+.19,z,.082,.068,.25,'526d85')

func stairs(home,tint=''):
	for i in home.HEIGHT:
		var z = depth*.5-(i+.5)*home.CELL
		var h = (i+1)*home.CELL
		if tint:
			box(0,h*.5,z,width,h,home.CELL,tint)
			continue
		box(0,h-(home.CELL+.044)*.5,z,width,home.CELL-.044,home.CELL,'894831')
		box(0,h-.022,z,width,.044,home.CELL,'d39b65')
		for s in [-1,1]:
			var x = (width*.5-.046)*s
			box(x,h+.34,z,.07,.68,.064,'673936')
			box(x,h+.69,z,.092,.102,home.CELL,'a76241')

func furniture(home,kind):
	if kind in [home.TABLE,home.CHAIR]:
		var chair = kind == home.CHAIR
		var y = .39 if chair else .53
		for a in [-1,1]:
			for b in [-1,1]: box(a*(width*.5-.08),y*.5,b*(depth*.5-.08),.08,y,.08,'6f3730')
		box(0,y,0,width,.092,depth,'b86a41')
		if chair:
			box(0,.46,.012,.45,.063,.4,'5b9890')
			for s in [-1,1]: box(s*.17,.65,-.21,.064,.52,.064,'774437')
			box(0,.81,-.21,.48,.14,.07,'ac583b')
		else:
			box(-.12,.59,0,.4,.02,.3,'ffdf9f')
			for i in 4: box(-.12,.603,-.09+i*.05,.28,.008,.01,'aa7150')
			box(.27,.65,-.13,.11,.14,.11,'6fa79a')
	elif kind == home.BED:
		box(0,.14,0,1,.28,1.75,'723a32')
		box(0,.33,0,.95,.15,1.7,'f0cf99')
		box(0,.46,-.59,.73,.14,.34,'fff0cd')
		box(0,.44,.24,.99,.16,1.21,'447b85')
		for i in 5: box(0,.525,-.24+i*.23,1,.02,.036,'8ab9ad')
		box(0,.52,-.36,.99,.06,.13,'d68b65')
	else:
		box(0,.93,0,1,1.86,.45,'713a31')
		box(0,1.86,0,1.04,.08,.51,'ab6341')
		for s in [-1,1]:
			box(s*.242,1.12,.229,.45,1.34,.035,'bf794a')
			box(s*.242,1.12,.25,.35,1.24,.025,'965034')
			box(s*.11,.96,.281,.05,.14,.04,'eec878')
		box(0,.245,.23,.93,.31,.047,'ae6341')
		box(0,.245,.27,.25,.05,.05,'eec878')

func grid(home):
	var cells = Vector2(home.SITE.size)
	var span = cells*home.CELL
	var middle = home.ORIGIN+span*.5
	if not home.editing:
		for side in [-.5,.5]:
			art.box(middle.x,.08,middle.y+side*span.y,span.x,.014,.046,'ffcf5a')
			art.box(middle.x+side*span.x,.08,middle.y,.046,.014,span.y,'ffcf5a')
		return
	var surface = PlaneMesh.new()
	surface.size = span
	var lines = ShaderMaterial.new()
	lines.shader = preload('res://construction_grid.gdshader')
	lines.set_shader_parameter('cells',cells)
	surface.material = lines
	var grid_plane = MeshInstance3D.new()
	grid_plane.mesh = surface
	grid_plane.position = Vector3(middle.x,home.level*home.RISE+home.DECK+.013,middle.y)
	grid_plane.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	art.add_child(grid_plane)

func ghost(home,layer,player):
	art = layer
	var item = home.preview()
	align_piece(item)
	var good = '52f6bc'
	var bad = 'ff594d'
	var color = bad if home.reason else good
	var corner = item.bounds().position
	var material_ok = home.material_error(item.kind).is_empty()
	for z in item.rect.size.y:
		for x in item.rect.size.x:
			var tint = color
			if item.kind == home.WALL and material_ok:
				tint = good if home.wall_error(item.rect.position+Vector2i(x,z),item.level,player).is_empty() else bad
			var p = corner+Vector2(x+.5,z+.5)*.25
			art.box(p.x,base+.012,p.y,.23,.024,.23,tint)
	for s in [-1,1]:
		box((width*.5-.012)*s,.017,0,.024,.034,depth,color)
		box(0,.017,(depth*.5-.012)*s,width,.034,.024,color)
	art.box(corner.x+.055,base+.025,corner.y+.055,.09,.05,.09,'fff5bd')
	if item.kind == home.BOARD: return
	# Keep the outline readable from either side of a solid wall.
	if item.kind in [home.WALL,home.WINDOW]:
		var y = item.sill*home.CELL if item.kind == home.WINDOW else 0.0
		var h = item.panes*home.CELL if item.kind == home.WINDOW else home.RISE
		for edge in [-1,1]:
			box(edge*(width*.5-.015),y+h*.5,0,.03,h,.28,color)
			box(0,y+h*.5+edge*(h*.5-.015),0,width,.03,.28,color)
		if item.kind == home.WALL:
			for i in range(1,home.HEIGHT): box(0,i*home.CELL,0,width,.009,.26,color)
	art.begin_volume()
	if item.kind == home.WINDOW:
		box(0,(item.sill+item.panes*.5)*home.CELL,0,width,item.panes*home.CELL,.26,color)
	elif item.kind == home.ROOF:
		box(0,home.RISE+.112,0,width,.224,depth,color)
	elif item.kind == home.STAIRS: stairs(home,color)
	else:
		var h = home.FURNITURE_HEIGHT.get(item.kind,home.RISE)
		box(0,h*.5,0,width,h,depth,color)

func draw(home,layer):
	art = layer
	var windows = []
	for item in home.parts:
		if item.kind == home.WINDOW: windows.append(item)
	for item in home.parts:
		if home.editing:
			if item.level > home.level: continue
			if item.level < home.level and item.kind not in [home.ROOF,home.STAIRS,home.BOARD]: continue
			if item.level < home.level-1: continue
		if not home.editing and home.inside and item.level > home.visible_level: continue
		align_piece(item)
		var cut = home.inside and item.level == home.visible_level
		if item.kind == home.BOARD: floorboards()
		elif item.kind == home.ROOF:
			if not cut or home.editing: tiles(home.editing and item.level == home.level,home.RISE)
		elif item.kind == home.STAIRS: stairs(home)
		elif item.kind == home.WALL: wall(item,windows,home.RISE)
		elif item.kind == home.WINDOW: window(item)
		elif item.kind == home.DOOR: door(item.opened,home.RISE)
		else: furniture(home,item.kind)
	grid(home)
