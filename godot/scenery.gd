extends 'res://art.gd'

const Orchard = preload('res://orchard.gd')
const Street = preload('res://foundation/urban_plan.gd')
const Blueprint = preload('res://blueprints.gd')
var rng = RandomNumberGenerator.new()
static var trees: Array[Texture2D] = []
static var _canopies := {}
var grove: Array[Sprite3D] = []
var occluders := preload('res://rendering/camera/occlusion.gd').new()
var sun_yaw: float
var shops
var tree_shadows: Array[MeshInstance3D] = []
const BOARDWALK = Rect2(-4,3.025,8,1.75)

func surface(p: Vector2) -> String:
	if BOARDWALK.has_point(p) or Street.BRIDGE.has_point(p) or Street.Parks.BRIDGE.has_point(p): return 'wood'
	if Street.Plan.TOWN.has_point(p): return Street.Honmachi.surface(p)
	if Street.ESTATE.has_point(p): return Street.Paths.surface(p)
	return 'dirt' if p.y >= Street.CANAL.end.y else 'stone'

func prepare_trees():
	rng.seed = 199604
	if trees.is_empty():
		var orchard = Orchard.new()
		for i in 6:
			var texture = orchard.paint(i>=4,71+i)
			trees.append(texture)

func setup():
	_draw_district(Street.DISTRICT)

func _draw_district(bounds: Rect2):
	prepare_trees()
	_draw_outskirts(bounds)
	shops = preload('res://shopping_block.gd').new(self,bounds)
	if bounds.encloses(Street.WEST): shopping_lane()
	var town = Street.Plan.TOWN
	if bounds.encloses(town):
		box(town.get_center().x,-.025,town.get_center().y,town.size.x,.06,town.size.y,'849e65')
	if bounds.encloses(Street.ESTATE):
		for section in range(1,Street.Plan.CENTERS.size()):
			var c: Vector2 = Street.Plan.CENTERS[section]
			box(c.x,-.012,c.y,Street.Plan.HALF*2,.046,Street.Plan.HALF*2,'90ac69')
	finish()
	var first = get_child_count()
	if bounds.encloses(town): Street.Honmachi.draw(self)
	if bounds.encloses(Street.ESTATE):
		Street.Paths.draw(self)
		Street.Yard.draw(self)
		finish()
		Street.Parks.draw(self)
	finish()
	_reflection_layers(first)
	if bounds != town: _draw_petals(bounds)

func _draw_outskirts(bounds: Rect2):
	var center = bounds.get_center()
	box(center.x,-.16,center.y,bounds.size.x+28,.29,bounds.size.y+28,'87a464')
	var grasses = ['8da86a','95ab68','809e61','7a9961']
	var garden = bounds.grow(4)
	for i in 1900:
		var x = rng.randf_range(garden.position.x,garden.end.x)
		var z = rng.randf_range(garden.position.y,garden.end.y)
		if bounds.has_point(Vector2(x,z)): continue
		patch(x,-.012,z,rng.randf_range(.14,1.1),rng.randf_range(.12,.65),grasses)
	for i in 650:
		var x = rng.randf_range(garden.position.x,garden.end.x)
		var z = rng.randf_range(garden.position.y,garden.end.y)
		if bounds.has_point(Vector2(x,z)) or z < bounds.position.y: continue
		for j in 4:
			box(x+j*.048,rng.randf_range(0,.06),z,.044,.15,.055,pick(['4b793f','b3c968','d7d666','537a48']))
		if i%3 == 0: box(x,.16,z,.09,.07,.08,pick(['fff2ac','f5a3a0','ffe670']))
	# Trees stay beyond the walkable rectangle, even at the corners.
	for ring in 2:
		var count = ceili((bounds.size.x+bounds.size.y)/5.7)+ring*8
		var radius = bounds.size*.5+Vector2(2.5,5)+Vector2.ONE*ring*4
		for i in count:
			var angle = TAU*(i+.35*ring+rng.randf_range(-.08,.08))/count
			var pos = Vector2.RIGHT.rotated(angle)
			pos /= maxf(absf(pos.x),absf(pos.y))
			pos = center+pos*(radius+Vector2.ONE*rng.randf_range(-.8,.8))
			tree(pos.x,pos.y,rng.randf_range(4.6,7.5),i%6==0)
	finish()

func _draw_petals(bounds: Rect2):
	var petals = ['ffccd2','eaa0a3','ffecd4']
	var count = roundi(1080*bounds.get_area()/Street.DISTRICT.get_area())
	for i in count:
		var x = rng.randf_range(bounds.position.x,bounds.end.x)
		var z = rng.randf_range(bounds.position.y,bounds.end.y)
		var p = Vector2(x,z)
		if not Street.ESTATE.has_point(p) and (not Street.WEST.has_point(p) or z < -3.5 or Street.CANAL.has_point(p)): continue
		patch(x,.039,z,.065,.045,petals)
	finish()

func pick(a: Array): return a[rng.randi_range(0,a.size()-1)]

func tree(x: float,z: float,h: float,pink: bool):
	var texture = trees[rng.randi_range(4,5) if pink else rng.randi_range(0,3)]
	var s = sprite(texture,Vector3(x,h*.5,z),h/texture.get_height())
	if not _canopies.has(texture):
		var material = ShaderMaterial.new()
		material.shader = preload('res://canopy.gdshader')
		material.set_shader_parameter('pigment',texture)
		_canopies[texture] = material
	s.material_override = _canopies[texture]
	s.flip_h = rng.randf()<.5
	grove.append(s)
	occluders.invalidate_grove()
	var shadow = caster(s,sun_yaw)
	shadow.position = Vector3(x,0,z)
	tree_shadows.append(shadow)

# Overlapping marks of different colors need distinct top faces. Keep the base buried.
func patch(x,y,z,w,d,palette):
	var tone = rng.randi_range(0,palette.size()-1)
	var lift = tone*.001
	box(x,y+lift,z,w,.009+2*lift,d,palette[tone])

func path(x,z,w,d):
	box(x,0,z,w,.02,d,'c9a678')
	var tones = ['d7b88a','dcbf94','b39065']
	var along = Vector2.RIGHT if w>d else Vector2.DOWN
	var across = Vector2(along.y,along.x)
	var length = maxf(w,d)
	for side in [-1,1]:
		var edge = Vector2(x,z)+across*side*minf(w,d)*.5
		for i in int(length*6):
			var p = edge+along*(i/6.0-length*.5)
			var size = along*.18+across*(.12+.09*sin(i*1.73+side))
			box(p.x,-.003,p.y,size.x,.018,size.y,tones[posmod(i+side,3)])
	for i in int(w*d*3):
		patch(x+rng.randf_range(-w,w)*.5,.012,z+rng.randf_range(-d,d)*.5,rng.randf_range(.04,.4),.09,tones)

func lantern(x,z):
	var post = Blueprint.new()
	post.pave(post.BOARD,2,2,2)
	post.put(post.LANTERN,0,0,1)
	post.install(self,Vector2(x-.25,z-.25))


func wildflowers(x: float,z: float):
	var bloom = pick(['fff3ce','ffe06a','ffbab1','ccd1ff'])
	for i in 6:
		var px = x+rng.randf_range(-.42,.42)
		var pz = z+rng.randf_range(-.3,.3)
		var h = rng.randf_range(.14,.32)
		box(px,h*.5,pz,.035,h,.04,'527842')
		box(px-.045,h*.45,pz,.11,.052,.055,'a6bf56')
		box(px+.045,h*.32,pz,.11,.06,.07,'689b47')
		if i%2==0:
			box(px,h,pz,.14,.059,.085,bloom)
			box(px,h+.018,pz,.08,.064,.14,bloom)
			box(px,h+.06,pz,.055,.035,.055,'ffae47')


func shop_details():
	# Weathered spring fair handbill and a printed timetable under the stop.
	box(3.49,1.14,-1.998,.37,.29,.032,'f8dca6')
	box(3.49,1.21,-1.976,.29,.045,.02,'bf5741')
	for i in 3: box(3.49,1.14-i*.045,-1.976,.24,.015,.02,'655354')
	box(5.5,1.15,2.65,.47,.61,.055,'f8e9c6')
	for i in 6: box(5.5,1.36-i*.08,2.684,.36,.025,.015,'a03c2d' if not i else '645b64')

func _street_surface(bounds: Rect2,y: float,water: bool):
	var mesh = SurfaceTool.new()
	mesh.begin(Mesh.PRIMITIVE_TRIANGLES)
	if water: mesh.set_material(_surface())
	else: mesh.set_material(shops.road)
	for corner in [Vector2.ZERO,Vector2.RIGHT,Vector2.DOWN,Vector2.ONE]:
		var p = bounds.position+corner*bounds.size
		mesh.set_normal(Vector3.UP)
		mesh.set_uv(Vector2(1,3 if water else 4))
		mesh.set_color(Color('478799' if water else 'ac9f95'))
		mesh.add_vertex(Vector3(p.x,y,p.y))
	for i in [0,1,2,2,1,3]: mesh.add_index(i)
	var surface_node = MeshInstance3D.new()
	surface_node.mesh = mesh.commit()
	add_child(surface_node)

func shopping_lane():
	_street_surface(Rect2(-16,-3.5,32,8.5),.025,false)
	var first = get_child_count()
	for side in [-1,1]:
		for k in 32:
			var x = side*(.25+k*.5)
			box(x,.029,-1.39,.49,.01,.15,'554f53')
			for j in 5: box(x-.2+j*.1,.036,-1.39,.048,.006,.14,'91877c')
	finish()
	for x in [-5.4,.08]: lantern(x,-2.92)
	for x in [-4,0]:
		var deck = Blueprint.new()
		deck.pave(deck.BOARD,16,roundi(BOARDWALK.size.y/deck.CELL),0)
		deck.install(self,Vector2(x,BOARDWALK.position.y))
	canal_walk()
	street_sights()
	box(5.5,1,2.6,.076,2,.08,'443941')
	box(5.5,.105,2.6,.43,.17,.35,'716969')
	box(5.5,.23,2.6,.21,.11,.21,'494755')
	box(5.5,2.279,2.6,.86,.075,.33,'443641')
	box(5.5,2.237,2.69,.73,.028,.115,'ffe1a447')
	box(5.5,1.15,2.605,.535,.68,.056,'504051')
	for side in [-1,1]:
		box(5.5+side*.34,1.9,2.6,.031,.63,.13,'f8bc72')
		box(5.5+side*.16,.213,2.6,.057,.057,.052,'b1a58c')
	box(5.5,1.9,2.6,.75,.68,.11,'ad4130')
	sign_text('北山行',Vector3(5.5,1.92,2.67),.18)
	sign_text('北山行',Vector3(5.5,1.92,2.53),.18,PI)
	box(3,.65,-2.25,1.7,1.32,.48,'382738')
	box(3,1.33,-2.25,1.8,.09,.58,'613638')
	box(3,.78,-1.87,1.74,.12,.34,'492c31')
	box(3,.2,-1.985,1.58,.09,.075,'753e32')
	box(3,1.29,-1.998,1.59,.028,.029,'c28f50')
	box(3,.935,-1.995,1.56,.028,.052,'a62c35')
	for j in [-1,0,1]:
		box(3+j*.127,.121,-1.91,.067,.047,.23,'@d69c4d')
		box(3+j*.127,.103,-1.792,.086,.044,.087,'@f2c378')
		box(3+j*.6,1.334,-2.548,.158,.052,.028,'@bb8644')
	for i in 23:
		box(2.25+i*.068,.86,-1.87,.063,.047,.29,'fff0c0')
		if i%7 not in [2,6]: box(2.28+i*.068,.905,-1.92,.036,.045,.15,'251f2f')
	for x in [2.22,3.78]: box(x,.4,-1.8,.11,.8,.1,'432b34')
	shop_details()
	_lane_furniture()
	# Guardrails close the two ends of the lane at the map boundaries.
	for x in [Street.WEST.position.x,Street.WEST.end.x]:
		var z = Street.WEST.get_center().y
		for i in 11:
			var at = Street.WEST.position.y+Street.WEST.size.y*i/10
			box(x,.49,at,.13,.98,.13,'@425b56')
			box(x,.99,at,.16,.06,.16,'@e7bc69')
		for y in [.38,.83]: box(x,y,z,.09,.12,Street.WEST.size.y,'@688879')
	finish()
	_reflection_layers(first)

func _reflection_layers(first: int):
	for i in range(first,get_child_count()):
		var detail = get_child(i)
		if detail is MultiMeshInstance3D: detail.layers |= shops.REFLECTION_LAYER

func _lane_furniture():
	# The old bus lane is flush with the granite gutter. Keep the bridge approach clear.
	for side in [-1,1]:
		for i in 24:
			var x = side*(1.4+i*.62)
			box(x,.028,2.89,.607,.013,.17,'ada896' if i%4 else '8f8980')
			if i%4 == 2: box(x,.04,2.89,.29,.013,.088,'f3bc544a')
		for x in [side*5.08,side*10.1]:
			# Street lamps, ceramic insulators and hazard bands above the gutter.
			var z = -2.82
			box(x,2.46,z,.126,4.92,.135,'@4f5865')
			box(x,.4,z,.19,.8,.19,'@373646')
			for j in 4: box(x,.21+j*.15,z,.194,.062,.194,'edb84b')
			box(x,4.48,z,.16,.082,.93,'434754')
			for j in 3:
				box(x,4.6,z-.32+j*.32,.081,.21,.082,'a0bbcc')
				box(x,4.64,z-.32+j*.32,.12,.056,.118,'e2e5dc')
			box(x,3.65,z+.52,.067,.071,1.12,'@536478')
			box(x,3.61,z+1.03,.43,.135,.7,'@293848')
			box(x,3.53,z+1.03,.36,.05,.61,'ffe7ac08')
			glow(x,3.39,z+1.04,'ffd69b',2.83)
		for i in 5:
			var x = side*(4.8+i*.35)
			box(x,.031,4.64,.343,.22,.41,'54586a')
			box(x,.18,4.64,.341,.104,.456,'9695a0')
			for k in 6:
				var u = x+.133*sin(k*2.4)
				var z = 4.64+.15*cos(k*2.4)
				var y = .31+.08*sin(i+k*1.5)
				box(u,y,z,.16,.23,.164,['30665a','548941','49816a'][k%3])
				if k%2 == 0: box(u,y+.139,z,.13,.104,.125,['9591ec','d78bc8','7daaea'][i%3])
	var wires = preload('res://art.gd').new()
	shops.wires = wires
	wires.cube = cube
	add_child(wires)
	for z in [-2.5,-2.82]:
		for span in [[-10.1,-5.08],[-5.08,5.08],[5.08,10.1]]:
			var length = span[1]-span[0]
			for i in 20:
				var t = (i+.5)/20.0
				var slope = .17*(2*t-1)
				var pos = Vector3(span[0]+length*t,4.68-.17*length*t*(1-t),z)
				var cable = Basis(Vector3.BACK,atan(slope))*Basis.from_scale(Vector3(length/20.0+.01,.023,.023))
				wires.transforms.append(Transform3D(cable,pos))
				wires.colors.append(Color('202237'))
	wires.finish()

func canal_walk():
	var water = Street.CANAL
	var bridge = Street.BRIDGE
	var mid = water.get_center().y
	path(-.25,8.2,32.5,2.8)
	_street_surface(water,.02,true)
	for i in 10:
		box(0,0,water.position.y+.09+i*.18,bridge.size.x,.12,.17,pick(['ba885b','ae7953','c09264']))
	for side in [-1,1]:
		box(side*13.5,0,mid,5,.02,water.size.y,'baa38b')
		for z in [water.position.y,water.end.y]:
			for i in 24:
				box(side*(1.6+i*.4),.035,z,.39,.13,.15,pick(['91877c','b8afa1','8d8784']))
		for i in 4:
			box(side*(1.48+i*.79),.57,4.64,.12,.78,.12,'764630')
		box(side*2.665,.87,4.64,2.5,.12,.14,'a7593d')
		box(side*2.665,.54,4.64,2.5,.08,.08,'925233')
		lantern(side*4.25,4.65)
		for i in 3:
			box(side*1.46,.38,mid+(i-1)*.8,.12,.76,.12,'854837')
			var z = mid+(i-1)*.8
			box(side*1.46,.136,z,.19,.15,.19,'49393c')
			box(side*1.46,.802,z,.193,.066,.19,'5c4940')
			box(side*1.46,.855,z,.128,.049,.127,'cf9a5f')
		box(side*1.46,.35,mid,.078,.074,1.72,'9e462e')
		for i in 8: box(side*1.46,.502,mid+(i-3.5)*.2,.042,.31,.04,'ba6545')
		box(side*1.46,.71,mid,.14,.12,1.83,'bd533c')
		for x in [3,10,14]: tree(side*x,10.2,4.2,true)
		for i in 20: wildflowers(side*(i*.8+.4),9.86)

func street_sights():
	var post: Vector2 = Street.SIGHTS['西街邮筒']
	box(post.x,.11,post.y,.64,.22,.64,'77716c')
	box(post.x,.77,post.y,.5,1.18,.5,'c84136')
	box(post.x,1.4,post.y,.64,.13,.64,'ad332a')
	box(post.x,1.17,post.y+.26,.36,.08,.04,'523832')
	box(post.x,.74,post.y+.26,.31,.3,.04,'fff1d7')
	for i in 3: box(post.x,.83-.08*i,post.y+.29,.21,.022,.03,'744d43')
	var stall: Vector2 = Street.SIGHTS['东街花摊']
	for side in [-1,1]:
		box(stall.x+1.05*side,1,stall.y-.4,.1,2,.1,'705640')
	for i in 10:
		var x = stall.x-1.17+i*.26
		var cloth = '779977' if i%2 else 'fff3d5'
		for j in 3: box(x,2.13-.072*j,stall.y-.47+j*.47,.26,.093,.47,cloth)
		box(x,1.887,stall.y+.693,.26,.194,.048,cloth)
		box(x,1.779,stall.y+.693,.196,.034,.048,cloth)
	for side in [-1,1]:
		box(stall.x+1.05*side,.112,stall.y-.4,.19,.224,.19,'8b8781')
		box(stall.x+1.05*side,1.913,stall.y,.11,.092,1.408,'714d37')
	box(stall.x,2.121,stall.y-.4,2.54,.088,.103,'735540')
	for i in 5:
		var x = stall.x-1+i*.5
		box(x,.3,stall.y,.45,.6,.7,'a26d4a')
		box(x,.54,stall.y,.48,.11,.74,'d29d69')
		for j in 6:
			var z = stall.y+rng.randf_range(-.27,.27)
			var h = rng.randf_range(.78,1.04)
			var px = x+rng.randf_range(-.18,.18)
			box(px,(h+.6)*.5,z,.045,h-.6,.045,'4d783d')
			box(px,h,z,.18,.16,.18,['f6a2a7','ffe490','93bbf1','f7efe0','d96f6c'][i])
	var rack: Vector2 = Street.SIGHTS['川岸绘马']
	for side in [-1,1]: box(rack.x+side*1.23,1,rack.y,.13,2,.13,'784332')
	box(rack.x,2,rack.y,2.85,.17,.82,'485362')
	box(rack.x,2.13,rack.y,2.92,.13,.35,'626d78')
	for side in [-1,1]:
		box(rack.x+side*1.23,.112,rack.y,.235,.224,.238,'85817e')
		box(rack.x+side*1.23,1.861,rack.y,.286,.103,.374,'a55234')
		for i in 13: box(rack.x+(i-6)*.221,2.094,rack.y+side*.281,.064,.072,.273,'849194')
		box(rack.x,1.941,rack.y+side*.414,2.922,.048,.043,'c39054')
	box(rack.x,2.224,rack.y,2.98,.066,.142,'364450')
	for row in 3:
		var y = 1.75-row*.46
		box(rack.x,y,rack.y,2.5,.07,.07,'945137')
		for i in 6:
			var x = rack.x-1+i*.4
			box(x,y-.09,rack.y,.03,.18,.035,'c24135')
			box(x,y-.27,rack.y,.33,.24,.05,pick(['e5aa6e','f5d191','eaba86']))
			box(x,y-.22,rack.y,.19,.05,.065,'c85843')

