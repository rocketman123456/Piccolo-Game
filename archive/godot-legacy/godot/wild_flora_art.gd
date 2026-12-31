extends RefCounted

# All geometry goes through the terrain layer's instanced, sightline-aware material.
const GREENS = ['55724a','658553','75955b','849957']
const DARK = ['284d43','345949','466349','455c3d']
const PETALS = {'紫阳花':'9a9bd8','彼岸花':'d65b45','萤光草':'a1f4b7','梅树':'e9a2ac','月光花':'dae8ff'}
const CONIFERS = ['杉树','松树']
const FRUITS = {'苹果树':'c44537','柿子树':'e18b38','栗树':'98773a','梅树':'aa6e79','橡树':'8a6439'}

# Same cube batch as box(), with local axes for sloping boughs and leaf sprays.
static func _spray(a,center: Vector3,size: Vector3,yaw: float,tilt: float,color):
	var frame := Basis(Vector3.UP,yaw)*Basis(Vector3.BACK,tilt)
	a.transforms.append(Transform3D(frame*Basis.from_scale(size),center))
	a.colors.append(Color(color))

# Faceted foliage shares one mesh, including trees animated during felling.
static var crown_mesh: SphereMesh

static func _tuft(a,center: Vector3,size: Vector3,yaw: float,tilt: float,color):
	var frame = Basis(Vector3.UP,yaw)*Basis(Vector3.BACK,tilt)
	a.canopy.append(Transform3D(frame*Basis.from_scale(size),center))
	a.tones.append(Color(color))

static func flush(a):
	if a.canopy.is_empty(): return
	if not crown_mesh:
		crown_mesh = SphereMesh.new()
		crown_mesh.height = 1.
		crown_mesh.radial_segments = 7
		crown_mesh.rings = 3
	var batch = a._batch(crown_mesh,a.canopy.size())
	a.get_child(-1).material_override = a.sight
	for i in a.canopy.size():
		batch.set_instance_transform(i,a.canopy[i])
		batch.set_instance_color(i,a.tones[i])
	a.canopy.clear()
	a.tones.clear()

static func tree(a,x,y,z,r,world,season,v):
	var id = r.id
	var bark = '634e43' if not world else '908b9d'
	if id == '白桦树': bark = 'd8ccad'
	if id == '竹子': bark = '7c9650'
	if r.age < 0:
		a.box(x,y+.2,z,.48,.46,.43,bark)
		a.box(x,y+.439,z,.41,.025,.37,'b79a6d')
		a.box(x-.025,y+.455,z+.015,.25,.012,.22,'946946')
		a.box(x-.035,y+.464,z+.01,.13,.012,.1,'dcb57f')
		return
	if r.age < 2:
		a.box(x,y+.055,z,.19,.11,.15,'9d7149')
		a.box(x+.05,y+.13,z,.12,.11,.07,'97bc60')
		return
	var s = (.33 if r.age < 5 else (.62 if r.age < 10 else (1.16 if r.age >= 45 else 1.0))) * (.91+.045*(v%5))
	if id == '御神木': s *= 1.32
	var i = v%4
	var lo = DARK[i] if not world else '486578'
	var hi = GREENS[i] if not world else '8498a4'
	var tip = 'b4c970' if not world else 'b3cede'
	if id in CONIFERS and not world:
		lo = '193f39' if id=='杉树' else '24483c'
		hi = '427153' if id=='杉树' else '50794a'
		tip = '83a764' if id=='杉树' else '98ae63'
	if id == '竹子':
		for j in 3:
			var bx = x+(j-1)*.36*s
			var bz = z+(.19 if j%2 else -.18)*s
			var h = (3.9+.55*((j+v)%3))*s
			a.box(bx,y+h*.49,bz,.13*s,h,.13*s,bark)
			for n in range(1,5):
				a.box(bx,y+h*n/5,bz,.16*s,.06*s,.16*s,'a6af73')
			a.box(bx-.042*s,y+h*.31,bz+.065*s,.025*s,h*.58,.018*s,'b4bf79')
			for n in 3:
				var yaw = (j+v)*.37+n*2.4
				var out = Vector3(cos(yaw),0,-sin(yaw))*s
				var base = Vector3(bx,y+h*(.61+.16*n),bz)
				_spray(a,base+out*.29,Vector3(.79,.16,.36)*s,yaw,.16,hi if n==2 else lo)
				_spray(a,base+out*.49+Vector3.UP*.08*s,Vector3(.5,.085,.17)*s,yaw+.58,-.18,tip if n==2 else hi)
		return
	var evergreen = id in CONIFERS or id == '御神木'
	if season == '秋' and not evergreen:
		lo = '954d38' if id == '枫树' else 'a47b41'
		hi = 'df7043' if id == '枫树' else 'cda752'
		tip = 'ffae59' if id == '枫树' else 'eed383'
	var bloom = season=='春' and id in ['樱花树','梅树']
	if bloom:
		lo = 'ae7285' if id=='樱花树' else '964f69'
		hi = 'f1b1bc' if id=='樱花树' else 'dd8497'
		tip = 'ffe6d9' if id=='樱花树' else 'ffcac0'
	if id == '御神木':
		hi = '91ad98' if not world else 'c3d5de'
		tip = 'c0d1a1' if not world else 'e2eced'
	if season=='冬': tip = 'dee0d9'
	var mid = Color(lo).lerp(Color(hi),.52)
	var width = (.7 if id == '御神木' else .38)*s
	var h = (5.8 if id == '杉树' else (4.9 if evergreen else 3.85))*s
	a.box(x,y+h*.37,z,width,h*.76,width*.92,bark)
	if id!='白桦树':
		var ridge = '987153' if not world else 'bcb0b6'
		var groove = '423637' if not world else '605674'
		a.box(x-width*.31,y+h*.21,z+width*.46,width*.15,h*.39,width*.07,ridge)
		a.box(x+width*.19,y+h*.28,z+width*.46,width*.11,h*.32,width*.06,groove)
		a.box(x+width*.5,y+h*.17,z-width*.11,width*.06,h*.31,width*.18,groove)
	if id == '白桦树':
		for n in 4: a.box(x+.01*s,y+(.25+n*.41)*s,z,width*1.04,.065*s,width*.95,'766f61')
	if id == '御神木':
		a.box(x,y+1.15*s,z,width*1.09,.16*s,width*1.07,'c9b57e')
		a.box(x+.18*s,y+.95*s,z+width*.53,.1*s,.29*s,.04*s,'f2edcd')
	if r.age>=10:
		for n in 3:
			var ang = n*TAU/3+v
			var dx = cos(ang)*s; var dz = sin(ang)*s
			var root = Vector3(x+dx*.22,y+.13*s,z+dz*.22)
			_spray(a,root,Vector3(.57,.22,.19)*s,-ang,-.45,bark)
			if n==0: _spray(a,root+Vector3.UP*.1*s,Vector3(.41,.06,.15)*s,-ang,-.45,'526640' if not world else '587576')
	if id == '杉树':
		for j in 5:
			var d = (2.45-.44*j)*s
			var base = Vector3(x,y+h*(.40+j*.138),z)
			var yaw = v*.29+j*2.4
			_tuft(a,base,Vector3(d,h*.215,d*.92),yaw,0,mid if j>=3 else lo)
			for branch in 5:
				var angle = yaw+branch*TAU/5
				var radial = Vector3(cos(angle),0,-sin(angle))*d
				_tuft(a,base+radial*.31,Vector3(d*.71,h*.087,d*.41),angle,-.37,mid if branch%2 else hi)
			_tuft(a,base+Vector3.UP*h*.083,Vector3(d*.83,h*.13,d*.77),yaw+.48,0,tip if season=='冬' or j>=3 else hi)
		return
	for j in 4:
		var ang = j*PI*.5+v*.37
		var dx = cos(ang)*s; var dz = sin(ang)*s
		var by = y+h*(.57+.085*(j%3))
		_spray(a,Vector3(x+dx*.42,by-.075*s,z+dz*.42),Vector3(1.02,.18,.17)*s,-ang,.36,bark)
		a.box(x+dx*.82,by+.21*s,z+dz*.82,.13*s,.53*s,.13*s,bark)
		if not evergreen and season == '冬':
			_spray(a,Vector3(x+dx*.94,by+.54*s,z+dz*.94),Vector3(.46,.11,.11)*s,-ang,1.02,bark)
			continue
		var depth = (1.45+.2*((v+j)%3))*s
		var pine = id=='松树'
		var base = Vector3(x+dx*.82,by+.55*s,z+dz*.82)
		var out = Vector3(dx,0,dz)
		var across = Vector3(-dz,0,dx)
		var cap = base+Vector3.UP*(.32 if pine else .45)*s
		_tuft(a,base,Vector3(depth*1.08,(.67 if pine else 1.09)*s,depth),-ang,.07,lo)
		_tuft(a,base+out*.32+Vector3.UP*.12*s,Vector3(depth*.86,(.49 if pine else .84)*s,depth*.85),-ang+.28,-.13,mid)
		_tuft(a,cap,Vector3(depth,.55*s,depth*.91),-ang-.23,.09,hi)
		for n in 5:
			var angle = n*2.4+v
			var edge = (out*cos(angle)+across*sin(angle))*.68
			var offset = Vector3.UP*(.19*sin(n*5.2+v)-.09)*s
			_tuft(a,cap+edge+offset,Vector3(.76,.43,.67)*s,angle,.19,tip if n%3==0 else hi)
		if season=='冬': _tuft(a,cap+Vector3.UP*.21*s,Vector3(depth*.8,.21*s,depth*.78),-ang-.23,.09,tip)
		if bloom:
			_spray(a,base+out*.74-across*.24,Vector3(.46,.37,.54)*s,-ang,.22,hi)
			_spray(a,cap+out*.35+Vector3.UP*.21*s,Vector3(.53,.28,.63)*s,-ang,-.12,tip)
		if FRUITS.has(id) and r.stock>0 and (season=='秋' or (id=='梅树' and season=='夏')):
			a.box(x+dx*1.42,by+.13*s,z+dz*1.42,.18*s,.18*s,.18*s,FRUITS[id])
	if evergreen or season != '冬':
		var top = Vector3(x+.12*s,y+h,z)
		_tuft(a,top,Vector3(1.68,.91,1.57)*s,v*.37,0,hi)
		_tuft(a,top+Vector3(-.16,.31,.06)*s,Vector3(1.15,.42,1.09)*s,v*.37+.52,.07,tip)

static func wild(a,k,y,r,season,v):
	var x = k.x; var z = k.z; var id = r.id
	var s = .45 if r.age < 2 else 1.0
	var flowering = (id=='紫阳花' and season in ['春','夏']) or (id=='彼岸花' and season=='秋') or id=='萤光草'
	var dark = '48654b' if not k.y else '4a7276'
	var leaf = '82a15c' if season != '冬' else 'ada480'
	var blade = '916681' if id=='紫苏' and season!='冬' else leaf
	if id in ['香菇','松茸']:
		for j in 3:
			var dx = x+.16*(j-1); var dz = z+.1*(j%2)
			a.box(dx,y+.13*s,dz,.08*s,.27*s,.08*s,'ddcdae')
			a.box(dx,y+.25*s,dz,.23*s,.09*s,.21*s,'966e51' if id=='香菇' else 'b7956a')
		return
	if id == '苔藓':
		for j in 4: a.box(x+.16*(j%2),y+.035,z+.17*(j/2),.32,.09,.26,leaf if j%2 else dark)
		return
	for j in 4:
		var t = j*2.4+v*.37
		var dx = cos(t)*.18*s; var dz = sin(t)*.18*s
		var h = (.23+.07*((v+j)%3))*s
		if id == '藤蔓': h *= 3.2
		if id == '芒草' or id == '野谷穗': h *= 1.55
		a.box(x+dx,y+h*.5,z+dz,.055*s,h,.065*s,dark)
		_spray(a,Vector3(x+dx*1.35,y+h*.72,z+dz*1.35),Vector3(.24,.063,.105)*s,-t,.56,blade)
		if flowering or id == '野谷穗' or id=='芒草':
			a.box(x+dx,y+h,z+dz,.16*s,.13*s,.15*s,PETALS.get(id,'d1b880') if not (k.y and id=='彼岸花') else 'e7e4db')

static func plot(a,k,y,r,info):
	var x = k.x; var z = k.z
	a.box(x,y+.015,z,.96,.09,.96,'634a3c' if r.water else '936d4e')
	for j in 3: a.box(x+(j-1)*.3,y+.072,z,.17,.05,.87,'796047' if r.water else 'a8815a')
	if r.rack:
		for dx in [-.35,.35]: a.box(x+dx,y+.73,z+.23,.055,1.45,.06,'977b51')
		for n in 3: a.box(x,y+.49+n*.39,z+.23,.74,.043,.05,'b99e6e')
	if r.id == '': return
	var t = clampf(float(r.age)/info[1],0,1)
	var mature = t >= 1
	var grain = info[2] in ['谷','稻']; var h = .1+t*(1.16 if r.rack else (.68 if grain else .45))
	for n in 4:
		var bx = x+(n%2-.5)*.42; var bz = z+(n/2-.5)*.4
		a.box(bx,y+.1+h*.5,bz,.06,h,.065,'58724a')
		a.box(bx+.052,y+.09+h*.65,bz,.17,h*.33,.11,'719c53')
		if t > .53:
			var color = info[3] if mature else ('e4c39d' if not grain else '94a85f')
			a.box(bx,y+.1+h,bz,.10 if grain else .21,.24 if grain else .17,.12 if grain else .19,color)
	if r.pest: a.box(x+.12,y+.16+h,z+.2,.085,.065,.065,'514335')

static func bundle(a,k,y,items,by_stump):
	var x=k.x+(.36 if by_stump else 0.0)
	var log_size = items.has('原木') or items.has('竹材')
	var color = '887052' if log_size else '9f8461'
	if items.has('苹果'): color = 'bb5144'
	for j in 3:
		a.box(x+.11*(j-1),y+.12+.04*(j%2),k.z-.09+.12*j,.58 if log_size else .30,.17 if log_size else .11,.19 if log_size else .12,color)
		if log_size: a.box(x+.11*(j-1)+.29,y+.12+.04*(j%2),k.z-.09+.12*j,.02,.15,.17,'c3a47a')
