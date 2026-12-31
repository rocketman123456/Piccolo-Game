extends 'res://animal_canvas.gd'

const Animals = preload('res://animals.gd')
const Insects = preload('res://insect_art.gd')
const Birds = preload('res://bird_art.gd')
const FAMILY = {'猫':0,'狗':1,'兔子':2,'狐狸':3,'猪':4,'羊':5,'狸猫':1,'野猪':4,'猴子':1,'松鼠':3}
const COAT = {'牛':'efe1c2','山羊':'d4c4a7','马':'a85d3c','鹿':'bf7342','鸡':'f8e6bf','鸭':'d1b998','乌鸦':'514d69','麻雀':'b48462','猫头鹰':'936544','青蛙':'81ad5d'}
const SIZE = {'牛':1.28,'马':1.55,'山羊':.92,'鹿':1.42,'鸡':.51,'鸭':.49,'麻雀':.27,'乌鸦':.42,'猫头鹰':.56,'青蛙':.23,'松鼠':.32,'猴子':.66,'野猪':.8,'狸猫':.49}
const BUG = Insects.BUG
const BODY = {
	'牛':[10,14,16,17,18,18,18,18,18,18,18,18,17,17,16,15,12,9],
	'马':[9,13,15,16,17,17,17,17,17,17,16,15,14,11,7],
	'鹿':[8,11,13,14,15,15,15,15,14,13,11,8],
	'山羊':[7,11,13,14,15,15,15,15,15,14,14,13,12,9,6]
}
const HEAD = {
	'牛':[5,8,9,10,10,10,10,10,9,8,8,7,7,7,6,4],
	'马':[3,5,6,7,7,7,7,6,6,5,5,5,5,5,4,3],
	'鹿':[3,5,6,7,7,7,6,6,5,5,4,4,3,2],
	'山羊':[3,6,7,8,8,8,7,7,6,6,5,4,3]
}
var kind: String
var artist
var coat: Color
var patch: Color
var px: float
var pattern: int
var spirit: bool

func _init(species: String,gene: int,marks: int,other: bool):
	kind = species
	pattern = marks
	spirit = other
	if kind in BUG:
		artist = Insects.new(kind,other)
		px = .019
		return
	if kind in SIZE: px = SIZE[kind]/(42 if kind in BODY else 32)
	if kind in FAMILY:
		var recipe = Animals.preset(FAMILY[kind])
		recipe.kind = kind
		match kind:
			'狸猫': recipe.merge({'coat':1,'marking':6,'ears':3,'pattern':2,'build':2},true)
			'松鼠': recipe.merge({'coat':1,'ears':3,'tail':1},true)
			'猴子': recipe.merge({'coat':1,'ears':3,'tail':4,'marking':5},true)
			'野猪': recipe.merge({'coat':1,'ears':0,'tail':4,'marking':6},true)
		if marks: recipe.pattern = marks
		if gene: recipe.coat = [recipe.coat,5,7][gene]
		if spirit: recipe.merge({'coat':2,'marking':7,'eyes':2,'accessory':3},true)
		artist = Animals.new(recipe)
		if kind not in SIZE: px = artist.pixel_size()*1.28
		return
	coat = Color(COAT[kind])
	if gene: coat = coat.lerp(Color('c98b57' if gene == 1 else '7e8296'),.4)
	patch = Color('503b41') if not spirit else Color('458c8d')
	if spirit: coat = Color('dbefe4')
	if kind in Birds.TYPES: artist = Birds.new(kind,coat,patch,pattern,spirit)

func frame(view: int,step: int,state: String) -> Texture2D:
	if kind in BUG: return artist.frame(view,step,state)
	var speed = 2 if state in ['逃跑','驱赶','追逐','飞行','骑乘'] else int(state in ['散步','跟随','归巢','觅食','游泳'])
	var mode = 3 if state=='睡眠' else (4 if state=='进食' else speed)
	if kind in FAMILY: return artist.frame(view,step,['','walk','run','sleep','eat'][mode])
	if kind in Birds.TYPES: return artist.frame(view,step,mode,state)
	if state=='骑乘': mode = 5
	if state=='游泳': mode = 6
	var key = Vector3i(view,step,mode)
	if frames.has(key): return frames[key]
	begin()
	if kind=='青蛙': _frog(view,step,speed,mode)
	else: _ungulate(view,step,speed,mode)
	return finish(key)

func _ungulate(view: int,step: int,speed: int,mode: int):
	var side = view == 2
	var back = view == 1
	var sleep_pose = mode == 3
	var swing = WAVE[step]
	var tall = kind in ['马','鹿']
	var x = 29 if side else 32
	var y = (28 if tall else 30)-absi(swing)*speed/2
	var body = BODY[kind]
	if sleep_pose: y = 45-body.size()/2-int(step in [2,3])
	var hx = x+(15 if side else 0)
	var hy = y-(11 if tall else 9)-int(step in [2,3])
	if kind=='鹿': hy = maxi(14,hy)
	if sleep_pose: hy = y-3
	if mode==4: hy = 34+swing
	if back: _head(hx,hy,view,sleep_pose)
	if not sleep_pose:
		for i in 4:
			var far = i<2
			var d = 1 if i%2 else -1
			var phase = (step+4*int(i in [0,3])+int(speed==2 and far))%8
			var hip = x+d*((12 if kind in ['马','牛'] else 10) if side else 6)-d*int(far)
			var toe = hip+(WAVE[phase]*speed+2*int(far) if side else 0)
			var sole = 46-int(far)*2-maxi(0,WAVE[(phase+2)%8])*speed
			limb(hip,y+2,toe,sole,-d*2 if side else 0,coat,patch,far,true,side)
	var top = y-body.size()/2
	if side: _tail(x-body[6]+1,mini(y-4,28),swing)
	form(x,top,body if side else [4,7,9,10,10,11,11,11,11,11,11,10,10,9,7,4],coat)
	if kind=='牛' or pattern==2:
		stamp(x-8,top+2,['   aaaaa',' aaaaaaa','aaaaaaa','aaaaaaa','aaaaaa','baaaaa',' bbaa','  bb'],coat,patch)
		stamp(x+2,top+5,[' aa','aaaa','aaaaa','aaaaa','baab',' bb'],coat,patch)
	if kind=='鹿' or pattern==1:
		for i in 5:
			var sx = x-7+i*3
			bar(sx,top+3+2*(i%2),2,IVORY,2)
			bar(sx-1,top+7+i%2,1,IVORY)
	if pattern==3:
		for i in [-4,0,4]: stroke(x+i,top+1,x+i-2,top+5,shade(coat),2)
	if mode==5:
		stamp(x-8,top-2,['rrr          rrr','rccrrrrrrrrrrccr','rlccccccccccccsr','rcccccccccccsssr','rssssssssssssssr',' raaaaaaaaaaaar',' raallllllllaaar',' rbbbbbbbbbbbbr','  ############'],Color('86472e'),Color('39617a'))
		bar(x-1,top+5,3,patch,7)
		bar(x-1,top+9,3,Color('e8b655'),2)
	if back: _tail(x,mini(y-3,28) if kind in ['马','牛'] else y-3,swing)
	else:
		var base = hx-(6 if side else 0)
		if side and kind=='马':
			stroke(hx-6,hy-4,base-2,y-5,patch,8)
			for i in 3: stroke(hx-7,hy+i*3,hx-12,hy+6+i*2,edge(patch),2)
		if not sleep_pose and mode!=4:
			stroke(base,y-4,hx,hy+2,shade(coat),11)
			stroke(base,y-4,hx,hy+2,coat,9)
			stroke(base-3,y-5,hx-3,hy+2,light(coat),2)
		_head(hx,hy,view,sleep_pose or (mode==0 and step==6))

func _tail(x: int,y: int,swing: int):
	match kind:
		'马':
			form(x-2+swing,y,[1,3,4,5,5,6,6,6,6,6,6,6,6,6,6,5,4,4],patch,[1,3,3,3,2,2,1,1,1,0,0,0,0,0,0,0,1,2])
			stroke(x+swing-5,y+4,x+swing-6,y+12,light(patch),1)
		'牛':
			stroke(x,y,x+swing-2,y+11,INK,4)
			stroke(x,y,x+swing-2,y+11,coat,2)
			stamp(x+swing-4,y+9,[' rr','rllr','rccsr','rcssr','rssr',' ##'],patch,coat)
		'鹿','山羊': stamp(x-4+swing/2,y-4,['rrr','rllrr','rlcccr',' rsssr','  rrr'],IVORY,coat)

func _head(x: int,y: int,view: int,closed: bool):
	var side = view==2
	var horn = Color('dec696') if kind=='牛' else patch
	for d in [-1,1]:
		if kind=='马': stamp(x+3*d,y-5,['   r#','  rlc#',' rlap#','rcapb#','rccss#','csss#'],coat,ROSE,d)
		else: stamp(x+6*d,y-5,['     rrr','  rrrllr','rlcccar','rcaabr',' rssr'],coat,ROSE,d)
		match kind:
			'鹿': stamp(x+3*d,y-13,['     #',' #  rl',' r# rc   #',' rc#rc  rc','  rcrc#rc','   rcccr','    rc#','   rc#','  rc#',' rc#'],horn,coat,d)
			'牛': stamp(x+6*d,y-10,['    r#','    l#','   rl#','rrrls#','lccs#','css#'],horn,coat,d)
			'山羊': stamp(x+3*d,y-12,['     #','   rl#','  rlc#',' rlcs#','rlcs#','rcss#','rcs#'],horn,coat,d)
	if side: form(x,y-6,HEAD[kind],coat,[3,5,6,7,7,8,8,9,10,11,12,12,12,11,10,8])
	else: form(x,y-6,HEAD[kind],coat)
	if kind=='马': stamp(x-6,y-8,['   rrrrrr',' rrllllccrr','rlccccccsssr','rcccccsssssr','rcsssccssrs','rssrccsr  r',' r rcsr','   rsr'],patch,coat)
	if view==1: return
	var nose = x+(10 if side else 0)
	if kind=='牛': stamp(nose-6,y+2,['  rrrrrrrrr',' rlllllllccr','rlcccccccccs#','rcc##ccc##cs#','rcc##ccc##ss#',' rccsssssss#','  #########'],Color('dd9585'),coat)
	elif kind=='马':
		stroke(x+int(side)*3,y-3,nose,y+5,IVORY,3)
		stamp(nose-4,y+4,[' rrrrrrr','rllcccccr','rc#ccc#s#','rc#ccs#s#',' rsssss#','  #####'],shade(coat),patch)
	else:
		if kind=='山羊': stamp(nose-3,y+4,['rlcccsr','rlcccs#','rcccss#',' rcss#',' rcss#','  rs#','   #'],IVORY,patch)
		stamp(nose-3,y+2,[' lllll','ll###ll','ccs#ccc',' cssss'],IVORY,patch)
	for d in [-1,1]:
		if side and d<0: continue
		var ex = x+(5 if kind=='牛' else 4)*d
		bar(ex-1,y-3,3,light(coat))
		eye_at(ex,y,closed,patch,d)
	if spirit: stamp(x-2,y-5,['  a',' awa','  a'],coat,patch)

func _frog(view: int,step: int,speed: int,mode: int):
	var side = view==2
	var swim = mode==6
	var lift = 0 if swim else maxi(0,WAVE[step])*speed*2
	var y = 36-lift+int(mode==3)*2
	var x = 30 if side else 32
	var face = x+int(side)*6
	for d in [-1,1]:
		var knee = x+9*d
		if side: knee = x-8+2*d
		form(knee,y,[2,4,5,5,5,4,2],shade(coat))
		var foot = knee-(lift+int(swim)*5 if side else -d*lift/2)
		stroke(knee,y+4,foot,y+7,shade(coat),3)
		bar(foot-2,y+8,6,edge(coat))
	form(x,y-4,[5,8,10,11,11,11,11,10,9,8,6,4],coat)
	if view!=1: form(face,y,[6,8,9,9,8,6,4],IVORY)
	for d in [-1,1]:
		if side and d<0: continue
		var ex = face+6*d
		form(ex,y-10,[1,3,4,4,4,4,3,2],coat)
		if view!=1:
			bar(ex-2,y-8,5,Color('eabb53'),4)
			eye_at(ex,y-6,mode==3 or step==6,patch,d)
			bar(ex-2,y-2,4,ROSE)
		if not swim:
			stroke(ex,y+3,ex+d,y+7,shade(coat),3)
			bar(ex-2,y+8,5,edge(coat))
	if view!=1:
		bar(face-6,y,13,edge(coat))
		if mode==4: stroke(face,y+1,face+int(side)*10,y+4+WAVE[step],ROSE,2)
	if view==1 or pattern:
		match pattern:
			1: bar(x-1,y-4,3,light(coat),6 if view==1 else 2)
			2: stamp(x-4,y-4,['aa aaa','aa  aa',' b   b'],coat,patch)
			_:
				for i in [-3,0,3]: bar(x+i,y-3+absi(i)/2,2,patch,2)
