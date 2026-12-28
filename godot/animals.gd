extends RefCounted

const PATH = 'user://animals.json'
const NAMES = ['猫','狗','兔子','狐狸','猪','羊']
const COLORS = ['金橘','栗棕','雪白','赤茶','桃粉','奶油','炭黑','雾灰']
const FUR = ['e8a244','a46040','fff2da','d96132','f59c9c','f3cd94','494052','9294a6']
const PALETTE = {'coat':FUR,'marking':FUR,'eyes':['483040','408470','4886b1','ce8127']}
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
# Standing height including ears, relative to the standard resident.
const HEIGHT_RATIOS = [.24,.39,.20,.33,.35,.50]
const WAVE = [0,1,2,1,0,-1,-2,-1]
const Pixels = preload('res://pixels.gd')
const INK = Pixels.INK
const IVORY = Pixels.IVORY
const PINK = Color('ed8886')
var look: Dictionary
var species: int
var coat: Color
var mark: Color
var eye: Color
var image: Image
var frames = {}
var resting_height: int

static func preset(id: int) -> Dictionary:
	var result = {}
	for field in FIELDS: result[field] = DEFAULTS[id][result.size()]
	result.species = id
	return result

func _init(recipe: Dictionary):
	look = recipe
	species = look.species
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

func oval(x: int,y: int,w: int,h: int,c: Color):
	for dy in range(-h,h+1):
		var dx = roundi(w*sqrt(1.0-float(dy*dy)/((h+.3)*(h+.3))))
		image.fill_rect(Rect2i(x-dx,y+dy,dx*2+1,1),c)

func fur(x: int,y: int,w: int,h: int,c: Color):
	oval(x,y,w+1,h+1,INK)
	oval(x,y,w,h,c.lerp(INK,.42))
	oval(x,y-1,w-1,h-1,c)
	if w >= 4 and h >= 3:
		var light = c.lerp(IVORY,.42)
		image.fill_rect(Rect2i(x-w/2,y-h+1,w/2+1,1),light)
		image.fill_rect(Rect2i(x-w/2-1,y-h+2,2,1),light)
		image.fill_rect(Rect2i(x+2,y-h+2,2,1),light)

# Stepped shoulders and haunches, with a straight back between them.
func torso(x: int,y: int,w: int,h: int):
	var shade = coat.lerp(INK,.42)
	var light = coat.lerp(IVORY,.32)
	var wool = species == 5
	if wool: w += 2
	for dy in range(-h-1,h+2):
		var edge = h+1-absi(dy)
		var inset = maxi(0,5-edge)+maxi(0,2-edge)+int(dy > 0 and edge < 4)
		var half = w+1-inset
		image.fill_rect(Rect2i(x-half,y+dy,2*half+1,1),INK)
		if edge == 0: continue
		var inner = half-1-int(edge == 1)
		image.fill_rect(Rect2i(x-inner,y+dy,2*inner+1,1),shade)
		if dy < h-1:
			image.fill_rect(Rect2i(x-inner,y+dy,2*inner-1,1),coat)
		if dy >= h-3 and not wool:
			var belly = mark if look.pattern == 1 else light
			var span = mini(inner-1,w-6+(dy-h+3)*2)
			image.fill_rect(Rect2i(x-span,y+dy,2*span+1,1),belly if dy < h else belly.lerp(INK,.3))
	image.fill_rect(Rect2i(x-w+4,y-h+1,w-3,1),light)
	image.fill_rect(Rect2i(x-w+2,y-h+2,3,1),light)
	if wool:
		for offset in range(-w+4,w-2,6):
			var cx = x+offset
			image.fill_rect(Rect2i(cx-1,y-h-2,3,1),INK)
			image.fill_rect(Rect2i(cx-1,y-h-1,3,1),coat)
			image.fill_rect(Rect2i(cx-1,y+1,3,1),shade)
			image.set_pixel(cx-2,y,shade)
			image.set_pixel(cx+2,y,shade)
			image.fill_rect(Rect2i(cx-1,y+h+1,3,1),shade)
			image.fill_rect(Rect2i(cx-1,y+h+2,3,1),INK)

# Inner edge to outer edge, mirrored at the two temples.
const POINT = ['     ##','    #L#','   #LC#','  #LCP#',' #LCpP#','#LCppPS#','#CpppPS#','#CSpPSS#','#CCSSS#']
const FLOP = [' ###',' #LL##','#LCCCS#','#LCCCSS#','#CCCSSS#','#CCSSSS#','#CCSSSS#','#CSSSSS#','#CSSSSS#','#CSSSSS#','#CSSSSS#',' #SSSS#',' #SSS#','  ###']

func ear(x: int,y: int,d: int,base: Color):
	match look.ears:
		0,1:
			var pointed = look.ears == 0
			var rows = POINT if pointed else FLOP
			var dye = base if pointed else base.lerp(INK,.28)
			var colors = {'#':INK,'C':dye,'L':dye.lerp(IVORY,.32),'S':dye.lerp(INK,.42),'P':PINK,'p':PINK.lerp(INK,.32)}
			for i in rows.size():
				var row: String = rows[i]
				for j in row.length():
					if row[j] != ' ':
						image.set_pixel(x+d*(j-(3 if pointed else 1)),y+i-(9 if pointed else 3),colors[row[j]])
		2:
			fur(x,y-6,3,9,base)
			oval(x,y-6,1,6,PINK)
		3:
			fur(x,y-1,4,4,base)
			oval(x,y-1,2,2,PINK)

func tail(x: int,y: int,swing: int):
	if look.tail >= 2: y += swing/2
	match look.tail:
		0,1:
			var r = 1 if look.tail == 0 else 4
			for i in 10:
				var cy = y-i*i/9+swing*i/9
				oval(x-i,cy,r+1,r+1,INK)
			for i in 10:
				var dye = coat if i<7 else mark
				var cy = y-i*i/9+swing*i/9
				oval(x-i,cy,r,r,dye.lerp(INK,.42))
				oval(x-i,cy-1,r,r-1,dye)
				if i in [3,4,7]: image.set_pixel(x-i,cy-r,dye.lerp(IVORY,.45))
		2: fur(x-2,y,4,4,mark)
		3:
			fur(x-3,y-2,4,4,coat)
			oval(x-3,y-2,2,2,INK)
			oval(x-2,y-2,1,1,coat)
		4: fur(x-2,y,2,3,coat)

# Half-widths from crown to chin. Keep the cheeks low and the fox's ruff flared.
const FACES = [
	[4,7,8,9,9,10,10,10,11,10,11,10,9,8,6,4],
	[4,6,8,9,9,10,10,10,10,10,10,9,9,8,6,4],
	[4,6,7,8,9,9,9,10,10,10,10,10,9,8,7,5],
	[3,5,7,8,9,9,10,11,12,11,12,10,8,6,4,2],
	[4,6,8,9,10,10,11,11,11,11,11,10,10,9,7,5],
	[4,6,7,8,8,9,9,9,9,9,8,8,7,7,6,4]
]

func _eye(x: int,y: int,d: int,blink: bool,base: Color):
	var blush = base.lerp(PINK,.76)
	image.fill_rect(Rect2i(x-1+d,y+3,3,1),blush)
	if blink:
		image.fill_rect(Rect2i(x-1,y,3,1),INK)
		image.set_pixel(x+d*2,y-1,INK)
		return
	if base.get_luminance() < .36: oval(x,y,2,2,base.lerp(IVORY,.5))
	image.fill_rect(Rect2i(x-1,y-2,3,4),INK)
	image.set_pixel(x,y+2,INK)
	image.set_pixel(x+d*2,y-2,INK if species == 3 else base.lerp(INK,.35))
	image.set_pixel(x,y,eye)
	image.set_pixel(x-d,y+1,eye)
	image.set_pixel(x,y+1,eye.lerp(IVORY,.48))
	image.set_pixel(x-1,y-1,Color.WHITE)

func head(x: int,y: int,side: bool,back: bool,blink: bool,twitch: int):
	var base = mark if species == 5 else coat
	var light = base.lerp(IVORY,.46)
	var shade = base.lerp(INK,.31)
	var cream = mark if look.pattern in [1,2,4] else base.lerp(IVORY,.58)
	var spread = 6+look.build+twitch
	var top = y-5+absi(twitch)
	ear(x+(3 if side else spread),top,1,base)
	if not side: ear(x-spread,top,-1,base)
	for i in FACES[species].size():
		var row = y-8+i
		var radius = FACES[species][i]+look.build-1
		var left = x-radius
		var right = x+(mini(radius,9) if side else radius)
		image.fill_rect(Rect2i(left-1,row,right-left+3,1),INK)
		image.fill_rect(Rect2i(left,row,right-left+1,1),shade)
		if i < 15: image.fill_rect(Rect2i(left,row,right-left,1),light if i < 2 else base)
		if i in [2,3,4]: image.fill_rect(Rect2i(left+1,row,3,1),light)
		if not back and species in [0,3] and i >= 9 and i < 15:
			var inset = maxi(0,12-i)
			image.fill_rect(Rect2i(left+1,row,right-left-1,1),cream)
			if inset: image.fill_rect(Rect2i(x+int(side)*5-inset,row,2*inset+1,1),base)
	image.fill_rect(Rect2i(x-4,y-9,9,1),INK)
	image.fill_rect(Rect2i(x-5,y+8,11,1),INK)
	if look.pattern == 2:
		oval(x-4,y-3,4,4,mark)
		oval(x-5,y,3,3,mark)
	if look.pattern == 3 or (species == 0 and look.pattern == 1):
		var stripe = mark if look.pattern == 3 else base.lerp(Color('9e432b'),.50)
		for i in [-3,0,3]: oval(x+i,y-6,1,2 if i == 0 else 1,stripe)
	if side: ear(x-5,top,-1,base)
	elif look.ears == 1:
		for d in [-1,1]: ear(x+d*(spread+1),top,d,base)
	if species == 5:
		for i in [-6,0,6]: fur(x+i,y-6,4,3,coat)
		fur(x-1,y-8,4,3,coat)
	elif species in [1,3]:
		for d in [-1,1]: oval(x+5*d,y-4,1,0,cream)
	elif species == 2:
		oval(x,y-5,2,1,light)
	if back: return
	var nose = x+(8 if side else 0)
	if species == 4:
		fur(nose,y+3,4,3,PINK)
		for i in [-2,2]: oval(nose+i,y+3,0,1,Color('933f51'))
	else:
		var length = [2,4,2,5,0,3][species]
		if side:
			oval(nose,y+3,length+1,3,INK)
			oval(nose,y+3,length,2,cream)
			nose += length
		else:
			for d in [-1,1]: oval(x+2*d,y+3,2,2,cream)
		var tip = Color('bb5862') if species in [0,2] else INK
		image.fill_rect(Rect2i(nose-1,y+2,3,1),tip)
		image.set_pixel(nose,y+3,tip)
		for d in [-1,1]:
			if side and d > 0: continue
			image.set_pixel(nose+d,y+4,INK)
			image.set_pixel(nose+2*d,y+3,INK)
			if species == 0:
				for i in [2,4]:
					var whisker = x+d*(6 if side else 10)
					image.fill_rect(Rect2i(whisker-2,y+i,5,1),shade.lerp(INK,.42))
		if species == 1 and not side:
			oval(x,y+5,1,1,Color('9e4354'))
			image.set_pixel(x,y+5,PINK)
	for d in [-1,1]:
		if side and d < 0: continue
		var gap = 6 if species == 4 else 5
		_eye(x+d*gap,y,d,blink,base)

func frame(direction: int,step: int,action: String) -> Texture2D:
	var key = Vector3i(direction,step,0 if not action else (1 if action == 'walk' else 2))
	if frames.has(key): return frames[key]
	image = Image.create(64,48,false,Image.FORMAT_RGBA8)
	var side = direction == 2
	var back = direction == 1
	var swing = WAVE[step]
	var speed = key.z
	var lift = absi(swing)*speed/2
	var hop = 0
	if species == 2 and speed:
		hop = maxi(0,swing)*speed
		lift = hop
	var y = 34-lift
	var w = (12 if side else 8)+look.build
	var h = 6+look.build
	var x = 30 if side else 32
	var hx = x+11 if side else x
	var hy = y-8-int(step in [2,3])
	var twitch = 0
	var wag = swing
	match species:
		0: # Cat: follow the tail with a glance.
			if not speed: hx += swing
		1: # Dog: faster wag and bouncing ears.
			wag = WAVE[(2*step)%8]*2
			twitch = lift if speed else absi(swing)/2
		2:
			twitch = hop/2 if speed else maxi(0,swing)
		3: # Fox: prick up the ears and scan ahead.
			if not speed:
				hy -= maxi(0,swing)
				twitch = mini(0,swing)
		4: # Pig: nose along the ground.
			hy += 2 + absi(swing)*(1 if speed else 3)
			hx += swing/2
		5: # Sheep: graze, then lift the head.
			if not speed:
				hy += [0,3,7,10,10,9,6,2][step]
				hx += swing/2
	if not back: tail(x-w+2,y,wag)
	if back: head(hx,hy,side,true,false,twitch)
	for i in 4:
		var d = 1 if i%2 else -1
		var paired = speed == 2 or species == 2
		var opposite = i%2 == 0 if paired else i in [1,2]
		var phase = (step+(4 if opposite else 0))%8
		var px = x+d*(w-5 if side else (4 if i<2 else 6))
		if side: px += WAVE[phase]*speed + (2 if i<2 else -1)
		var py = 45-int(i<2)*2-maxi(0,WAVE[(phase+2)%8])*speed-lift/2
		if species == 2: py = 45-int(i<2)*2-hop*2
		var leg = mark if species == 5 else coat
		if i<2: leg = leg.lerp(INK,.42)
		image.fill_rect(Rect2i(px-2,y,5,py-y+1),INK)
		image.fill_rect(Rect2i(px-1,y,3,py-y),leg)
		oval(px,py,2,1,INK)
		var paw = mark if look.pattern == 1 else leg
		if species in [4,5]: paw = leg.lerp(INK,.65)
		oval(px,py-1,1,1,paw)
		image.fill_rect(Rect2i(px-1,py-1,2,1),paw.lerp(IVORY,.32))
	torso(x,y,w,h)
	match look.pattern:
		1:
			if side and species == 0:
				for i in [-6,-2,2]: oval(x+i,y-h+2,1,2,coat.lerp(INK,.28))
		2: oval(x-4,y-2,4,4,mark)
		3:
			for i in [-5,0,5]: oval(x+i,y-3,1,3,mark)
		4: oval(hx,y,6,6,mark)
	if look.accessory:
		var dye = Color('3879ac') if look.accessory == 2 else Color('c73339')
		oval(hx,y+1,8,3,INK)
		oval(hx,y+1,7,2,dye.lerp(INK,.42))
		oval(hx,y+1,6,1,dye)
		image.fill_rect(Rect2i(hx-4,y+1,3,1),dye.lerp(IVORY,.4))
		if look.accessory == 2: oval(hx,y+3,3,3,dye)
		if look.accessory == 3: fur(hx,y+4,2,2,Color('ffc957'))
	if back: tail(x+4,y+1,wag)
	else: head(hx,hy,side,false,not speed and step == 6,twitch)
	if key == Vector3i.ZERO: resting_height = image.get_used_rect().size.y
	frames[key] = ImageTexture.create_from_image(image)
	image = null
	return frames[key]
