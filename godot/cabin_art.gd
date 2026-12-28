extends RefCounted

# Draw in local metres; +Z faces the front of a cabinet or the foot of a stair.
var art
var offset = Vector2.ZERO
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
	art.box(p.x+offset.x,base+y,p.y+offset.y,d if right.y else w,h,w if right.y else d,color)

func floorboards(finish):
	var bottom = -.28 if base == .25 else -.10
	box(0,(bottom-.04)*.5,0,width,-.04-bottom,depth,'854739')
	if finish == 1:
		box(0,-.02,0,width,.04,depth,'cabd75')
		for i in roundi(depth*16): box(0,.001,(i+.5)/16.0-depth*.5,width-.09,.002,.012,'acaa62')
		for s in [-1,1]: box(s*(width*.5-.023),.002,0,.046,.004,depth,'385957')
		return
	if finish == 2:
		box(0,-.023,0,width,.034,depth,'525363')
		for i in roundi(width*4):
			for j in roundi(depth*4):
				box((i+.5)*.25-width*.5,-.01,(j+.5)*.25-depth*.5,.243,.02,.243,'829197' if (i+j)%2 else '93a4a6')
		return
	for j in roundi(depth*4):
		var z = j*.25-depth*.5+.125
		box(0,-.02,z,width,.04,.244,'b57449' if j%2 else 'ca8b53')
		box(0,.001,z-.109,width,.003,.018,'e3ac6b')
		for side in [-1,1]: box(side*(width*.5-.06),.002,z,.025,.006,.025,'874c37')

func wall(item,windows,rise):
	var count = roundi(width*4)
	var lintel = rise-.14
	var panel = ['f8daa1','97563d','eeeada'][item.finish]
	box(0,.09,0,width,.18,.25,'754236')
	box(0,.045,0,width,.09,.274,'452e32')
	box(0,.182,0,width,.035,.265,'ba7745')
	for i in count:
		var x = i*.25-width*.5+.125
		var sill = lintel
		for opening in windows:
			if opening.level != item.level or not opening.bounds().has_point(center+right*x): continue
			sill = opening.sill*.25
			var top = sill+opening.panes*.25
			box(x,(lintel+top)*.5,0,.25,lintel-top,.18,panel)
			break
		box(x,(sill+.18)*.5,0,.25,sill-.18,.18,panel)
		if sill == lintel and (i == 0 or i == count-1):
			box(x+(-.08 if i == 0 else .08),(lintel+.18)*.5,0,.084,lintel-.18,.23,'774130')
	box(0,rise-.07,0,width,.14,.25,'633735')
	box(0,lintel-.03,0,width,.06,.26,'492c30')
	box(0,lintel+.025,0,width,.035,.275,'c58b55')
	if item.finish == 1:
		for i in count:
			var x = (i+.5)*.25-width*.5
			box(x,.216,0,.225,.026,.203,'e8a45c')

func window(item):
	var h = item.panes*.25
	var sill = item.sill*.25
	if item.finish:
		for j in roundi(width*4):
			var paper = ['ffad5230','ffc86935','ffdd8540'][j%3] if item.finish == 1 else ['4a485e','64596b','8a7070'][j%3]
			box((j+.5)*.25-width*.5,sill+h*.5,0,.25,h,.026,paper)
			box((j+.5)*.25-width*.5,sill+h*.76,0,.235,.044,.032,'ffe19858' if item.finish == 1 else 'ba9380')
	for side in [-1,1]: box(side*(width*.5-.026),sill+h*.5,0,.052,h,.24,'512c2b')
	for y in [sill,sill+h]: box(0,y,0,width,.08,.29,'814633')
	for j in roundi(width*4)+1:
		box(j*.25-width*.5,sill+h*.5,0,.04,h,.1,'834737')
	for j in range(1,item.panes,2): box(0,sill+j*.25,0,width,.026,.10,'b76b3f')
	box(0,sill-.06,0,width+.06,.07,.36,'ca8853')

func entrance(item,home,preview = false):
	var rise = home.RISE
	var gate = item.finish == home.GATE
	if gate:
		for s in [-1,1]:
			box(s*.94,1.25,0,.17,2.5,.22,'c24829')
			box(s*.94,.22,0,.23,.44,.25,'403645')
			for y in [.45,2.06,2.36]: box(s*.94,y,0,.22,.065,.26,'e79843')
		box(0,2.02,0,2.65,.12,.18,'b53820')
		box(0,2.42,0,2.9,.18,.26,'d35528')
		box(0,2.56,0,3.14,.12,.38,'343043')
		for s in [-1,1]: box(s*1.47,2.64,0,.28,.055,.4,'57485a')
	elif item.finish:
		var dye = ['','496339','a53233','235c6b','a95b2c'][item.finish]
		for i in 4:
			box(0,2.08-i*.065,.17+i*.135,2.36,.09,.155,'3d3033' if i == 0 else dye)
		for i in 6:
			var x = (i-2.5)*.38
			var y = 1.64+.015*(i%3)
			box(x,y,.58,.365,.45,.044,dye)
			box(x,y-.185,.607,.363,.03,.015,'efcf89')
			box(x,y+.026,.608,.088,.088,.019,'ffdda0')
			box(x,y+.026,.62,.046,.046,.012,dye)
	if item.inscription and not preview:
		var height = 2.24 if gate else 2.16
		var span = 1.63 if gate else 2.57
		var z = .18 if gate else .82
		for side in [1,-1] if gate else [1]:
			box(0,height,side*z,span,.51,.108,'c48c46')
			box(0,height,side*(z+.06),span-.064,.45,.027,'482830')
			for s in [-1,1]: box(s*(span*.5-.085),height,side*(z+.08),.052,.054,.018,'f8c66d')
			var p = center+offset+front*(side*(z+.083))
			var yaw = -item.turn*PI*.5 + (PI if side < 0 else 0.0)
			art.sign_text(item.inscription,Vector3(p.x,base+height,p.y),.31,yaw)
	if gate and item.opened: return
	var h = rise-.14
	for s in [-1,1]: box(s*.95,h*.5,0,.10,h,.25,'603632')
	box(0,rise-.07,0,width,.14,.25,'613431')
	box(0,h-.045,0,width,.09,.29,'cd8642')
	if item.opened: return
	for s in [-1,1]:
		box(s*.45,h*.5,0,.89,h,.13,'ac633e')
		box(s*.45,1.15,0,.78,.96,.15,'ffca783c')
		for i in 5: box(s*(.113+i*.17),.415,0,.151,.42,.153,'864332' if i%2 else '994b32')
		for y in [.2,1.68]: box(s*.77,y,0,.17,.065,.201,'493339')
		for i in 5: box(s*(.06+i*.195),1.15,0,.032,1.0,.185,'834531')
		for y in [.16,.67,1.15,1.63]: box(s*.45,y,0,.9,.06,.19,'774131')
		box(s*.12,.8,0,.056,.26,.225,'ecc36a')


func tiles(low,rise,item,cells):
	var finish = item.finish
	var tile = ['344762','913f36','302e3b'][finish]
	var ridge = ['526d85','d26945','555260'][finish]
	var edge = ['758899','f09a66','84828b'][finish]
	if low:
		for s in [-1,1]:
			box(s*(width*.5-.04),.38,0,.08,.05,depth,ridge)
			box(0,.38,s*(depth*.5-.04),width,.05,.08,ridge)
		return
	box(0,rise+.035,0,width,.07,depth,'573639')
	var step = Vector3i(int(front.x),int(front.y),0)
	var axis = item.turn%2
	for j in roundi(depth*4):
		var z = j*.25-depth*.5+.125
		for k in roundi(width*4):
			var x = k*.25-width*.5+.125
			var local = Vector2i(((right*x+front*z)*4+Vector2(item.rect.size)*.5).floor())+item.rect.position
			var cell = Vector3i(local.x,local.y,item.level)
			var row = 0
			while cells.get(cell+step*(row+1)) == axis and cells.get(cell-step*(row+1)) == axis: row += 1
			var y = rise+.12+row*.108
			var direction = 1 if cells.get(cell+step*(row+1)) != axis else -1
			var peak = cells.get(cell-step*direction*(row+2)) != axis
			box(x,(y+rise+.07)*.5,z,.25,y-rise+.03,.25,tile)
			box(x,y+.051,z,.066,.074,.25,ridge)
			box(x,y+.052,z+direction*.104,.25,.028,.044,ridge)
			box(x,y+.078,z+direction*.098,.065,.028,.045,edge)
			if not row:
				for side in [-1,1]:
					if cells.get(cell+step*side) == axis: continue
					box(x,rise+.05,z+side*.192,.25,.11,.15,tile)
					box(x,rise+.11,z+side*.192,.09,.066,.16,ridge)
					box(x,rise+.077,z+side*.275,.106,.102,.026,edge)
					box(x,rise+.077,z+side*.292,.063,.064,.015,tile)
					box(x,rise-.035,z+side*.147,.096,.072,.18,'b77443')
			if peak: box(x,y+.135,z,.247,.105,.185,ridge)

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

func furniture(home,kind,finish = 0,preview = false,off = false):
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
	elif kind == home.CABINET:
		box(0,.93,0,1,1.86,.45,'713a31')
		box(0,1.86,0,1.04,.08,.51,'ab6341')
		for s in [-1,1]:
			box(s*.242,1.12,.229,.45,1.34,.035,'bf794a')
			box(s*.242,1.12,.25,.35,1.24,.025,'965034')
			box(s*.11,.96,.281,.05,.14,.04,'eec878')
		box(0,.245,.23,.93,.31,.047,'ae6341')
		box(0,.245,.27,.25,.05,.05,'eec878')

	elif kind == home.BOOKCASE:
		box(0,.9,-.2,.98,1.8,.08,'512f2e')
		for s in [-1,1]: box(s*.46,.9,0,.08,1.8,.48,'874735')
		var spines = ['bb5947','e9b969','477d84','ece0b4','738951']
		for row in 5:
			var y = .04+row*.43
			box(0,y,0,.84,.08,.47,'b57143')
			if row == 4: break
			for i in 7:
				var h = .22+.04*((i+row)%4)
				box((i-3)*.116,y+.04+h*.5,.015,.106,h,.32,spines[(i+3*row)%5])
	elif kind == home.SOFA:
		box(0,.13,0,1.43,.26,.69,'385260')
		box(0,.57,-.27,1.48,.62,.2,'397678')
		for s in [-1,1]:
			box(s*.31,.35,.09,.6,.18,.55,'73afa1')
			box(s*.66,.41,.09,.16,.38,.54,'518e87')
			box(s*.31,.65,-.15,.59,.38,.13,'68a59a')
	elif kind == home.TV:
		box(0,.19,0,.96,.38,.64,'814633')
		box(0,.2,.32,.84,.21,.02,'392d35')
		box(0,.74,0,.9,.72,.62,'383744')
		box(-.065,.75,.32,.67,.53,.05,'789ca6')
		box(-.18,.94,.35,.34,.032,.01,'b2d5cd')
		for y in [.63,.81]: box(.36,y,.33,.09,.09,.06,'bfb492')
	elif kind == home.DESK:
		box(0,.74,0,1.24,.08,.72,'c78852')
		box(-.55,.35,0,.08,.7,.68,'7c4334')
		box(.38,.35,0,.4,.7,.64,'754031')
		for y in [.14,.36,.58]:
			box(.38,y,.33,.36,.19,.04,'a85e3c')
			box(.38,y,.36,.13,.035,.025,'dfac63')
		box(-.16,.79,.04,.46,.02,.32,'fff0c7')
		box(.35,.82,-.12,.29,.08,.23,'457583')
	elif kind in [home.STOVE,home.SINK]:
		var stove = kind == home.STOVE
		box(0,.38,0,.96,.76,.64,'546067' if stove else '548982')
		box(0,.79,0,1,.06,.73,'c8d5cd')
		for s in [-1,1]:
			box(s*.235,.39,.325,.44,.64,.035,'818888' if stove else '80b7a4')
			box(s*.12,.64,.35,.1,.045,.04,'363749')
		if stove:
			for s in [-1,1]:
				box(s*.24,.84,0,.33,.04,.34,'303445')
				box(s*.24,.88,0,.19,.04,.2,'646671')
		else:
			box(0,.83,.05,.72,.02,.44,'516b7a')
			box(0,.845,.05,.62,.01,.34,'8cb2bb')
			box(0,.96,-.26,.065,.28,.06,'8093a1')
			box(0,1.11,-.15,.07,.06,.27,'b0c6ce')
	elif kind == home.FRIDGE:
		box(0,.85,-.05,.7,1.7,.62,'97aca9')
		for door in [Vector2(.55,1.04),Vector2(1.39,.56)]:
			box(0,door.x,.29,.68,door.y,.08,'edeed6')
			box(-.26,door.x,.35,.05,.29,.04,'647585')
		box(.12,1.38,.34,.24,.21,.016,'ffd691')
		box(.12,1.48,.355,.06,.05,.02,'b34c40')
	elif kind == home.PLANT:
		box(0,.14,0,.29,.28,.29,'aa5337')
		box(0,.3,0,.36,.08,.36,'da8250')
		box(0,.6,0,.05,.52,.05,'597336')
		for i in 5:
			var s = 1 if i%2 else -1
			box(s*.095,.45+i*.1,0,.27,.12,.19,'489066' if s == 1 else '87b955')
	elif kind == home.LAMP:
		box(0,.04,0,.38,.08,.38,'633f38')
		box(0,.58,0,.065,1,.065,'815337')
		box(0,1.26,0,.39,.42,.39,'938779' if off else 'ffdb8930')
		for y in [1.04,1.48]: box(0,y,0,.43,.04,.43,'734535')
	elif kind == home.SCREEN:
		for s in [-1,1]: box(s*.53,.04,0,.13,.08,.25,'673b30')
		box(0,.83,0,1.2,1.5,.055,'dbbd77')
		for i in 11: box((i-5)*.116,.84,0,.035,1.52,.08,'9d743d')
		for y in [.17,.8,1.54]: box(0,y,0,1.24,.07,.1,'744636')
	elif kind == home.BENCH:
		for s in [-1,1]: box(s*.46,.19,0,.12,.38,.42,'743e32')
		for i in 3: box(0,.425,(i-1)*.16,1.24,.09,.145,'c5834c')
	elif kind == home.PLANTER:
		box(0,.15,0,.94,.3,.43,'9c543b')
		box(0,.3,0,1,.08,.48,'cc8b54')
		box(0,.35,0,.89,.02,.37,'58382e')
		for i in 5:
			var x = (i-2)*.17
			var z = .08 if i%2 else -.08
			box(x,.45,z,.15,.18,.17,'5f9048')
			box(x,.59,z,.14,.12,.14,'ef8b94' if i%2 else 'fff1cd')
	elif kind == home.FENCE:
		for i in roundi(width*4): box((i+.5)*.25-width*.5,.41,0,.14,.82,.12,'cd9351')
		for y in [.21,.63]: box(0,y,-.08,width,.09,.07,'845033')
	elif kind == home.LANTERN and finish:
		box(0,.09,0,.4,.18,.4,'484052')
		box(0,.45,0,.13,.66,.13,'753733')
		for i in 7:
			var w = .31 if i in [0,6] else .4
			box(0,.64+i*.06,0,w,.058,w,'864a3b' if off else ('ffaf4600' if i%2 else 'f0552900'))
		box(0,1.065,0,.44,.07,.44,'412934')
	elif kind == home.LANTERN:
		box(0,.06,0,.44,.12,.44,'606778')
		box(0,.35,0,.19,.46,.19,'858d90')
		box(0,.62,0,.4,.08,.4,'656e77')
		box(0,.78,0,.27,.24,.27,'625954' if off else 'ffca6933')
		for x in [-.14,.14]:
			for z in [-.14,.14]: box(x,.78,z,.05,.24,.05,'545e65')
		box(0,.95,0,.5,.1,.5,'646d77')
		box(0,1.05,0,.23,.1,.23,'8f9794')
	if not preview and not off and kind in [home.LAMP,home.LANTERN]:
		var p = center+offset+front*.22
		art.glow(p.x,base+(1.26 if kind == home.LAMP else .84),p.y,'ffac42',1.05)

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
	grid_plane = MeshInstance3D.new()
	grid_plane.mesh = surface
	grid_plane.position = Vector3(middle.x,home.level*home.RISE+home.DECK+.013,middle.y)
	grid_plane.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	art.add_child(grid_plane)

func exit_guides(home,item):
	for upper in [false,true]:
		var strip = item.exit_strip(upper)
		var mid = home.ORIGIN+(Vector2(strip.position)+Vector2(strip.size)*.5)*home.CELL
		var size = Vector2(strip.size)*home.CELL
		var y = item.elevation()+.04+(home.RISE if upper else 0.0)
		var color = 'ff594d' if home.exit_error(item,upper) else 'ffe286'
		art.box(mid.x,y,mid.y,size.x-.02,.02,size.y-.02,color)

func ghost(home,layer,player):
	art = layer
	if home.tool:
		group_ghost(home)
		return
	if home.demolishing and not home.removal:
		var cell = home.focus_bounds().get_center()
		art.box(cell.x,home.DECK+home.level*home.RISE+.02,cell.y,.23,.04,.23,'ffc063')
		return
	var item = home.removal if home.demolishing else home.preview()
	align_piece(item)
	var good = 'ff9638' if home.demolishing else '52f6bc'
	var bad = 'ff594d'
	var color = bad if home.reason else good
	if item.kind == home.STAIRS and not home.demolishing: exit_guides(home,item)
	var corner = item.bounds().position
	var material_ok = not home.demolishing and item.kind == home.WALL and home.material_error(home.price(item)).is_empty()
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
	if item.kind == home.BOARD:
		if item.finish and not home.demolishing:
			art.begin_volume()
			floorboards(item.finish)
		return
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
		if item.finish and not home.demolishing: window(item)
		else: box(0,(item.sill+item.panes*.5)*home.CELL,0,width,item.panes*home.CELL,.26,color)
	elif item.kind == home.ROOF:
		if home.demolishing: box(0,home.RISE+.112,0,width,.224,depth,color)
		else: tiles(false,home.RISE,item,home.index.roofs)
	elif item.kind == home.STAIRS: stairs(home,color)
	elif item.kind in home.FURNITURE_HEIGHT and not home.demolishing:
		furniture(home,item.kind,item.finish,true)
	elif item.kind == home.DOOR and not home.demolishing:
		entrance(item,home,true)
	elif item.kind == home.WALL and item.finish and not home.demolishing:
		wall(item,[],home.RISE)
	else:
		var h = home.FURNITURE_HEIGHT.get(item.kind,home.RISE)
		box(0,h*.5,0,width,h,depth,color)

func draw(home,layer):
	structure(home,layer)
	grid(home)

func group_ghost(home):
	var draft = home.draft
	var good = 'ff9638' if home.tool == KEY_K else '52f6bc'
	var color = 'ff594d' if home.reason else good
	var rect = home.focus_bounds()
	var mid = rect.get_center()
	var y = home.DECK+home.level*home.RISE
	for s in [-.5,.5]:
		art.box(mid.x,y+.04,mid.y+s*rect.size.y,rect.size.x,.03,.027,color)
		art.box(mid.x+s*rect.size.x,y+.04,mid.y,.027,.03,rect.size.y,color)
	var pos = home.ORIGIN+(Vector2(home.cursor)+Vector2.ONE*.5)*home.CELL
	art.box(pos.x,y+.06,pos.y,.18,.032,.18,'fff5bd')
	for item in draft.added:
		if item.kind == home.STAIRS: exit_guides(home,item)
	art.begin_volume()
	for item in (draft.added if draft.added else draft.removed):
		align_piece(item)
		var tint = ('ff594d' if item == draft.conflict else good) if draft.conflict else color
		if home.tool in [KEY_P,KEY_EQUAL]:
			if item.kind == home.LANTERN: furniture(home,item.kind,item.finish,true,item.opened)
			elif item.kind == home.ROOF: tiles(false,home.RISE,item,home.index.roofs)
			elif item.kind == home.DOOR: entrance(item,home,true)
			else: draw_item(home,item)
		elif item.kind == home.ROOF: box(0,home.RISE+.075,0,width,.15,depth,tint)
		elif item.kind == home.BOARD: box(0,.014,0,width-.005,.03,depth-.005,tint)
		elif item.kind == home.WINDOW: box(0,(item.sill+item.panes*.5)*home.CELL,0,width,item.panes*home.CELL,.26,tint)
		elif item.kind == home.STAIRS: stairs(home,tint)
		elif home.tool != KEY_K and item.kind in home.FURNITURE_HEIGHT: furniture(home,item.kind,item.finish,true,item.opened)
		elif home.tool != KEY_K and item.kind == home.DOOR: entrance(item,home,true)
		else:
			var h = home.FURNITURE_HEIGHT.get(item.kind,home.RISE)
			box(0,h*.5,0,width,h,depth,tint)

func windows_at(home,item):
	var windows = []
	for other in home.index.query(item.rect,item.level):
		if other.kind == home.WINDOW: windows.append(other)
	return windows

func structure(home,layer):
	art = layer
	for item in home.parts:
		if view_mode(home,item.level) & category(home,item): draw_item(home,item)

func draw_item(home,item):
	align_piece(item)
	if item.kind == home.BOARD: floorboards(item.finish)
	elif item.kind == home.ROOF:
		tiles(home.editing and item.level == home.level,home.RISE,item,home.index.roofs)
	elif item.kind == home.STAIRS: stairs(home)
	elif item.kind == home.WALL: wall(item,windows_at(home,item),home.RISE)
	elif item.kind == home.WINDOW: window(item)
	elif item.kind == home.DOOR: entrance(item,home)
	else: furniture(home,item.kind,item.finish,false,item.opened)

const Art = preload('res://art.gd')
# Independent batches let a stair landing stay visible when the rest of its
# storey is hidden. A roof has a solid and an editing-outline representation.
const SUPPORT = 1
const CONTENT = 2
const SOLID = 4
const OUTLINE = 8
const FULL = SUPPORT | CONTENT | SOLID
var chunks = {}
var editing = false
var grid_plane: MeshInstance3D

func view_mode(home,level: int) -> int:
	if not home.editing:
		if not home.inside or level < home.visible_level: return FULL
		return SUPPORT | CONTENT if level == home.visible_level else 0
	if level == home.level: return SUPPORT | CONTENT | OUTLINE
	if home.visibility == home.ALL_LEVELS or (home.visibility == home.BELOW and level < home.level): return FULL
	if home.visibility == home.ADJACENT and level == home.level-1: return SUPPORT | SOLID
	return 0

func category(home,item) -> int:
	if item.kind == home.BOARD or item.kind == home.STAIRS: return SUPPORT
	if item.kind == home.ROOF: return SOLID | OUTLINE
	return CONTENT

class Chunk:
	var built = 0
	var batches = {}

func update_chunk(home,layer,key,chunk,mode):
	var missing = mode & ~chunk.built
	if missing:
		var region = Rect2i(key.x*8,key.y*8,8,8)
		for item in home.index.query(region,key.z):
			if not region.has_point(item.rect.position): continue
			var part = category(home,item) & missing
			if not part: continue
			if not chunk.batches.has(part):
				art = Art.new()
				art.cube = layer.cube
				art.sight = layer.sight
				chunk.batches[part] = art
				layer.add_child(art)
			else: art = chunk.batches[part]
			draw_item(home,item)
		chunk.built |= missing
	for part in chunk.batches:
		var batch = chunk.batches[part]
		if part & missing: batch.finish()
		batch.visible = bool(part & mode)
		if batch.visible and batch.lamps:
			layer.halos.append_array(batch.halos)
			layer.lamps.append_array(batch.lamps)

func redraw(home,world,layer):
	if not layer or editing != home.editing:
		if layer: layer.free()
		editing = home.editing
		chunks.clear()
		layer = Art.new()
		world.add_child(layer)
		if editing:
			layer.cube = BoxMesh.new()
			layer.sight = ShaderMaterial.new()
			layer.sight.shader = preload('res://sightline.gdshader')
			layer.cube.material = layer.sight
		else:
			layer.cube = world.cube
			layer.sight = world.sight
		art = layer
		grid(home)
		layer.finish()
		for item in home.parts: home.dirty[home.chunk(item)] = true
	if editing: grid_plane.position.y = home.level*home.RISE+home.DECK+.013
	layer.halos.clear()
	layer.lamps.clear()
	for key in home.dirty:
		if chunks.has(key):
			for batch in chunks[key].batches.values(): batch.free()
		chunks[key] = Chunk.new()
	home.dirty.clear()
	for key in chunks: update_chunk(home,layer,key,chunks[key],view_mode(home,key.z))
	return layer

func redraw_ghost(home,world,layer,player):
	if not home.editing:
		if layer: layer.free()
		return null
	if not layer:
		layer = preload('res://cabin_ghost.gd').new()
		world.add_child(layer)
	layer.reset()
	ghost(home,layer,player)
	layer.finish()
	return layer
