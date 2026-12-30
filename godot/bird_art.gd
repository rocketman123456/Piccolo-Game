extends 'res://animal_canvas.gd'

const TYPES = ['鸡','鸭','乌鸦','麻雀','猫头鹰']
const GOLD = Color('edac46')
const TEAL = Color('396a60')
const PLUM = Color('44425a')
const WINGS = {
	'鸡':[2,4,6,7,7,7,6,5,3], '鸭':[4,7,9,9,8,7,5,2],
	'乌鸦':[3,6,8,9,9,8,8,7,5,3], '麻雀':[2,5,6,7,6,5,4,2], '猫头鹰':[2,4,5,6,6,6,6,6,5,4,4,2]
}
var kind: String
var coat: Color
var patch: Color
var pattern: int
var spirit: bool

func _init(name: String,dye: Color,mark: Color,variant: int,other: bool):
	kind = name
	coat = dye
	patch = mark
	pattern = variant
	spirit = other

func frame(view: int,step: int,mode: int,state: String) -> Texture2D:
	var flying = kind in ['乌鸦','麻雀','猫头鹰'] and state in ['逃跑','飞行','追逐']
	var swimming = state=='游泳'
	var key = Vector3i(view,step,5 if flying else (6 if swimming else mode))
	if frames.has(key): return frames[key]
	begin()
	var side = view==2
	var back = view==1
	var asleep = mode==3
	var owl = kind=='猫头鹰'
	var duck = kind=='鸭'
	var crow = kind=='乌鸦'
	var sparrow = kind=='麻雀'
	var speed = mode if mode in [1,2] else 0
	var beat = WAVE[step]
	var x = 29 if side else 32
	var y = 31 if flying else 33-absi(beat)*speed/2
	if swimming: y = 37
	if asleep: y = 37-int(step in [2,3])
	var hx = x+(4 if owl else (11 if duck else 8)) * int(side)
	var hy = y-(11 if duck else 9)-int(step in [1,2])
	if flying: hy = y-5
	if asleep: hy = y-4
	if mode==4: hy = 35+beat
	if sparrow and speed and not flying: y -= maxi(0,beat)*2
	if side or back: _tail(x,y,side,beat)
	if not (swimming or flying or asleep):
		for d in [-1,1]:
			var stride = d*beat*speed
			var foot = x+3*d+stride*int(side)
			var sole = 45-maxi(0,d*WAVE[(step+2)%8])*speed
			if sparrow: sole = y+12
			var dye = patch if crow else GOLD
			stroke(x+3*d,y+4,foot,sole-1,edge(dye),3)
			stroke(x+3*d,y+4,foot,sole-1,dye)
			bar(foot-2,sole,6,dye)
			bar(foot-2,sole+1,6,edge(dye))
			if duck: bar(foot-3,sole-1,7,dye,2)
	if back: _head(hx,hy,view,false)
	if flying and side: _flight_wing(x+4,y-3,-1,beat,shade(coat))
	if duck:
		stroke(x+int(side)*7,y-3,hx,hy+3,edge(coat),10)
		stroke(x+int(side)*7,y-3,hx,hy+3,IVORY,8)
		form(x,y-6,[6,10,12,14,14,15,15,15,14,13,11,8],coat,[],-5*int(not side))
	else:
		form(x,y-8,[3,6,8,9,10,11,11,11,11,11,11,10,10,9,8,6,4],coat,[],int(side and not owl)-int(sparrow))
	if not back and not crow:
		var bib_x = x+5*int(side)
		var bib = Color('96523a') if duck else light(coat)
		form(bib_x,y-5,[3,5,6,7,7,7,7,6,5,3],bib)
		if owl or pattern==1:
			for i in [-4,0,4]: stamp(bib_x+i-1,y,['a a',' a'],coat,shade(bib))
	for d in [-1,1]:
		if side and d==1: continue
		if flying: _flight_wing(x+4*d,y-2,d,beat,coat)
		else: _folded(x+d*(3 if side else 9),y-4,d,side)
	if not flying and pattern:
		for d in [-1,1]:
			if side and d>0: continue
			var wing = x+d*(3 if side else 9)
			match pattern:
				1: bar(wing-1,y,3,IVORY)
				2: stamp(wing-2,y-2,[' aaa','aaaa','baa',' b'],coat,light(coat))
				3:
					for n in [0,3]: stroke(wing-2,y-2+n,wing+1,y+n,patch)
	if not back: _head(hx,hy,view,asleep or (mode==0 and step==6))
	if swimming:
		bar(0,42,64,Color.TRANSPARENT,6)
		bar(x-13+beat,42,23,Color('afdfd7'))
		bar(x-17-beat,44,10,Color('6794a1'))
		bar(x+8,43,7,IVORY)
	return finish(key)

func _tail(x: int,y: int,side: bool,beat: int):
	var c = PLUM if kind in ['乌鸦','鸭'] else shade(coat)
	if not side:
		form(x,y-11,[3,6,7,6,6,6,5,5,4],c)
	elif kind=='鸡':
		stamp(x-19,y-13+beat/2,['    rrr','  rrlllr',' rlcccssr','rlcssccsr','rsrrslccsr','r rlccsscsr',' rlcsssccsr','rcrrscccssr','r rllcccssr',' rccssccsr','  rscssssr','   rrrrrr'],TEAL,coat)
	else:
		var tip = x-(20 if kind in ['麻雀','乌鸦'] else 15)
		var rise = -6 if kind=='鸭' else 4
		for i in 3:
			stroke(x-5,y+i,tip+i,y+rise+beat/2+i*2,edge(c),4)
			stroke(x-5,y+i,tip+i,y+rise+beat/2+i*2,c if i else light(c),2)

func _folded(x: int,y: int,d: int,side: bool):
	var dye = shade(coat)
	if kind=='麻雀': dye = patch
	if kind=='鸭': dye = Color('827766')
	if side:
		form(x,y,WINGS[kind],dye)
		if kind=='鸭':
			bar(x-5,y+2,10,IVORY,4)
			bar(x-6,y+3,9,Color('456091'),2)
		else:
			for i in [-3,0,3]: stroke(x+i,y+3,x+i-2,y+5,light(dye),2)
	else:
		form(x,y,[1,2,3,3,3,3,3,3,2,2,1],dye)
		for i in [2,5]: stroke(x+d,y+i,x-d,y+i+1,light(dye))

func _flight_wing(x: int,y: int,d: int,beat: int,c: Color):
	var span = 20 if kind=='猫头鹰' else 18
	var tip = y-4-beat*6
	var elbow = y-5-beat*2
	for layer in 2:
		for i in 5:
			var feather = edge(c) if not layer else (shade(c) if i>1 else c)
			var width = 5 if not layer else 3
			stroke(x,y+2*i,x+8*d,elbow+2*i,feather,width)
			stroke(x+8*d,elbow+2*i,x+(span-i*2)*d,tip+3*i,feather,width)
	stroke(x+2*d,y-1,x+8*d,elbow-1,light(c),2)
	stroke(x+8*d,elbow-1,x+(span-1)*d,tip,light(c))
	for i in 3: bar(x+d*(7+i*2),elbow+3-i*beat,2,light(c))

func _head(x: int,y: int,view: int,closed: bool):
	var side = view==2
	var owl = kind=='猫头鹰'
	var crow = kind=='乌鸦'
	var duck = kind=='鸭'
	var c = TEAL if duck else coat
	if spirit: c = coat
	if owl:
		for d in [-1,1]: stamp(x+d*5,y-10,['    r#','  rrl#',' rllcs#','rlccss#','cccss#'],coat,patch,d)
		form(x,y-7,[5,8,10,11,11,12,12,12,12,12,11,10,9,7,4],coat)
	else: form(x,y-7,[3,5,6,7,7,8,8,8,8,8,7,6,5,3],c)
	if kind=='鸡':
		stamp(x-5,y-12,['     rr',' rr rlcr rr','rllrlccrrlcr','rlcccccclccr','rccccccccss#',' rssssssss#'],Color('bb423a'),coat)
	if view==1: return
	var beak = x+(7 if side else 0)
	for d in [-1,1]:
		if side and d<0: continue
		var ex = x+d*(5 if owl else 4)
		if owl:
			form(ex,y-5,[2,4,4,5,5,5,5,4,3,2],IVORY)
			bar(ex-3,y-3,7,patch,6)
			bar(ex-2,y-3,5,GOLD,6)
		elif kind=='麻雀':
			stamp(ex-3*d,y-2,['aaaaccc','waaaaac','wwwwww','wwaaww','wwaaw','www'],coat,INK,d)
		elif crow or duck: bar(ex-2,y-2,5,light(c),4)
		eye_at(ex,y,closed,patch,d)
	if kind=='鸡': stamp(beak-3,y+3,[' rlccr','rlcccsr','rcccssr',' rsssr','  ###'],Color('bc403a'),coat)
	if duck and side: stamp(beak-2,y+1,['rrrrr','llcccrrrr','cccscccccr','sssssssss#',' ########'],GOLD,coat)
	elif duck: stamp(beak-5,y+1,['  rrrrrrr',' rllccccc#','rlcccccccc#','rsssssssss#',' #########'],GOLD,coat)
	elif crow and side: stamp(beak-1,y,['rrrrrr','rllcccrr','rcccccss#','rsssss##','#######'],PLUM,coat)
	elif side: stamp(beak-1,y+1,['rrrr','llccsr','csss##',' ###'],GOLD,coat)
	else: stamp(beak-2,y+1,[' rrr','rllcs#',' rss#','  ##'],PLUM if crow else GOLD,coat)
