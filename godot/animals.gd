extends 'res://animal_canvas.gd'

const PATH = 'user://animals.json'
const NAMES = ['猫','狗','兔子','狐狸','猪','羊']
const COLORS = ['金橘','栗棕','雪白','赤茶','桃粉','奶油','炭黑','雾灰']
const FUR = ['d99446','a36140','f8e9ce','c75b34','e49b87','e8bf84','52485a','9793a0']
const PALETTE = {'coat':FUR,'marking':FUR,'eyes':['553442','408470','4886b1','ce8127']}
const FIELDS = {
	'coat':COLORS,'marking':COLORS,'pattern':['纯色','白袜','花斑','虎纹','围脖'],
	'ears':['尖耳','垂耳','长耳','圆耳'],'tail':['细长','蓬松','绒球','卷尾','短尾'],
	'eyes':['深褐','青绿','海蓝','琥珀'],'build':['纤瘦','适中','圆润'],
	'height':['小巧','标准','高大'],'tempo':['舒缓','自然','轻快'],'accessory':['无','红项圈','蓝领巾','铃铛']
}
const LABELS = {'coat':'毛色','marking':'花色','pattern':'花纹','ears':'耳型','tail':'尾型','eyes':'瞳色','build':'体型','height':'身高','tempo':'动作节奏','accessory':'配饰'}
const DEFAULTS = [
	[0,2,1,0,0,1,1,1,2,3], [1,2,2,1,1,0,1,1,1,0], [2,5,0,2,2,0,1,1,1,0],
	[3,2,1,0,1,3,0,1,2,0], [4,4,0,3,3,0,2,1,1,0], [2,6,0,3,4,0,2,1,0,0]
]
const HEIGHT_RATIOS = [.24,.39,.20,.33,.35,.50]
const Pixels = preload('res://pixels.gd')
const EARS = [
	['     rr','    rl#','   rlc#','  rlap#',' rlapb#','rlcapbs#','cccpbss#','cccsss#','cccss#'],
	[' rrrr','rllccrr','rlcccss#','rcccsss#','rcccsss#','rcccsss#','rcccsss#','rccsss#','rccsss#',' rcsss#',' rsss#','  ###'],
	['    rr','   rllr','  rlcac#','  rlaap#',' rlcaap#',' rlcaap#','rlcaapb#','rlcaap#','rccapb#','rccapb#','rccpb#','rccpb#','rccss#','rccss#','cccss#','cccs#'],
	['  rrrr',' rllccr','rlcaacs#','rcappps#','rcappbs#','rccpbs#',' ccss#']
]
const BODIES = [
	[6,10,12,13,14,14,14,14,13,12,11,9,6],
	[7,11,13,14,15,15,15,15,15,14,14,13,12,10,7],
	[3,6,8,10,11,11,12,12,12,12,12,11,11,10,8,5],
	[7,11,14,15,16,16,16,16,15,14,13,11,8],
	[6,10,13,14,15,16,16,16,16,16,16,16,15,15,14,13,11,8],
	[7,11,13,14,15,15,16,16,16,16,16,16,16,15,15,13,11,7]
]
const FACES = [
	[4,7,8,9,9,10,10,10,11,10,11,9,8,6,3],
	[4,6,8,9,9,10,10,10,10,10,9,9,8,7,6,4],
	[3,5,7,8,8,9,9,9,10,10,10,10,9,8,6,4],
	[3,5,7,8,9,9,10,11,12,11,12,10,8,6,4,2],
	[4,6,8,9,10,10,11,11,11,11,11,10,10,9,7,5],
	[4,6,7,8,8,9,9,9,9,9,8,8,7,7,6,4]
]
const PROFILES = [
	[3,5,6,7,8,8,8,8,9,11,11,10,8,6,4],
	[4,6,7,8,8,8,8,8,9,13,14,14,13,11,8,5],
	[3,5,7,8,8,9,9,9,9,10,11,11,10,8,6,4],
	[3,5,6,7,7,8,8,8,9,11,14,15,13,9,6,3],
	[4,6,7,8,9,9,10,10,11,12,12,11,10,9,7,5],
	[4,6,7,7,8,8,8,8,9,10,11,11,10,9,7,4]
]
var look: Dictionary
var species: int
var coat: Color
var mark: Color
var eye: Color
var resting_height: int
var kind: String

static func preset(id: int) -> Dictionary:
	var result = {}
	for field in FIELDS: result[field] = DEFAULTS[id][result.size()]
	result.species = id
	return result

func _init(recipe: Dictionary):
	look = recipe
	species = look.species
	kind = look.get('kind',NAMES[species])
	coat = Color(FUR[look.coat])
	mark = Color(FUR[look.marking])
	eye = Color(PALETTE.eyes[look.eyes])

func preview_scale() -> float:
	return [.76,.88,1.0][look.height]

func pixel_size() -> float:
	if not resting_height: frame(0,0,'')
	return Pixels.STANDING_HEIGHT*HEIGHT_RATIOS[species]*[.82,1.0,1.18][look.height]/resting_height

func interval(action: String) -> float:
	var seconds = .24 if not action else (.12 if action == 'walk' else .075)
	return seconds*[1.25,1.0,.8][look.tempo]

func _ear(x: int,y: int,d: int,c: Color,twitch: int):
	var style = look.ears
	if style == 1: c = shade(c)
	var anchor = [7,0,14,5][style]
	stamp(x-d*(1 if style==1 else 3),y-anchor+twitch,EARS[style],c,Color('f2b099'),d)

func _tail(x: int,y: int,wag: int):
	if kind == '松鼠':
		form(x-4,y-19+wag,[3,6,7,8,8,8,8,7,6,5,4,4,4,4,4,4,4,3,3,2],coat,[3,6,7,8,8,8,7,5,3,0,0,1,2,3,4,5,6,7,7,6])
		stamp(x-9,y-16+wag,['  lllll',' llccccs',' lccrsss',' ccrs',' ccrsccl','  cssccll','   sss'],coat,mark)
		return
	match look.tail:
		0:
			for pass_id in 2:
				for i in 17:
					var cx = x-mini(i,8)+maxi(0,i-13)+wag*i/14
					var cy = y-maxi(0,i-4)-mini(i,4)/2
					var dye = mark if i>=14 else (shade(coat) if i in [7,8,11] else coat)
					if pass_id: bar(cx-1,cy-1,3,dye,3)
					else: bar(cx-2,cy-2,5,edge(coat),5)
		1:
			# A broad plume with a broken, pale brush tip.
			var tip = mark if kind != '狸猫' else INK
			for pass_id in 2:
				for i in 14:
					var cy = y-i*i/19+wag*i/12
					var radius = [2,2,3,3,4,4,5,5,5,4,4,3,2,1][i]
					if not pass_id: bar(x-i-1,cy-radius-1,3,edge(coat),radius*2+3)
					else:
						var dye = tip if i>=9 else coat
						bar(x-i,cy-radius,1,shade(dye),radius*2+1)
						bar(x-i,cy-radius,1,dye,radius+2)
						bar(x-i,cy-radius,1,light(dye),1+int(i==8))
		2: form(x-2,y-5+wag/2,[1,3,4,4,5,4,4,3,1],mark)
		3: stamp(x-8,y-6+wag/2,['  rrrr',' rlccc#','rlcrrcs#','rc# ls#s#','rc# ss#ss',' rs###  s','  rrr'],coat,mark)
		4: form(x-1,y-2+wag/2,[1,2,3,3,2,1],coat)

func _body(x: int,y: int,side: bool):
	var width = look.build-1 if side else look.build-[6,7,4,8,7,6][species]
	var rows = BODIES[species]
	var top = y-rows.size()/2
	if side and species==2:
		form(x-2,top,rows,coat,[2,4,5,6,7,8,9,10,11,12,12,11,11,10,8,5],width)
	elif side and species==3:
		form(x,top,rows,coat,[7,11,14,16,16,16,16,15,15,14,12,10,7],width)
	else: form(x,top,rows,coat,[],width)
	var flank = x-(6 if side else 3)
	var stripe = shade(coat) if look.pattern != 3 else mark
	match look.pattern:
		1:
			bar(x-5,top+rows.size()-4,11,mark,2)
			if species == 0:
				for i in [-4,0,4]: stamp(x+i,top+1,['aaa','aab',' ab',' a'],coat,stripe)
		2: stamp(flank-3,top+2,['  aaaa',' aaaaaa','aaaaaaa','aaaaaaa','aaaaab',' aabb','  bb'],coat,mark)
		3:
			for i in [-5,0,5]: stamp(x+i-1,top+2,['aaa','aaa',' aa',' aa','  b','  b'],coat,stripe)
		4: stamp(x+(5 if side else -4),top+3,['aaaaaa','aaaaaaa','aaaaaaa','baaaaaa',' baaaab','  baab','   bb'],coat,mark)
	match kind:
		'羊':
			var span = 11 if side else 6
			for i in range(-span,span+1,6):
				stamp(x+i-2,top-2+int(absi(i)>7),[' rrrr','rllllr','llcccc','cccssc','ccsccc'],coat,mark)
				stamp(x+i-2,top+13,['lcccs','cccss','cssss','ssssr','rssr',' ##'],coat,mark)
			for i in [-4,2]: stamp(x+i,top+7,['lccc','cccs','css'],coat,mark)
		'野猪':
			for i in range(-5,7,3): stamp(x+i,top-3+absi(i)/3,['#','rs#','rsc#','sscc','sccc'],coat,mark)
			for i in [-5,0,5]: stroke(x+i,top+6,x+i-2,top+10,shade(coat),2)
		'松鼠':
			for i in [0,3]: stroke(flank-1,top+4+i,flank+7,top+3+i,edge(coat),2)
		'狸猫': stamp(flank-1,top+6,['ssscsss',' ssscs','  s s'],coat,mark)

func _head(x: int,y: int,side: bool,back: bool,blink: bool,twitch: int):
	var c = mark if species == 5 else coat
	var cream = mark if look.pattern in [1,2,4] else light(c)
	var spread = 6+look.build
	var top = y-8
	var grow = look.build-1
	var ear_y = top+(6 if kind == '猴子' else 2)
	if look.ears==2: ear_y = maxi(15+absi(twitch),ear_y)
	_ear(x+(3 if side else spread),ear_y,1,c,twitch)
	if not side: _ear(x-spread,ear_y,-1,c,0)
	form(x,top,FACES[species],c,PROFILES[species] if side and not back else [],grow)
	if look.pattern == 2:
		stamp(x-6,top+1,['  aaaaa',' aaaaaaa','aaaaaaaa','aaaaaaa','aaaaaa','baaaa',' bbb'],c,mark)
	if look.pattern == 3 or (species == 0 and look.pattern == 1):
		stamp(x-4,top+1,['aa aaa aa','aa aaa aa',' a  a  a','    b'],c,mark if look.pattern == 3 else shade(c))
	if side: _ear(x-5,ear_y,-1,c,-twitch)
	elif look.ears == 1 and not back:
		for d in [-1,1]: _ear(x+d*(spread+1),ear_y,d,c,twitch)
	if species == 5:
		stamp(x-9,top-3,['       rrrr','  rrrrlllllrrr',' rlllllllcllllr','rllccclccccccllr','rlcccssccsccccccr','rcccsscccsscccccr','rsssscccssscccssr',' rssrssssrrsssr','  rr rrrr  rrr'],coat,mark)
	if back: return
	var nose = x+([10,13,10,14,11,10][species] if side else 0)
	if kind == '猴子':
		var face = Color('dd9173')
		stamp(x-7+int(side)*2,y-5,['  aaaa   aaaa',' aaaaaaaaaaaaa','aaaaaaaaaaaaaaa','aaaaaaaaaaaaaaa','aaaaaaaaaaaaaaa','aaaaaaaaaaaaaaa','aaaaaaaaaaaaaaa',' aaaaaaaaaaaaa','   aaaaaaaaa','    bbbbbbb'],c,face)
	elif species in [0,3] or kind == '狸猫':
		for d in [-1,1]:
			if side and d == 1: continue
			stamp(x+d*8,y,['a','aaa','aaaaa','aaaaaaa','aaaaaaaa',' bbbbaaa'],c,cream if kind != '狸猫' else IVORY,-d)
	if species == 4:
		stamp(nose-5,y,['  rrrrrrr',' rllllllcr','rlcccccccs#','rcc##cc##s#','rcc##cc##s#',' rcccssss#','  #######'],Color('df806f') if kind=='猪' else Color('966051'),mark)
		if kind == '野猪':
			for d in [-1,1]:
				if side and d == 1: continue
				stamp(nose+d*4,y+1,['   #','  rw#',' rww#','rww#',' sw#',' ##'],IVORY,mark,d)
	else:
		if side:
			stamp(nose-6,y+1,['aaaaaa','aaaaa##','aaaa###','baaa##',' bbb'],c,cream)
		else:
			stamp(x-4,y+1,['  aaaaa',' aaa#aaa','aaaaaaaaa','baa# #aab',' bb   bb'],c,cream)
		var tip = Color('ac5356') if species in [0,2] else INK
		bar(nose-1,y+2,3,tip)
		bar(nose,y+3,1,tip)
		if kind == '狗' and not blink: stamp(nose-1,y+4,['#pp#',' pp#',' bb'],c,mark)
		if species == 0:
			for d in [-1,1]:
				if side and d > 0: continue
				stroke(x+7*d,y+2,x+13*d,y+1,edge(c))
				stroke(x+8*d,y+3,x+12*d,y+4,edge(c))
	for d in [-1,1]:
		if side and d < 0: continue
		var ex = x+d*(6 if species==4 else (4 if side else 5))
		if kind == '狸猫': stamp(ex-3*d,y-3,['    aaa','  aaaaa','aaaaaaa','aaaaaaa','aaaaaab','baaaab',' bbb'],c,INK,d)
		if kind in ['狗','狸猫','狐狸','松鼠']: bar(ex-1,y-4,3,IVORY)
		if c.get_luminance() < .28 or kind == '狸猫': bar(ex-2,y-2,5,light(c),4)
		eye_at(ex,y,blink,eye,d)
		if species == 3: bar(ex+d*2,y-2,1,INK)
		if species in [2,4]: bar(ex-1+d,y+3,3,ROSE)

func _collar(x: int,y: int,back: bool):
	var dye = Color('3d7692') if look.accessory == 2 else Color('b94136')
	stamp(x-7,y-1,['rllccccccccccsr','rcllllcccccccss',' rcssssssssssr','  rrrrrrrrrrr'],dye,mark)
	if look.accessory == 2: stamp(x-4,y+1,['llccccccs',' lccccss','  cccss','   css','    s'],dye,mark)
	elif look.accessory == 3 and not back: stamp(x-2,y+2,[' ### ','#lwc#','#ccc#','#s#s#',' ###'],Color('eeb24b'),mark)

func frame(direction: int,step: int,action: String) -> Texture2D:
	var mode = ['', 'walk','run','sleep','eat'].find(action)
	var key = Vector3i(direction,step,mode)
	if frames.has(key): return frames[key]
	begin()
	var side = direction == 2
	var back = direction == 1
	var speed = mode if mode in [1,2] else 0
	var sleeping = mode == 3
	var swing = WAVE[step]
	var hop = maxi(0,swing)*speed if species == 2 or kind == '松鼠' else 0
	var lift = hop if hop else absi(swing)*speed/2
	var x = 30 if side else 32
	var y = [34,32,35,32,35,33][species]-lift
	if sleeping: y = 45-BODIES[species].size()/2-int(step in [2,3])
	var hx = x+([11,12,8,13,12,12][species] if side else 0)
	var hy = y-[8,9,9,8,5,9][species]-int(step in [2,3])
	var wag = WAVE[step*2%8]*2 if kind == '狗' else swing
	var twitch = int(step in [2,6])*(2 if look.ears==1 else 1)
	if kind=='猴子':
		hx -= 5*int(side)
		hy -= 4
	if kind=='松鼠':
		hx -= 4*int(side)
		hy -= 2
	if sleeping:
		hy = mini(y-1,37)
		wag = 0
		twitch = 0
	elif mode == 4: hy = 35+swing
	elif not speed:
		match kind:
			'猫','猴子': hx += swing
			'狐狸','松鼠': hy -= maxi(0,swing)
			'猪','野猪': hy += absi(swing)*3
			'羊': hy += [0,3,7,10,10,9,6,2][step]
	if back: _head(hx,hy,side,true,false,twitch)
	else: _tail(x-(12 if side else 7),y,wag)
	if not sleeping:
		for i in 4:
			var far = i<2
			var d = 1 if i%2 else -1
			var paired = speed==2 or species==2
			var phase = (step+4*int(d<0 if paired else i in [1,2]))%8
			var hip = x+d*(([8,9,6,10,10,10][species] if side else 6)-int(far))
			var px = hip+(WAVE[phase]*speed+int(far)*2 if side else 0)
			var sole = 46-int(far)*2-maxi(0,WAVE[(phase+2)%8])*speed
			if species==2: sole = 46-int(far)*2-hop*2
			var leg = mark if species==5 else coat
			var paw = mark if look.pattern==1 else leg
			if species in [4,5] or kind in ['狐狸','狸猫']: paw = edge(leg)
			if look.pattern==1 and not far: leg = mark
			limb(hip,y+2,px,sole,-d*2 if side else 0,leg,paw,far,species in [4,5],side)
	_body(x,y,side)
	if side and kind in ['兔子','松鼠','猴子']:
		form(x-6,y-3,[2,4,5,5,6,6,6,5,4,3],coat)
	if kind in ['猴子','松鼠'] and not back:
		var chest = x+int(side)*5
		form(chest,y-8,[2,4,5,5,6,6,6,6,6,6,5,4,3,2],light(coat))
		if side and kind=='猴子': limb(x+6,y-4,x+9+swing,45 if not sleeping else 43,-2,coat,ROSE,false,false,true)
		else:
			for d in [-1,1]:
				stroke(chest+d*6,y-3,chest+d*3,y+1+swing/2,edge(coat),4)
				stroke(chest+d*6,y-3,chest+d*3,y+1+swing/2,coat,2)
				bar(chest+d*3-1,y+1+swing/2,3,ROSE if kind=='猴子' else mark,2)
	if look.accessory: _collar(hx,y-5 if back else y,back)
	if back: _tail(x+5,y+2,wag)
	else: _head(hx,hy,side,false,sleeping or (not speed and step==6),twitch)
	if key == Vector3i.ZERO: resting_height = image.get_used_rect().size.y
	return finish(key)
