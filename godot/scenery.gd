extends 'res://art.gd'

const Orchard = preload('res://orchard.gd')
var rng = RandomNumberGenerator.new()
static var trees: Array[Texture2D] = []
var grove: Array[Sprite3D] = []
var lamps: Array[OmniLight3D] = []
var sun_yaw: float

func setup(street: bool):
	rng.seed = 199604
	if trees.is_empty():
		var orchard = Orchard.new()
		for i in 6:
			var texture = orchard.paint(i>=4,71+i)
			trees.append(texture)
	box(0,-.16,0,60,.29,60,'83994e')
	for i in 3800:
		var x = rng.randf_range(-17,17)
		var z = rng.randf_range(-17,17)
		box(x,-.012,z,rng.randf_range(.14,1.1),.009,rng.randf_range(.12,.65),pick(['91a550','9cac56','78974d','73934b']))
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
	for i in 360:
		var x = rng.randf_range(-9,9)
		var z = rng.randf_range(-5,7)
		if not street and absf(x)>1 and z<5.1: continue
		box(x,.039,z,.065,.009,.045,pick(['ffccd2','eaa0a3','ffecd4']))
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
	caster(s,sun_yaw).position = Vector3(x,0,z)

func path(x,z,w,d,stone=false):
	box(x,0,z,w,.02,d,'af9677' if stone else 'caa267')
	for i in int(w*d*3):
		box(x+rng.randf_range(-w,w)*.5,.012,z+rng.randf_range(-d,d)*.5,rng.randf_range(.04,.4),.01,.09,pick(['d1b386','bea074','c7aa85'] if stone else ['dbb672','e7bf7d','b9905e']))

func lantern(x,z):
	box(x,1,z,.09,2,.09,'553636')
	box(x,1.92,z,.12,.08,.55,'442637')
	for i in 7:
		var w = .31 if i in [1,2,3,4,5] else .22
		box(x,1.47+i*.064,z+.2,w,.063,w,'ffac4b00' if i%2 else 'e9603500')
	box(x,1.43,z+.2,.17,.09,.17,'542638')
	glow(x,1.63,z+.38,'ffac42',1.05)
	lamps.append(get_child(-1))

func roof(x,z,w,y):
	for i in 10:
		var depth = 4.6-i*.44
		box(x,y+i*.108,z,w-i*.065,.14,depth,'324054')
		for side in [-1,1]:
			box(x,y+.055+i*.108,z+side*depth*.5,w-i*.065,.048,.068,'586678')
	for i in int(w*4)-3:
		for j in 10:
			box(x-w*.5+.5+i*.25,y+.08+j*.108,z+2.21-j*.22,.05,.04,.22,'697585')
	box(x,y+1.13,z,w-.35,.21,.24,'364154')

func kitayama():
	path(0,0,1.9,19)
	path(4.75,4.25,7.5,1.6)
	path(4,-3,6,1.4)
	for i in 15:
		box(0,.022,-7+i*.46,1.56,.03,.425,pick(['aaa091','c2ad92','b5a087']))
	for i in 4: box(0,i*.13,-6.1-i*.36,5,.24,.4,'847c79')
	box(0,1.52,-8.8,5,2.4,3.4,'793c31')
	for i in 28: box(-2.36+i*.175,1.62,-7.09,.065,1.94,.1,'402c32')
	for x in [-2.4,-1,1,2.4]: box(x,1.53,-7,.2,2.34,.24,'bd5430')
	roof(0,-8.65,6.5,2.86)
	var gate = -5.75
	for x in [-1.3,1.3]:
		box(x,1.46,gate,.23,2.94,.23,'b84328')
		box(x,.26,gate,.33,.53,.33,'3f3940')
		lantern(x,gate+.1)
	box(0,2.27,gate,3.75,.14,.17,'c04c2e')
	box(0,2.86,gate,4,.23,.33,'ce5432')
	box(0,3.04,gate,4.31,.14,.45,'3d3540')
	box(0,2.56,gate+.16,.48,.74,.07,'57402c')
	sign_text('北\n山',Vector3(0,2.56,gate+.21),.2)
	tree(-6.75,-7.65,5.5,false)
	tree(-3.25,-6.35,4.8,true)
	tree(3.4,-6.65,5.1,true)
	tree(6.85,-7.85,5.4,false)
	for i in 8:
		var x = 1.6+i
		box(x,.37,5.5,.11,.8,.11,'785742')
		box(x,.49,5.5,1,.11,.09,'966442')
		box(x,.25,5.5,1,.09,.09,'ad7b50')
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

func shopping_lane():
	path(0,0,21,9,true)
	for i in 32:
		for j in 6:
			box(i*.62-9.6+(j%2)*.31,.023,j*.51-1.2,.6,.02,.49,pick(['b89b86','bf9f86','ccae93','c3a28a']))
	finish()
	for i in 4:
		var x = -7.5+5*i
		shop(x,['茶  房','鳴 坂 レ コ ー ド','氷  み ず き','川  口  屋'][i],['6a794b','aa3936','367678','996236'][i])
	finish()
	for x in [-5.4,.08,5.4]: lantern(x,-2.8)
	for i in 16:
		box(-3.8+i*.49,.12,3.9,.475,.22,1.75,pick(['88513b','a26642','985f42']))
	for i in 9:
		box(-4+i,.59,4.68,.09,1,.09,'66393a')
	box(0,.94,4.68,8,.1,.13,'813d32')
	path(0,5.8,24,2.1)
	for i in 150:
		box(rng.randf_range(-11,11),.03,rng.randf_range(5,7),.3,.04,.06,'9bc7af')
	for x in [-6,6]: tree(x,6,4.2,true)
	for x in [-4,4]: lantern(x,4.6)
	box(5.5,1,2.6,.076,2,.08,'443941')
	box(5.5,1.9,2.6,.75,.68,.11,'ad4130')
	sign_text('北山行',Vector3(5.5,1.92,2.67),.18)
	box(3,.65,-2.25,1.7,1.32,.48,'382738')
	box(3,1.33,-2.25,1.8,.09,.58,'613638')
	box(3,.78,-1.87,1.74,.12,.34,'492c31')
	for i in 23:
		box(2.25+i*.068,.86,-1.87,.063,.047,.29,'fff0c0')
		if i%7 not in [2,6]: box(2.28+i*.068,.905,-1.92,.036,.045,.15,'251f2f')
	for x in [2.22,3.78]: box(x,.4,-1.8,.11,.8,.1,'432b34')

func shop(x,title,tint):
	box(x,1.92,-5.65,4.95,3.85,4,'dcab78')
	for j in 2:
		var y = 1.15+j*1.95
		box(x,y,-3.61,4.48,1.38,.1,'563238')
		for i in 16:
			box(x-2.06+i*.275,y,-3.54,.24,1.2,.08,pick(['ffc06638','ffe19038','f2954b38'] if j==0 else ['736171','585265','a77e70']))
		for k in [-1,0,1]: box(x,y+k*.57,-3.47,4.54,.06,.08,'653537')
	for p in [-2.34,-.72,.72,2.34]: box(x+p,1.95,-3.46,.13,3.9,.17,'683636')
	for i in 6:
		box(x,2.43-i*.065,-3.55+i*.145,4.76,.1,.2,tint)
	for i in 10:
		box(x-2.12+i*.47,1.9,-2.81,.445,.45,.06,tint)
		box(x-2.12+i*.47,1.76,-2.77,.45,.044,.035,'ffd692')
	box(x,2.66,-3.13,3.4,.67,.18,'522e31')
	sign_text(title,Vector3(x,2.66,-3.02),.31)
	roof(x,-5.45,5,3.98)
	for side in [-1,1]:
		var bx = x+side*1.92
		box(bx,.24,-3,.52,.5,.52,'975239')
		for k in 9: box(bx+rng.randf_range(-.2,.2),rng.randf_range(.54,.85),-3+rng.randf_range(-.2,.2),.16,.25,.16,pick(['477342','91aa4d','ef8164']))
