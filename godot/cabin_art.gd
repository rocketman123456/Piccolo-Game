extends RefCounted

const Bag = preload('res://bag.gd')
const Fixtures = preload('res://sacred_fixtures.gd')

# Draw in local metres; +Z faces the front of a cabinet or the foot of a stair.
var art
var offset = Vector2.ZERO
var height_offset := 0.0
var emit_lights := true
var show_boundary := true
var hall_entry
var center: Vector2
var base: float
var right: Vector2
var front: Vector2
var width: float
var depth: float
var mountain: WeakRef
var board_bottom: float

func _surface(home) -> float:
	if mountain: return home.surface(home.cursor,home.level)
	return height_offset+home.DECK+home.level*home.RISE

func align_piece(item):
	var bounds = item.bounds()
	center = bounds.get_center()
	board_bottom = -.10 if item.level else -.28
	if mountain:
		var home = mountain.get_ref()
		base = home.surface(item.rect.position,item.level)
		if not item.level and item.kind == home.BOARD: board_bottom = home.foundation(item)
	else: base = item.elevation()+height_offset
	right = [Vector2.RIGHT,Vector2.DOWN,Vector2.LEFT,Vector2.UP][item.turn]
	front = Vector2(-right.y,right.x)
	width = absf(bounds.size.dot(right))
	depth = absf(bounds.size.dot(front))

func box(x,y,z,w,h,d,color):
	var p = center+right*x+front*z
	art.box(p.x+offset.x,base+y,p.y+offset.y,d if right.y else w,h,w if right.y else d,color)

func glow(x,y,z,color,radius):
	if not emit_lights: return
	var p = center+offset+right*x+front*z
	art.glow(p.x,base+y,p.y,color,radius)

func floorboards(finish):
	var bottom = board_bottom
	box(0,(bottom-.04)*.5,0,width,-.04-bottom,depth,'854739')
	# Tile the surface edge to edge. Thin overlays and deep subpixel gaps
	# alternated between highlight and shadow as the camera moved.
	if finish == 1:
		for i in roundi(depth*8):
			box(0,-.02,(i+.5)/8.0-depth*.5,width-.10,.04,.125,'cabd75' if i%2 else 'bfb66e')
		for s in [-1,1]: box(s*(width*.5-.025),-.02,0,.05,.04,depth,'385957')
		return
	if finish == 2:
		for i in roundi(width*4):
			for j in roundi(depth*4):
				box((i+.5)*.25-width*.5,-.02,(j+.5)*.25-depth*.5,.25,.04,.25,'~aebdbb' if (i+j)%2 else '~c3cec6')
		return
	for j in roundi(depth*4):
		var z = j*.25-depth*.5
		box(0,-.02,z+.006,width,.04,.012,'71483a')
		box(0,-.02,z+.131,width,.04,.238,'~b97a51' if j%2 else '~c68a5b')

func _strip(x,i,low,high,finish):
	if high <= low: return
	if finish == 5:
		box(x,(low+high)*.5,0,.25,high-low,.15,'eed5ac' if i%2 else 'e5c89d')
		box(x,(low+high)*.5,0,.042,high-low,.19,'943628')
		for row in range(ceili((low+.03)*2),floori((high-.03)*2)+1):
			box(x,row*.5,0,.25,.049,.207,'b3452b')
		return
	var panel = ['ebd7b4','80503c','e1e5dc','664237','525962'][finish]
	box(x,(low+high)*.5,0,.25,high-low,.18,panel)
	if finish == 1:
		for row in range(floori(low*5),ceili(high*5)):
			var lo = maxf(low+.004,row*.2+.009)
			var hi = minf(high-.004,(row+1)*.2)
			if hi > lo: box(x,(lo+hi)*.5,0,.246,hi-lo,.20,'945e48' if row%2 else 'a16d51')
	elif finish == 3:
		box(x,(low+high)*.5,0,.232,high-low,.198,'c08754' if i%2 else 'b27746')
	elif finish == 4:
		for row in range(floori(low*4),ceili(high*4)):
			var a = maxf(low,row*.25+.009)
			var b = minf(high,row*.25+.241)
			if b <= a: continue
			var side = (i+row)%2
			box(x+(.005 if side == 0 else -.005),(a+b)*.5,0,.24,b-a,.21,'929897' if (i+row)%4 < 2 else '818689')

func wall(item,windows,rise):
	var count = roundi(width*4)
	var lintel = rise-.20
	var lacquer = item.finish == 5
	box(0,.045,0,width,.09,.274,'452e32')
	box(0,.125,0,width,.07,.25,'754236')
	box(0,.18,0,width,.04,.265,'ba7745')
	for i in count:
		var x = i*.25-width*.5+.125
		var sill = lintel
		for opening in windows:
			if opening.level != item.level or not opening.bounds().has_point(center+right*x): continue
			sill = opening.sill*.25
			var top = sill+opening.panes*.25
			_strip(x,i,top,lintel,item.finish)
			break
		_strip(x,i,.20,sill,item.finish)
		if sill == lintel and (i == 0 or i == count-1):
			var post = x+(-.08 if i == 0 else .08)
			box(post,(lintel+.20)*.5,0,.084,lintel-.22,.23,'bd4028' if lacquer else '774130')
			box(post,.291,0,.089,.16,.249,'43363b' if lacquer else '584038')
			box(post,.391,0,.087,.04,.258,'e7ac53' if lacquer else 'bc8458')
			for y in [.274,lintel-.173]: box(post,y,0,.032,.034,.267,'ffca67' if lacquer else '39353a')
	# Keep the cap below the walking surface even under a partial upper floor.
	box(0,rise-.06,0,width-.02,.10,.23,'bd4028' if lacquer else '633735')
	box(0,lintel+.025,0,width,.05,.26,'492c30')
	box(0,lintel+.07,0,width,.04,.275,'c58b55')
	if lacquer:
		box(0,.11,0,width,.096,.283,'7e332b')
		box(0,lintel+.139,0,width,.061,.266,'803029')
		for s in [-1,1]:
			var x = s*(width*.5-.048)
			box(x,lintel-.043,0,.093,.124,.276,'542d2c')
			box(x,lintel-.093,0,.093,.023,.288,'d59b51')
	if item.finish == 1:
		for i in count:
			var x = (i+.5)*.25-width*.5
			box(x,.216,0,.225,.026,.203,'e8a45c')

func window(item):
	var h = item.panes*.25
	var sill = item.sill*.25
	if item.finish:
		for j in roundi(width*4):
			var paper = ['f6a76275','ffbf7581','ffd68d86'][j%3] if item.finish == 1 else ['334358','47576a','687582'][j%3]
			box((j+.5)*.25-width*.5,sill+h*.5,0,.25,h,.026,paper)
			box((j+.5)*.25-width*.5,sill+h*.76,0,.235,.044,.032,'ffe19858' if item.finish == 1 else 'ba9380')
	for side in [-1,1]: box(side*(width*.5-.026),sill+h*.5,0,.052,h-.08,.24,'512c2b')
	for y in [sill,sill+h]: box(0,y,0,width,.08,.29,'814633')
	for j in range(1,roundi(width*4)):
		box(j*.25-width*.5,sill+h*.5,0,.04,h-.08,.1,'834737')
	for j in range(1,item.panes,2): box(0,sill+j*.25,0,width-.104,.026,.12,'b76b3f')
	# Project out from the wall, not sideways into the next window's trim.
	box(0,sill-.06,0,width,.07,.36,'ca8853')
	for side in [-1,1]:
		box(0,sill+h+.055,side*.128,width,.033,.139,'@43444b')
		box(0,sill+h+.038,side*.194,width-.012,.037,.022,'@878a89')
		box(0,sill-.021,side*.132,width-.012,.017,.046,'c4a378')
		box(0,sill+h*.5,side*.061,.024,h,.025,'bb9160')
		if not hall_entry and item.finish and width >= .75:
			# Recessed pulls and the brass catch of a sliding double sash.
			box(0,sill+h*.46,side*.082,.085,.104,.021,'@533c35')
			box(.026*side,sill+h*.46,side*.103,.091,.028,.026,'@ddb276')
			for edge in [-1,1]:
				var pull = edge*(width*.5-.087)
				box(pull,sill+h*.46,side*.035,.048,.136,.052,'@a86640')
				box(pull,sill+h*.46,side*.065,.023,.089,.013,'47332d')
	if hall_entry and item.finish == 1:
		# A second, recessed lattice runs through both faces of the paper sash.
		for i in roundi(width*4):
			box((i+.5)*.25-width*.5,sill+h*.5,0,.022,h,.063,'774030')
		for y in [sill+.12,sill+h-.12]: box(0,y,0,width,.032,.136,'a1442c')
		for s in [-1,1]:
			box(s*(width*.5-.046),sill+h*.5,0,.084,h,.267,'9c3527')
			for y in [sill+.06,sill+h-.06]: box(s*(width*.5-.046),y,0,.092,.055,.28,'d59a51')
		box(0,sill+h+.058,0,width,.051,.34,'4b2b29')
		# Projecting rain hood with a pierced ranma above the paper lights.
		for side in [-1,1]:
			box(0,sill+h+.121,side*.213,width+.18,.065,.334,'273747')
			box(0,sill+h+.087,side*.379,width+.19,.036,.041,'c68847')
			for i in roundi(width*4):
				var x = (i+.5)*.25-width*.5
				box(x,sill+h+.166,side*.218,.052,.042,.346,'627780')
				box(x,sill+h-.061,side*.078,.082,.083,.022,'b44b29')
				box(x,sill+h-.061,side*.094,.037,.037,.014,'ffd781')

func entrance(item,home,preview = false):
	var rise = home.RISE
	var gate = item.finish == home.GATE
	if gate:
		for s in [-1,1]:
			box(s*.94,1.25,0,.17,2.5,.22,'c24829')
			box(s*.94,.22,0,.23,.44,.25,'403645')
			for y in [.45,2.06,2.36]: box(s*.94,y,0,.22,.065,.26,'@e79843')
		box(0,2.02,0,2.65,.12,.18,'b53820')
		box(0,2.42,0,2.9,.18,.26,'d35528')
		box(0,2.56,0,3.14,.12,.38,'343043')
		box(0,2.485,0,3.08,.044,.314,'@df9249')
		for s in [-1,1]:
			var post = s*.94
			box(post,.068,0,.36,.136,.355,'696565')
			box(post,.16,0,.295,.069,.304,'9d9380')
			box(post,2.296,0,.348,.076,.32,'712c26')
			box(post,2.242,0,.282,.041,.291,'@f4c271')
			box(s*1.23,2.025,0,.057,.207,.214,'583339')
			box(s*1.314,2.02,0,.045,.129,.192,'@ffd487')
			for j in 3:
				var x = s*(1.201+.163*j)
				var y = 2.632+.024*j*j
				box(x,y,0,.163,.093,.405,'354451')
				box(x,y+.053,0,.163,.022,.416,'869692')
			box(s*1.59,2.716,0,.05,.13,.42,'@bb9458')
			for face in [-1,1]:
				box(post,2.418,face*.139,.152,.148,.029,'562e30')
				box(post,2.418,face*.161,.087,.087,.023,'@ffca66')
	elif item == hall_entry:
		Fixtures.portico(self)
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
		var z = .18 if gate else (1.04 if item == hall_entry else .82)
		for side in [1,-1] if gate else [1]:
			box(0,height,side*z,span,.51,.108,'@c48c46')
			box(0,height,side*(z+.06),span-.064,.45,.027,'482830')
			for s in [-1,1]: box(s*(span*.5-.085),height,side*(z+.08),.052,.054,.018,'@f8c66d')
			var p = center+offset+front*(side*(z+.083))
			var yaw = -item.turn*PI*.5 + (PI if side < 0 else 0.0)
			art.sign_text(item.inscription,Vector3(p.x,base+height,p.y),.31,yaw)
	if gate and item.opened: return
	var h = rise-.14
	for s in [-1,1]:
		box(s*.95,h*.5,0,.10,h,.25,'603632')
		box(s*.95,.096,0,.128,.192,.281,'@393740')
		box(s*.95,.203,0,.135,.022,.29,'@c89153')
		box(s*.95,h-.144,0,.149,.092,.308,'985033')
		box(s*.95,h-.144,0,.044,.044,.328,'@ebbc6e')
	box(0,rise-.075,0,width-.02,.13,.23,'613431')
	box(0,h-.045,0,width-.012,.09,.29,'cd8642')
	if not gate and item != hall_entry:
		box(0,h-.107,0,width-.18,.034,.172,'443336')
		for s in [-1,1]:
			box(s*.948,1.01,0,.046,.211,.268,'@49393a')
			for y in [.935,1.083]: box(s*.948,y,0,.019,.019,.283,'@e2b674')
			box(s*.783,h-.11,0,.162,.072,.214,'704136')
			box(s*.783,h-.114,0,.118,.021,.222,'@c59259')
	_door_leaves(item.opened,false)

func _door_leaves(opened: bool,low: bool):
	# Tracks face local front and clear even a projecting window sill. Keep
	# the two leaves on separate tracks where adjacent doors share a wall.
	var travel = 1.0 if opened else 0.0
	var scale_z = .5 if opened else 1.0
	for s in [-1,1]:
		var z = .32+s*.06 if opened else 0.0
		var x = s*(travel+.45)
		if low:
			box(x,.48,z,.88,.92,.13*scale_z,'ac633e')
			box(x,.94,z,.89,.08,.19*scale_z,'774131')
		else:
			box(x,.895,z,.89,1.75,.13*scale_z,'ac633e')
			box(x,1.15,z,.78,.96,.15*scale_z,'ffca783c')
			for i in 5: box(s*(travel+.113+i*.17),.415,z,.151,.42,.153*scale_z,'864332' if i%2 else '994b32')
			for y in [.2,1.68]: box(s*(travel+.77),y,z,.17,.065,.201*scale_z,'@493339')
			for i in 5: box(s*(travel+.06+i*.195),1.15,z,.032,1.0,.185*scale_z,'834531')
			for y in [.16,.67,1.15,1.63]: box(x,y,z,.9,.06,.19*scale_z,'774131')
		box(s*(travel+.12),.8,z,.056,.26,.225*scale_z,'@ecc36a')


# A run is measured once per draw, even when divided across many roof pieces.
# Distances are kept in world grid order so opposite rotations share a run.
var runs := [{},{}]
var preview_cells := {}

func _roof_axis(cells,cell: Vector3i):
	if not preview_cells.is_empty() and preview_cells.has(cell): return preview_cells[cell]
	return cells.get(cell)

func _span(cells,cell: Vector3i,axis: int,along: int) -> Vector2i:
	var cache: Dictionary = runs[along]
	if cache.has(cell): return cache[cell]
	var step = Vector3i.RIGHT if along == 0 else Vector3i.UP
	var first = cell
	var last = cell
	while _roof_axis(cells,first-step) == axis: first -= step
	while _roof_axis(cells,last+step) == axis: last += step
	var span = Vector2i(first[along],last[along])
	for i in range(span.x,span.y+1):
		cell[along] = i
		cache[cell] = span
	return span

func _clear_runs():
	for cache in runs: cache.clear()
	preview_cells.clear()

func tiles(low,rise,item,cells):
	var finish = item.finish
	var ridge = ['526d85','d26945','555260','526574'][finish]
	if low:
		for s in [-1,1]:
			box(s*(width*.5-.04),.38,0,.08,.05,depth,ridge)
			box(0,.38,s*(depth*.5-.04),width-.16,.05,.08,ridge)
		return
	const TILES = ['334358','904b41','313541']
	const EDGES = ['8c9eac','df956e','828c98']
	box(0,rise+.035,0,width,.07,depth,'573639')
	var axis = item.turn%2
	var slope = 1-axis
	var across = int(right[axis])
	var forward = int(front[slope])
	var cell = Vector3i(item.rect.position.x,item.rect.position.y,item.level)
	var start = cell
	if across < 0: start[axis] = item.rect.end[axis]-1
	if forward < 0: start[slope] = item.rect.end[slope]-1
	var columns = roundi(width*4)
	for j in roundi(depth*4):
		var z = j*.25-depth*.5+.125
		cell[slope] = start[slope]+forward*j
		var k = 0
		while k < columns:
			var x = k*.25-width*.5+.125
			cell[axis] = start[axis]+across*k
			var span = _span(cells,cell,axis,slope)
			var back = cell[slope]-span.x
			var ahead = span.y-cell[slope]
			var row = mini(ahead,back)
			var direction = forward if ahead <= back else -forward
			var peak = absi(ahead-back) <= 1
			var ends = _span(cells,cell,axis,axis)
			var left = cell[axis]-ends.x
			var right_end = ends.y-cell[axis]
			if finish == 3:
				var hip = mini(8,mini(span.y-span.x,ends.y-ends.x) >> 2)
				# Merge adjacent flat courses, preserving holes and varying slope lengths.
				var n = 1
				var straight = maxi(3,hip)
				if mini(left,right_end) > straight:
					var limit = mini(columns-k,(right_end if across > 0 else left)-straight)
					while n < limit:
						cell[axis] += across
						if _span(cells,cell,axis,slope) != span: break
						n += 1
				_shrine_course(x+.125*(n-1),z,n*.25,rise,row,(span.y-span.x) >> 1,
					mini(left,right_end),hip,across if right_end <= left else -across,
					direction,peak,back+ahead == 0,left+right_end == 0)
				k += n
				continue
			k += 1
			var tile = TILES[finish]
			var edge = EDGES[finish]
			var y = rise+.12+row*.108
			box(x,(y+rise+.12)*.5,z,.25,y-rise-.02,.25,tile)
			box(x,y+.051,z,.066,.074,.25,ridge)
			box(x,y+.052,z+direction*.104,.246,.028,.044,ridge)
			box(x,y+.078,z+direction*.098,.065,.028,.045,edge)
			if not row:
				for side in [-1,1]:
					if side*forward == 1 and ahead or side*forward == -1 and back: continue
					box(x,rise+.05,z+side*.196,.25,.11,.142,tile)
					box(x,rise+.11,z+side*.192,.09,.066,.16,ridge)
					box(x,rise+.077,z+side*.275,.106,.102,.026,edge)
					box(x,rise+.077,z+side*.292,.063,.064,.015,tile)
					box(x,rise-.035,z+side*.147,.096,.072,.18,'b77443')
					box(x,rise-.073,z+side*.247,.25,.093,.045,'603c35')
					box(x,rise-.021,z+side*.274,.25,.027,.046,'ab8054')
					box(x,rise-.119,z+side*.22,.083,.067,.131,'d4a068')
			if left == 0 or right_end == 0:
				for side in [-1,1]:
					if (left if side == -across else right_end) != 0: continue
					box(x+side*.148,y-.016,z,.046,.133,.25,'673b32')
					box(x+side*.161,y+.059,z,.08,.044,.25,edge)
			if peak:
				box(x,y+.135,z,.247,.105,.185,ridge)
				box(x,y+.199,z,.239,.029,.123,edge)

# Irimoya: four lower slopes meet diagonal hips. Above the hips the two
# gable faces rise vertically to a capped ridge with upswept ends.
func _shrine_course(x,z,w,rise,row,half_span,end,hip,side,direction,peak,single_row,single_column):
	var level = end if end < hip and row > end else row
	var pitch = minf(.125,2.05/maxi(1,half_span))
	var curl = maxf(0,1.0-end*.25)
	var lift = .28*curl*curl*maxf(0,1.0-row*.2)
	var top = rise+.16+level*pitch*(.55+.45*level/maxi(1,half_span))+lift
	box(x,(top+rise+.07)*.5,z,w,top-rise-.07,.25,'29394c')
	box(x,top+.022,z,w,.044,.25,'435766' if level%2 else '394e60')
	# Clay rolls follow the fall of each slope, turning at the diagonal hip.
	if end < hip and row > end:
		box(x,top+.063,z,.25,.056,.068,'687e88')
	else:
		for i in roundi(w*4):
			box(x-w*.5+.125+i*.25,top+.063,z,.068,.056,.25,'687e88')
	if row == 0:
		for s in [-1,1] if single_row else [direction]:
			_eave(x,top,z,w,s,false)
	if end == 0:
		for s in [-1,1] if single_column else [side]:
			_eave(x,top,z,.25,s,true)
			if not row:
				for d in [-1,1] if single_row else [direction]:
					box(x+s*.29,top-.03,z+d*.29,.33,.22,.33,'344659')
					box(x+s*.327,top+.12,z+d*.327,.185,.142,.185,'70828b')
					box(x+s*.356,top+.216,z+d*.356,.092,.075,.092,'@dda454')
					# Suspended corner bell and red paper wind strip.
					var bx = x+s*.356
					var bz = z+d*.356
					box(bx,top-.249,bz,.025,.218,.025,'@ad814c')
					box(bx,top-.395,bz,.142,.124,.142,'@4b776d')
					box(bx,top-.472,bz,.188,.032,.188,'@e6b95c')
					box(bx,top-.522,bz,.042,.069,.042,'664230')
					box(bx,top-.653,bz,.069,.194,.023,'ca3c29')
	if end == row and end < hip:
		box(x,top+.096,z,.25,.104,.25,'7c8e94')
	if end == hip and row > hip:
		var h = top-(rise+.16+hip*pitch*(.55+.45*hip/maxi(1,half_span)))
		box(x+side*.123,top-h*.5,z,.036,h,.25,'f1d5a1')
		box(x+side*.145,top-.03,z,.061,.114,.25,'ba4129')
		box(x+side*.158,top-h+.035,z,.068,.07,.25,'70322c')
		box(x+side*.175,top+.032,z,.052,.032,.25,'@dda453')
		if peak or (row-hip)%4 == 0:
			box(x+side*.166,top-h*.5,z,.072,h,.097,'8b382c')
			box(x+side*.18,top-.098,z,.081,.064,.114,'@e4a759')
	if peak and end >= hip:
		box(x,top+.131,z,w,.176,.24,'253344')
		box(x,top+.24,z,w,.051,.244,'81959c')
		if end == hip:
			box(x+side*.122,top+.237,z,.245,.284,.25,'526574')
			box(x+side*.228,top+.373,z,.089,.137,.14,'@e7b456')
			for j in 3:
				box(x+side*(.29+j*.088),top+.364+j*.082,z,.104,.128,.152-j*.027,'@d4a255' if j<2 else '@ffdc88')
			box(x+side*.254,top+.241,z,.037,.127,.127,'@e8b25d')
			box(x+side*.279,top+.241,z,.021,.066,.066,'82362d')

# The tile lip, cedar fascia and projecting rafter tails belong to the roof
# edge itself, so a cutaway or a newly opened roof hole needs no extra batch.
func _eave(x,y,z,w,s,lateral):
	_eave_box(x,y-.032,z,w,.152,.33,s*.29,lateral,'2c3a4a')
	_eave_box(x,y-.144,z,w,.079,.286,s*.304,lateral,'863829')
	_eave_box(x,y-.094,z,w,.032,.031,s*.455,lateral,'d59c51')
	_eave_box(x,y-.169,z,w,.038,.047,s*.454,lateral,'492733')
	_eave_box(x,y-.273,z,w,.064,.211,s*.203,lateral,'ad3927')
	for i in roundi(w*4):
		var u = (i+.5)*.25-w*.5
		var rx = x if lateral else x+u
		var rz = z+u if lateral else z
		_eave_box(rx,y+.061,rz,.082,.064,.365,s*.307,lateral,'758993')
		_eave_box(rx,y+.035,rz,.114,.109,.046,s*.489,lateral,'95a29e')
		_eave_box(rx,y+.035,rz,.067,.064,.017,s*.515,lateral,'38485a')
		_eave_box(rx,y-.211,rz,.099,.076,.362,s*.26,lateral,'e6b981')
		_eave_box(rx,y-.211,rz,.105,.079,.023,s*.451,lateral,'f8dda6')
		_eave_box(rx,y+.035,rz,.031,.032,.012,s*.529,lateral,'e9be72')

func _eave_box(x,y,z,w,h,d,outward,lateral,color):
	if lateral: box(x+outward,y,z,d,h,w,color)
	else: box(x,y,z+outward,w,h,d,color)

func stairs(home,tint=''):
	for i in home.HEIGHT:
		var z = depth*.5-(i+.5)*home.CELL
		var h = (i+1)*home.CELL
		if tint:
			box(0,h*.5,z,width,h,home.CELL,tint)
			continue
		box(0,h-(home.CELL+.044)*.5,z,width,home.CELL-.044,home.CELL,'894831')
		box(0,h-.022,z,width,.044,home.CELL,'d39b65')
		box(0,h-.024,z+home.CELL*.5-.009,width-.022,.036,.024,'eebd7f')
		for s in [-1,1]:
			var x = (width*.5-.046)*s
			box(x,h+.34,z,.07,.68,.064,'673936')
			box(x,h+.69,z,.092,.102,home.CELL,'a76241')
			box(x,h+.74,z,.097,.023,home.CELL,'d4945e')
			if i == 0 or i == home.HEIGHT-1:
				box(x,h+.598,z,.091,.054,.086,'d1a15b')
				box(x,h+.12,z,.096,.22,.096,'573436')

# A ground-level piece may straddle a deck edge. Only fill unsupported runs:
# drawing a solid plinth under the whole footprint would duplicate the deck face.
func _footing(home,item):
	var rect: Rect2i = item.rect
	for z in range(rect.position.y,rect.end.y):
		var start = rect.position.x
		for x in range(start,rect.end.x+1):
			if x < rect.end.x and not home.index.find_kind(Vector2i(x,z),0,home.BOARD): continue
			if start < x:
				var p = home.lot_origin+offset+Vector2((start+x)*.5,z+.5)*home.CELL
				art.box(p.x,base-.135,p.y,(x-start)*home.CELL,.27,home.CELL,'854739')
			start = x+1

func furniture(home,kind,finish = 0,preview = false,off = false):
	if kind == home.TABLE and finish: Fixtures.table(self,finish,preview)
	elif kind == home.SCREEN and finish: Fixtures.screen(self,finish == 2)
	elif kind == home.FENCE and finish: Fixtures.fence(self,finish)
	elif kind in [home.TABLE,home.CHAIR]:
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
			box(.27,.721,-.13,.116,.012,.116,'d4d6b8')
			box(.27,.728,-.13,.086,.006,.086,'77402b')
			box(.341,.659,-.13,.04,.072,.028,'9cbdac')
			for side in [-1,1]: box(0,.461,side*(depth*.5-.081),width-.16,.071,.069,'854231')
	elif kind == home.BED:
		box(0,.14,0,1,.28,1.75,'723a32')
		box(0,.33,0,.95,.15,1.7,'f0cf99')
		box(0,.46,-.59,.73,.14,.34,'fff0cd')
		box(0,.44,.24,.99,.16,1.21,'447b85')
		for i in 5: box(0,.525,-.24+i*.23,1,.02,.036,'8ab9ad')
		box(0,.52,-.36,.99,.06,.13,'d68b65')
		for side in [-1,1]:
			box(side*.452,.522,.25,.027,.034,1.153,'efcb8c')
			box(side*.427,.348,-.813,.09,.58,.083,'93583f')
		box(0,.572,-.821,.93,.104,.078,'b87047')
	elif kind == home.CABINET:
		box(0,.93,0,1,1.86,.45,'713a31')
		box(0,1.86,0,1.04,.08,.51,'ab6341')
		for s in [-1,1]:
			box(s*.242,1.12,.229,.45,1.34,.035,'bf794a')
			box(s*.242,1.12,.25,.35,1.24,.025,'965034')
			box(s*.11,.96,.281,.05,.14,.04,'@eec878')
		box(0,.245,.23,.93,.31,.047,'ae6341')
		box(0,.245,.27,.25,.05,.05,'@eec878')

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
		for i in 5: box(.354,.431+i*.029,.319,.132,.014,.026,'1e2431')
		for y in [.63,.81]: box(.36,y,.367,.017,.066,.016,'47424a')
		box(.351,.974,.319,.046,.021,.024,'ec634e61')
		# A VCR and a labelled tape in the recess under the CRT.
		box(-.113,.192,.34,.511,.135,.034,'606673')
		box(-.154,.211,.361,.326,.034,.017,'202431')
		box(.075,.175,.361,.077,.029,.017,'84cba165')
		box(.271,.149,.341,.183,.068,.029,'383f47')
		box(.271,.149,.361,.127,.041,.015,'d2bf97')
	elif kind == home.DESK:
		var drawer = width*.5-.245
		box(0,.74,0,width-.01,.08,depth-.03,'c78852')
		box(.075-width*.5,.35,0,.08,.7,depth-.07,'7c4334')
		box(drawer,.35,0,.4,.7,depth-.11,'754031')
		for y in [.14,.36,.58]:
			box(drawer,y,depth*.5-.045,.36,.19,.04,'a85e3c')
			box(drawer,y,depth*.5-.015,.13,.035,.025,'@dfac63')
		box(-.16,.79,.04,.46,.02,.32,'fff0c7')
		box(.34,.82,-.12,.29,.08,.23,'457583')
		box(.34,.826,.0,.253,.034,.014,'f0ddb6')
		for i in 4: box(-.19,.806,-.046+i*.049,.265-.027*i,.012,.018,'987661')
		box(.102,.793,.086,.021,.025,.229,'cc553a')
		var pen = maxf(-.443,.08-width*.5)
		box(pen,.801,-.232,.126,.042,.216,'376568')
		for i in 3: box(pen-.035+i*.037,.833,-.232,.023,.022,.135+.043*(i%2),'eabb57' if i%2 else '9f4936')
	elif kind in [home.STOVE,home.SINK]:
		var stove = kind == home.STOVE
		box(0,.38,0,.96,.76,.64,'546067' if stove else '548982')
		box(0,.79,0,1,.06,depth-.02,'@c8d5cd')
		for s in [-1,1]:
			box(s*.235,.39,.325,.44,.64,.035,'818888' if stove else '80b7a4')
			box(s*.12,.64,.35,.1,.045,.04,'@363749')
		if stove:
			for s in [-1,1]:
				box(s*.24,.84,0,.33,.04,.34,'@303445')
				box(s*.24,.88,0,.19,.04,.2,'@646671')
				for edge in [-1,1]: box(s*.24+edge*.118,.873,0,.033,.054,.283,'@42434a')
				box(s*.342,.659,.349,.076,.074,.04,'3f444b')
				box(s*.342,.674,.371,.016,.039,.008,'ede2c4')
		else:
			box(0,.83,.05,.72,.02,.44,'@516b7a')
			box(0,.845,.05,.62,.01,.34,'8cb2bb')
			box(0,.96,-.26,.065,.28,.06,'@8093a1')
			box(0,1.11,-.15,.07,.06,.27,'@b0c6ce')
			box(0,1.077,-.032,.064,.072,.06,'@648091')
			box(.184,.853,.024,.074,.012,.075,'@456475')
			for s in [-1,1]:
				box(s*.118,.867,-.26,.055,.091,.057,'@849ba1')
				box(s*.118,.921,-.26,.088,.021,.059,'ba5543' if s<0 else '42768b')
				for i in 3: box(s*(.385+i*.039),.824,.034,.019,.015,.387,'@9aadae')
	elif kind == home.FRIDGE:
		box(0,.85,-.05,.7,1.7,.62,'97aca9')
		for door in [Vector2(.55,1.04),Vector2(1.39,.56)]:
			box(0,door.x,.29,.68,door.y,.08,'edeed6')
			box(-.26,door.x,.35,.05,.29,.04,'@647585')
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
		for x in [-.192,.192]:
			for z in [-.192,.192]: box(x,1.26,z,.024,.41,.024,'5a3932')
		for y in [1.136,1.384]: box(0,y,0,.401,.016,.401,'84654a' if off else 'd8974f')
		box(0,1.48,0,.131,.04,.131,'b38854')
		box(0,.126,0,.143,.092,.143,'a86843')
		box(.147,.942,.102,.013,.159,.013,'@9c794c')
		box(.147,.855,.102,.039,.055,.041,'@e7bd75')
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
		box(0,1.045,0,.44,.04,.44,'412934')
		for y in [.634,1.014]: box(0,y,0,.337,.024,.337,'@b38049')
		box(0,1.073,0,.264,.016,.266,'80503e')
		box(0,1.09,0,.087,.02,.089,'@ce9e54')
	elif kind == home.LANTERN:
		box(0,.06,0,.44,.12,.44,'606778')
		box(0,.35,0,.19,.46,.19,'858d90')
		box(0,.62,0,.4,.08,.4,'656e77')
		box(0,.78,0,.27,.24,.27,'625954' if off else 'ffca6933')
		for x in [-.14,.14]:
			for z in [-.14,.14]: box(x,.78,z,.05,.24,.05,'545e65')
		box(0,.95,0,.5,.1,.5,'646d77')
		box(0,1.045,0,.23,.055,.23,'8f9794')
		box(0,.149,0,.327,.063,.327,'939691')
		box(0,.552,0,.27,.059,.27,'434d59')
		box(0,1.012,0,.391,.044,.391,'768687')
		box(0,1.085,0,.127,.03,.127,'677378')
		for s in [-1,1]:
			box(0,.78,s*.142,.027,.24,.023,'505961')
			box(s*.142,.78,0,.023,.24,.027,'505961')
	if not preview and not off and kind in [home.LAMP,home.LANTERN]:
		glow(0,1.26 if kind == home.LAMP else .84,.22,'ffac42',1.05)

func grid(home):
	if not home.editing and not show_boundary: return
	var cells = Vector2(64,64) if mountain else Vector2(home.lot.size)
	var span = cells*home.CELL
	var middle = home.lot_origin+offset+span*.5
	if not home.editing:
		for side in [-.5,.5]:
			art.box(middle.x,height_offset+.08,middle.y+side*span.y,span.x,.014,.046,'ffcf5a')
			art.box(middle.x+side*span.x,height_offset+.08,middle.y,.046,.014,span.y,'ffcf5a')
		return
	grid_plane = _grid_plane(home,cells,false)
	grid_plane.position = Vector3(middle.x,0,middle.y)
	_position_grid(home)
	art.add_child(grid_plane)

func _grid_plane(home,cells: Vector2,local: bool) -> MeshInstance3D:
	var surface = PlaneMesh.new()
	surface.size = cells*home.CELL
	var lines = ShaderMaterial.new()
	lines.shader = preload('res://construction_grid.gdshader')
	# Transparent batches otherwise swap order as the camera crosses the lot.
	lines.render_priority = -1
	lines.set_shader_parameter('cells',cells)
	lines.set_shader_parameter('local_grid',local)
	surface.material = lines
	var plane = MeshInstance3D.new()
	plane.mesh = surface
	plane.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return plane

func follow_grid(home,layer,player: Vector2):
	if not layer.local_grid:
		layer.local_grid = _grid_plane(home,Vector2(32,32),true)
		layer.add_child(layer.local_grid)
	layer.local_grid.visible = not home.demolishing
	if home.demolishing: return
	layer.local_grid.position = Vector3(player.x,_surface(home)+.013,player.y)
	layer.local_grid.mesh.material.set_shader_parameter('grid_offset',(player-home.lot_origin)/home.CELL)

func _position_grid(home):
	if mountain:
		var middle = (home.cursor/4*4).clamp(Vector2i(32,32),home.lot.size-Vector2i(32,32))
		var p = home.lot_origin+offset+Vector2(middle)*home.CELL
		grid_plane.position = Vector3(p.x,0,p.y)
	grid_plane.position.y = _surface(home)+.013

func exit_guides(home,item):
	for upper in [false,true]:
		var strip = item.exit_strip(upper)
		var mid = home.lot_origin+offset+(Vector2(strip.position)+Vector2(strip.size)*.5)*home.CELL
		var size = Vector2(strip.size)*home.CELL
		var y = (home.surface(item.rect.position,item.level) if mountain else height_offset+item.elevation())+.04+(home.RISE if upper else 0.0)
		var color = 'ff594d' if home.exit_error(item,upper) else 'ffe286'
		art.box(mid.x,y,mid.y,size.x-.02,.02,size.y-.02,color)

func ghost(home,layer,player):
	art = layer
	if home.tool:
		group_ghost(home)
		return
	if home.demolishing and not home.removal:
		var cell = home.focus_bounds().get_center()+offset
		art.box(cell.x,_surface(home)+.02,cell.y,.23,.04,.23,'ffc063')
		return
	var item = home.removal if home.demolishing else home.preview()
	align_piece(item)
	var good = 'ff9638' if home.demolishing else '52f6bc'
	var bad = 'ff594d'
	var color = bad if home.reason else good
	if item.kind == home.STAIRS and not home.demolishing: exit_guides(home,item)
	var corner = item.bounds().position+offset
	var material_ok = not home.demolishing and item.kind == home.WALL and home.quote_piece(item).error.is_empty()
	var cell_color = color if home.demolishing else color+'30'
	var supported = good+'66' if material_ok else ''
	var blocked = bad+'66' if material_ok else ''
	for z in item.rect.size.y:
		for x in item.rect.size.x:
			var tint = cell_color
			if material_ok:
				tint = supported if home.wall_error(item.rect.position+Vector2i(x,z),item.level,player).is_empty() else blocked
			var p = corner+Vector2(x+.5,z+.5)*.25
			art.box(p.x,base+.012,p.y,.23,.024,.23,tint)
	for s in [-1,1]:
		box((width*.5-.012)*s,.017,0,.024,.034,depth,color)
		box(0,.017,(depth*.5-.012)*s,width,.034,.024,color)
	art.box(corner.x+.055,base+.025,corner.y+.055,.09,.05,.09,'fff5bd')
	if not home.demolishing:
		art.begin_volume()
		if item.kind == home.ROOF: _preview_roof(item,item.turn%2)
		_model(home,item,true)
		if item.kind == home.ROOF: _clear_runs()
		return
	if item.kind == home.BOARD: return
	# Keep the removal outline readable from either side of a solid wall.
	if item.kind in [home.WALL,home.WINDOW]:
		var y = item.sill*home.CELL if item.kind == home.WINDOW else 0.0
		var h = item.panes*home.CELL if item.kind == home.WINDOW else home.RISE
		for edge in [-1,1]:
			box(edge*(width*.5-.015),y+h*.5,0,.03,h,.28,color)
			box(0,y+h*.5+edge*(h*.5-.015),0,width,.03,.28,color)
		if item.kind == home.WALL:
			for i in range(1,home.HEIGHT): box(0,i*home.CELL,0,width,.009,.26,color)
	art.begin_volume()
	if item.kind == home.WINDOW: box(0,(item.sill+item.panes*.5)*home.CELL,0,width,item.panes*home.CELL,.26,color)
	elif item.kind == home.ROOF: box(0,home.RISE+.112,0,width,.224,depth,color)
	elif item.kind == home.STAIRS: stairs(home,color)
	else:
		var h = home.FURNITURE_HEIGHT.get(item.kind,home.RISE)
		box(0,h*.5,0,width,h,depth,color)

func draw(home,layer):
	structure(home,layer)
	grid(home)

# Overlay only the draft's footprint; a one-tile ghost need not copy the lot.
func _preview_roof(item,axis):
	for y in range(item.rect.position.y,item.rect.end.y):
		for x in range(item.rect.position.x,item.rect.end.x):
			preview_cells[Vector3i(x,y,item.level)] = axis

func group_ghost(home):
	var draft = home.draft
	var good = 'ff9638' if home.tool == KEY_K else '52f6bc'
	var color = 'ff594d' if home.reason else good
	var rect = home.focus_bounds()
	var mid = rect.get_center()+offset
	var y = _surface(home)
	for s in [-.5,.5]:
		art.box(mid.x,y+.04,mid.y+s*rect.size.y,rect.size.x,.03,.027,color)
		art.box(mid.x+s*rect.size.x,y+.04,mid.y,.027,.03,rect.size.y,color)
	var pos = home.lot_origin+offset+(Vector2(home.cursor)+Vector2.ONE*.5)*home.CELL
	art.box(pos.x,y+.06,pos.y,.18,.032,.18,'fff5bd')
	for item in draft.added:
		if item.kind == home.STAIRS: exit_guides(home,item)
	art.begin_volume()
	var painting = home.tool in [KEY_P,KEY_EQUAL]
	for item in (draft.added if draft.added else draft.removed):
		align_piece(item)
		var tint = ('ff594d' if item == draft.conflict else good) if draft.conflict else color
		if item.kind == home.ROOF and home.tool != KEY_K and (item.finish == 3 or painting):
			if not painting and preview_cells.is_empty():
				for removed in draft.removed:
					if removed.kind == home.ROOF: _preview_roof(removed,null)
				for added in draft.added:
					if added.kind == home.ROOF: _preview_roof(added,added.turn%2)
			tiles(false,home.RISE,item,home.index.roofs)
		elif painting:
			if item.kind in home.FURNITURE_HEIGHT: furniture(home,item.kind,item.finish,true,item.opened)
			elif item.kind == home.DOOR: entrance(item,home,true)
			else: draw_item(home,item)
		elif item.kind == home.ROOF: box(0,home.RISE+.075,0,width,.15,depth,tint)
		elif item.kind == home.BOARD: box(0,.014,0,width-.005,.03,depth-.005,tint)
		elif item.kind == home.WINDOW: box(0,(item.sill+item.panes*.5)*home.CELL,0,width,item.panes*home.CELL,.26,tint)
		elif item.kind == home.STAIRS: stairs(home,tint)
		elif home.tool != KEY_K and item.kind in home.FURNITURE_HEIGHT: furniture(home,item.kind,item.finish,true,item.opened)
		elif home.tool != KEY_K and item.kind == home.DOOR: entrance(item,home,true)
		elif home.tool != KEY_K and item.kind == home.WALL and item.finish == 5: wall(item,[],home.RISE)
		else:
			var h = home.FURNITURE_HEIGHT.get(item.kind,home.RISE)
			box(0,h*.5,0,width,h,depth,tint)

	_clear_runs()

func windows_at(home,item):
	var windows = []
	for other in home.index.query(item.rect,item.level):
		if other.kind == home.WINDOW: windows.append(other)
	return windows

func structure(home,layer):
	art = layer
	for item in home.parts:
		if view_mode(home,item.level) & category(home,item): draw_item(home,item)
	_clear_runs()

func draw_item(home,item):
	align_piece(item)
	if home.wall_view == home.HALF_WALLS and item.level == (home.level if home.editing else home.visible_level):
		if item.kind == home.WALL:
			wall(item,[],home.RISE*.5)
			return
		if item.kind == home.WINDOW:
			box(0,home.RISE*.5,0,width,.06,.32,'ca8853')
			return
		if item.kind == home.DOOR:
			for side in [-1,1]: box(side*.95,.5,0,.10,1,.25,'603632')
			if not item.opened or item.finish != home.GATE: _door_leaves(item.opened,true)
			return
	_model(home,item,false)

func _model(home,item,preview: bool):
	if item.kind == home.BOARD: floorboards(item.finish)
	elif item.kind == home.ROOF:
		tiles(not preview and home.editing and item.level == home.level,home.RISE,item,home.index.roofs)
	elif item.kind == home.STAIRS: stairs(home)
	elif item.kind == home.WALL: wall(item,[] if preview else windows_at(home,item),home.RISE)
	elif item.kind == home.WINDOW: window(item)
	elif item.kind == home.DOOR: entrance(item,home,preview)
	else:
		if home.ground_furniture and not item.level: _footing(home,item)
		furniture(home,item.kind,item.finish,preview,item.opened)

const Art = preload('res://art.gd')
# Independent batches let a stair landing stay visible when the rest of its
# storey is hidden. A roof has a solid and an editing-outline representation.
const SUPPORT = 1
const CONTENT = 2
const SOLID = 4
const OUTLINE = 8
const WALLS = 16
const LOW_WALLS = 32
const FULL = SUPPORT | CONTENT | SOLID | WALLS
var chunks = {}
var editing = false
var grid_plane: MeshInstance3D

func view_mode(home,level: int) -> int:
	if not home.editing:
		if home.wall_view == home.FULL_WALLS or (home.wall_view == home.AUTO_WALLS and not home.inside) or level < home.visible_level: return FULL
		if level > home.visible_level: return 0
		return SUPPORT | CONTENT | (LOW_WALLS if home.wall_view == home.HALF_WALLS else WALLS)
	if level == home.level:
		if home.wall_view == home.HALF_WALLS: return SUPPORT | CONTENT | LOW_WALLS
		return SUPPORT | CONTENT | WALLS | OUTLINE
	if home.visibility == home.ALL_LEVELS or (home.visibility == home.BELOW and level < home.level): return FULL
	if home.visibility == home.ADJACENT and level == home.level-1: return SUPPORT | SOLID
	return 0

func category(home,item) -> int:
	if item.kind == home.BOARD or item.kind == home.STAIRS: return SUPPORT
	if item.kind == home.ROOF: return SOLID | OUTLINE
	if item.kind in [home.WALL,home.WINDOW,home.DOOR]: return WALLS | LOW_WALLS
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
	if editing: _position_grid(home)
	layer.halos.clear()
	layer.lamps.clear()
	for key in home.dirty:
		if chunks.has(key):
			for batch in chunks[key].batches.values(): batch.free()
		chunks[key] = Chunk.new()
	home.dirty.clear()
	for key in chunks: update_chunk(home,layer,key,chunks[key],view_mode(home,key.z))
	_clear_runs()
	return layer

func redraw_ghost(home,world,layer,player,quick := false):
	if not home.editing and not quick:
		if layer: layer.free()
		return null
	if not layer:
		layer = preload('res://cabin_ghost.gd').new()
		world.add_child(layer)
	if mountain and is_instance_valid(grid_plane): _position_grid(home)
	layer.reset()
	ghost(home,layer,player)
	layer.finish()
	return layer
