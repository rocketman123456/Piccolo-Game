extends 'res://art.gd'

const Orchard = preload('res://orchard.gd')
const Blueprint = preload('res://blueprints.gd')
var rng = RandomNumberGenerator.new()
static var trees: Array[Texture2D] = []
var grove: Array[Sprite3D] = []
var sun_yaw: float
var tree_shadows: Array[MeshInstance3D] = []
var paths: Array[Rect2] = []
const PAVING = Rect2(-.78,-7.2125,1.56,14*.46+.425)
const BOARDWALK = Rect2(-4,3.025,8,1.75)

func surface(p: Vector2,street: bool) -> String:
	if street: return 'wood' if BOARDWALK.has_point(p) else 'stone'
	if PAVING.has_point(p): return 'stone'
	for strip in paths:
		if strip.has_point(p): return 'dirt'
	return 'grass'

func setup(street: bool):
	rng.seed = 199604
	if trees.is_empty():
		var orchard = Orchard.new()
		for i in 6:
			var texture = orchard.paint(i>=4,71+i)
			trees.append(texture)
	box(0,-.16,0,60,.29,60,'83994e')
	var grasses = ['91a550','9cac56','78974d','73934b']
	for i in 3800:
		var x = rng.randf_range(-17,17)
		var z = rng.randf_range(-17,17)
		var w = rng.randf_range(.14,1.1)
		var d = rng.randf_range(.12,.65)
		patch(x,-.012,z,w,d,grasses)
	for i in 1200:
		var x = rng.randf_range(-14,14)
		var z = rng.randf_range(-14,14)
		if absf(x)<7.4 and absf(z)<5.4: continue
		for j in 4:
			box(x+j*.048,rng.randf_range(0,.06),z,.044,.15,.055,pick(['4b793f','b3c968','d7d666','537a48']))
		if i%3 == 0: box(x,.16,z,.09,.07,.08,pick(['fff2ac','f5a3a0','ffe670']))
	# Stagger the two stands instead of piling random billboards on one spot.
	for ring in 2:
		var count = 22+ring*9
		for i in count:
			var angle = TAU*(i+.35*ring+rng.randf_range(-.08,.08))/count
			var pos = Vector2.RIGHT.rotated(angle)*(14+ring*5+rng.randf_range(-.8,.8))
			tree(pos.x,pos.y,rng.randf_range(4.6,7.5),i%6==0)
	for side in [-1,1]:
		for z in [-7,-4,2,6]:
			tree(side*rng.randf_range(8.9,9.8),z+rng.randf_range(-.25,.25),rng.randf_range(3.8,5.4),z==-4 or z==6)
	if street: shopping_lane()
	else: kitayama()
	finish()
	var petals = ['ffccd2','eaa0a3','ffecd4']
	for i in 360:
		var x = rng.randf_range(-9,9)
		var z = rng.randf_range(-5,7)
		if not street and absf(x)>1 and z<5.1: continue
		patch(x,.039,z,.065,.045,petals)
	finish()

func pick(a: Array): return a[rng.randi_range(0,a.size()-1)]

func tree(x: float,z: float,h: float,pink: bool):
	var texture = trees[rng.randi_range(4,5) if pink else rng.randi_range(0,3)]
	var s = sprite(texture,Vector3(x,h*.5,z),h/texture.get_height())
	s.billboard = BaseMaterial3D.BILLBOARD_FIXED_Y
	s.texture_filter = BaseMaterial3D.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	s.alpha_cut = SpriteBase3D.ALPHA_CUT_DISABLED
	s.flip_h = rng.randf()<.5
	grove.append(s)
	var shadow = caster(s,sun_yaw)
	shadow.position = Vector3(x,0,z)
	tree_shadows.append(shadow)

# Overlapping marks of different colors need distinct top faces. Keep the base buried.
func patch(x,y,z,w,d,palette):
	var tone = rng.randi_range(0,palette.size()-1)
	var lift = tone*.001
	box(x,y+lift,z,w,.009+2*lift,d,palette[tone])

func path(x,z,w,d,stone=false):
	paths.append(Rect2(x-w*.5,z-d*.5,w,d))
	box(x,0,z,w,.02,d,'af9677' if stone else 'caa267')
	var tones = ['d1b386','bea074','c7aa85'] if stone else ['dbb672','e7bf7d','b9905e']
	for i in int(w*d*3):
		patch(x+rng.randf_range(-w,w)*.5,.012,z+rng.randf_range(-d,d)*.5,rng.randf_range(.04,.4),.09,tones)

func lantern(x,z):
	var post = Blueprint.new()
	post.pave(post.BOARD,2,2,2)
	post.put(post.LANTERN,0,0,1)
	post.install(self,Vector2(x-.25,z-.25))

func kitayama():
	path(0,0,1.9,19)
	path(4.75,4.25,7.5,1.6)
	path(4,-3,6,1.4)
	for i in 15:
		box(0,.022,PAVING.position.y+.2125+i*.46,PAVING.size.x,.03,.425,pick(['aaa091','c2ad92','b5a087']))
	var shrine = Blueprint.new()
	shrine.hall('',2,1,2,1)
	shrine.install(self,Vector2(-2.5,-10.5))
	# Small roadside offering shelf with rice cakes and a water bowl.
	for x in [-1.94,-1.24]: box(x,.28,-5.9,.075,.56,.36,'704334')
	box(-1.59,.58,-5.9,.92,.09,.44,'ac6842')
	box(-1.75,.64,-5.9,.44,.04,.29,'f2dfae')
	for i in 3: box(-1.86+i*.11,.71,-5.9,.094,.102,.13,'ffefd5')
	water_bowl(-1.27,.625,-5.9)
	water_bowl(.76,.02,3.98)
	var entrance = Blueprint.new()
	entrance.gate()
	entrance.install(self,Vector2(-2,-6.5))
	tree(-6.75,-7.65,5.5,false)
	tree(-3.25,-6.35,4.8,true)
	tree(3.4,-6.65,5.1,true)
	tree(6.85,-7.85,5.4,false)
	for x in [1,5]:
		var fence = Blueprint.new()
		fence.railing(1)
		fence.install(self,Vector2(x,5.375))
	for i in 14:
		wildflowers(-7.85,rng.randf_range(-5.3,5.3))
	for side in [-1,1]:
		for i in 9:
			wildflowers(rng.randf_range(-7.15,-2.1),side*5.65)

	# Low banks leave the building plot, footpath and working rows clear.
	for side in [-1,1]:
		for i in 18:
			var x = 1.2+i*.35
			var z = (3.23 if side>0 else -3.94)+rng.randf_range(-.09,.09)
			box(x,.03,z,.32,.12,rng.randf_range(.14,.26),pick(['797560','938571','b0a186']))
			if i%3==0: wildflowers(x,z+side*.12)
	for i in 44:
		var x = rng.randf_range(-6.7,-1.4)
		var z = rng.randf_range(-4.7,4.7)
		for j in 5:
			box(x+j*.042,.018,z+rng.randf_range(-.06,.06),.04,rng.randf_range(.05,.11),.05,pick(['658a45','a7b956','c2c969']))
		if i%4==0: box(x,.087,z,.09,.044,.08,'ffefb7')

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

func water_bowl(x: float,y: float,z: float):
	box(x,y+.055,z,.32,.11,.25,'b45946')
	box(x,y+.114,z,.26,.015,.2,'82bac9')
	box(x-.06,y+.124,z,.095,.007,.02,'fff6dc')

func shop_details():
	# Keep the displays on the shop side of the walkable lane.
	for x in [-4.6,-3.45]: box(x,.34,-2.96,.09,.66,.38,'684839')
	box(-4,.69,-2.96,1.36,.1,.5,'b37a49')
	for i in 4:
		var x = -4.48+i*.32
		box(x,.91,-2.96,.302,.35,.28,['c8594d','468277','cca74f','547ba1'][i])
		box(x,.97,-2.81,.18,.055,.025,'f6dfad')
		box(x,.85,-2.81,.25,.026,.025,'f6dfad')
	for i in 3:
		var x = 6.2+i*.42
		box(x,.23,-2.96,.396,.46,.45,'966345')
		for h in [.08,.24,.4]: box(x,h,-2.72,.37,.085,.045,'d2995c')
		for j in 4: box(x-.09+.18*(j%2),.49,-3.05+.18*(j/2),.166,.16,.16,'fca53a' if i != 1 else 'adc155')
	water_bowl(-4.95,.025,-2.8)
	# Weathered spring fair handbill and a printed timetable under the stop.
	box(3.49,1.14,-1.998,.37,.29,.032,'f8dca6')
	box(3.49,1.21,-1.976,.29,.045,.02,'bf5741')
	for i in 3: box(3.49,1.14-i*.045,-1.976,.24,.015,.02,'655354')
	box(5.5,1.15,2.65,.47,.61,.055,'f8e9c6')
	for i in 6: box(5.5,1.36-i*.08,2.684,.36,.025,.015,'a03c2d' if not i else '645b64')

func shopping_lane():
	path(0,0,21,9,true)
	for i in 32:
		for j in 6:
			box(i*.62-9.6+(j%2)*.31,.023,j*.51-1.2,.6,.02,.49,pick(['b89b86','bf9f86','ccae93','c3a28a']))
	finish()
	for i in 4:
		var shop = Blueprint.new()
		shop.hall(['茶  房','鳴坂レコード','氷 みずき','川 口 屋'][i],i+1,[0,1,2,0][i],[0,2,0,1][i],2)
		shop.install(self,Vector2(-10+5*i,-7.25))
	finish()
	for x in [-5.4,.08,5.4]: lantern(x,-2.92)
	for x in [-4,0]:
		var deck = Blueprint.new()
		deck.railing(roundi(BOARDWALK.size.y/deck.CELL))
		deck.install(self,Vector2(x,BOARDWALK.position.y))
	path(0,5.8,24,2.1)
	for i in 150:
		box(rng.randf_range(-11,11),.03,rng.randf_range(5,7),.3,.04,.06,'9bc7af')
	for x in [-6,6]: tree(x,6,4.2,true)
	for x in [-4.25,4.25]: lantern(x,4.6)
	box(5.5,1,2.6,.076,2,.08,'443941')
	box(5.5,1.9,2.6,.75,.68,.11,'ad4130')
	sign_text('北山行',Vector3(5.5,1.92,2.67),.18)
	sign_text('北山行',Vector3(5.5,1.92,2.53),.18,PI)
	box(3,.65,-2.25,1.7,1.32,.48,'382738')
	box(3,1.33,-2.25,1.8,.09,.58,'613638')
	box(3,.78,-1.87,1.74,.12,.34,'492c31')
	for i in 23:
		box(2.25+i*.068,.86,-1.87,.063,.047,.29,'fff0c0')
		if i%7 not in [2,6]: box(2.28+i*.068,.905,-1.92,.036,.045,.15,'251f2f')
	for x in [2.22,3.78]: box(x,.4,-1.8,.11,.8,.1,'432b34')
	shop_details()

