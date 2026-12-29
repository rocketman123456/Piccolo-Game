extends RefCounted

# Reuse the village animals' palette, stepped contours, and eight-beat gait.
const Animals = preload('res://animals.gd')
const FAMILY = {'猫':0,'狗':1,'兔子':2,'狐狸':3,'猪':4,'羊':5,'狸猫':1,'野猪':4,'猴子':1,'松鼠':3}
const COAT = {'牛':'f9edd2','山羊':'ded1af','马':'ab6041','鹿':'bf7040','鸡':'fff2d3','鸭':'dac7a3','乌鸦':'554f69','麻雀':'b48462','猫头鹰':'936544','青蛙':'79b65a'}
const SIZE = {'牛':1.28,'马':1.55,'山羊':.92,'鹿':1.42,'鸡':.51,'鸭':.49,'麻雀':.27,'乌鸦':.42,'猫头鹰':.56,'青蛙':.23,'松鼠':.32,'猴子':.66,'野猪':.8,'狸猫':.49}
const BUG = {'蜜蜂':'efaa28','蝴蝶':'ea81a0','蜻蜓':'e65843','蝉':'877051','萤火虫':'ecff85','蚯蚓':'ec9272','独角仙':'724634','瓢虫':'f03e38','蟋蟀':'a58446','灵火':'76ffff'}
const INK = Animals.INK
const CREAM = Animals.IVORY
var kind: String
var artist
var coat: Color
var patch: Color
var frames := {}
var px: float
var pattern: int

func _init(species: String, gene: int, marks: int, spirit: bool):
	kind = species
	pattern = marks
	var id = FAMILY.get(kind,0)
	var recipe = Animals.preset(id)
	match kind:
		'狸猫': recipe.merge({'coat':1,'marking':6,'ears':3,'pattern':2,'build':2},true)
		'松鼠': recipe.merge({'coat':1,'ears':3,'tail':1},true)
		'猴子': recipe.merge({'coat':1,'ears':3,'tail':0,'marking':5},true)
		'野猪': recipe.merge({'coat':1,'ears':0,'tail':4,'marking':6},true)
	if marks: recipe.pattern = marks
	if gene: recipe.coat = [recipe.coat,5,7][gene]
	if spirit: recipe.merge({'coat':2,'marking':7,'eyes':2,'accessory':3},true)
	artist = Animals.new(recipe)
	coat = Color(COAT.get(kind,BUG.get(kind,'fff2da')))
	if gene: coat = coat.lerp(Color('c98b57' if gene == 1 else '7e8296'),.44)
	patch = Color('503e41') if not spirit else Color('4daaa2')
	if spirit and kind not in BUG: coat = Color('e3fff9')
	if kind in BUG: px = .019
	elif kind in SIZE: px = SIZE[kind]/(42 if kind in ['马','鹿','牛','山羊'] else 32)
	else: px = artist.pixel_size()*1.28

func frame(view: int, step: int, state: String) -> Texture2D:
	var speed = 2 if state in ['逃跑','驱赶','追逐','飞行','骑乘'] else int(state in ['散步','跟随','归巢','觅食','游泳','寻花','返巢'])
	if kind in FAMILY:
		return artist.frame(view,6 if state == '睡眠' else step,['','walk','run'][speed])
	if kind in BUG:
		view = 0
		step %= 2
		speed = 0
	var mode = 3 if state == '睡眠' else (4 if state == '进食' else speed)
	var key = Vector3i(view,step,mode)
	if frames.has(key): return frames[key]
	artist.image = Image.create(64,48,false,Image.FORMAT_RGBA8)
	var swing = Animals.WAVE[step]
	var side = view == 2
	var back = view == 1
	var y = 32-absi(swing)*speed+int(mode == 3)*5
	var x = 29 if side else 32
	var hx = x+14 if side else x
	var hy = y-10-int(step in [2,3])+int(mode == 3)*6+int(mode == 4)*(9+swing*2)
	if kind in BUG:
		_insect(step)
	elif kind in ['马','鹿','牛','山羊']:
		if kind in ['鹿','马']: hy -= 4
		if back: _head(hx,hy,side,back,mode == 3)
		for n in 4:
			var d = 1 if n%2 == 0 else -1
			var foot = x+d*(10 if side else 5)+int(n<2)*2+int(side)*swing*speed*(1 if n in [0,3] else -1)
			var base = 44-int(n<2)*2-maxi(0,Animals.WAVE[(step+2+n*4)%8])*speed
			artist.image.fill_rect(Rect2i(foot-2,y,5,maxi(1,base-y)),INK)
			artist.image.fill_rect(Rect2i(foot-1,y,3,maxi(1,base-y-1)),coat.darkened(.4 if n<2 else .15))
			artist.oval(foot,base,2,1,patch)
		if side: artist.fur(x-15,y+3+swing,2,7 if kind == '马' else 4,patch)
		artist.fur(x,y-1,14 if side else 10,8,coat)
		if kind == '牛' or pattern:
			artist.oval(x-4,y-4,4,4,patch)
			artist.oval(x+4,y,3,2,patch)
		if kind == '鹿':
			for j in 4: artist.oval(x-7+j*3,y-5+2*(j%2),1,1,CREAM)
		if back: artist.fur(x,y+swing,2,6,patch)
		else:
			artist.fur(hx-3*int(side),hy+5,5,7,coat)
			_head(hx,hy,side,back,mode == 3)
	elif kind == '青蛙':
		var lift = maxi(0,swing)*speed*2
		for d in [-1,1]: artist.fur(32+9*d,42-lift,4,3,coat)
		artist.fur(32,37-lift,10,7,coat)
		for d in [-1,1]:
			artist.fur(32+6*d,30-lift,4,4,coat)
			if not back: artist.oval(32+6*d,30-lift,2,2,INK)
	else:
		hx -= int(side)*5
		var gold = Color('f0a43c')
		for d in [-1,1]:
			var foot = x+4*d+int(side)*swing*speed*d
			artist.image.fill_rect(Rect2i(foot,y,2,maxi(1,45-y)),gold)
			artist.oval(foot,45,2,1,gold)
		if side: artist.fur(x-11,y-3,4,5,patch)
		artist.fur(x,y+2,11 if side else 9,8,coat)
		for d in [-1,1]:
			if side and d == 1: continue
			artist.fur(x+(3 if side else 8)*d,y+1+swing*speed,6 if side else 3,4,coat.darkened(.23))
		if kind == '鸡':
			for i in 3: artist.fur(hx-3+i*3,hy-7-i%2,2,3,Color('dd4242'))
		artist.fur(hx,hy,9 if kind == '猫头鹰' else 7,7,Color('397369') if kind == '鸭' else coat)
		if not back:
			for d in [-1,1]:
				if side and d < 0: continue
				if kind == '猫头鹰': artist.oval(hx+4*d,hy,4,4,CREAM)
				_eye(hx+4*d,hy,mode == 3)
			artist.fur(hx+8*int(side),hy+3,5 if kind == '鸭' else 2,1,gold)
	frames[key] = ImageTexture.create_from_image(artist.image)
	artist.image = null
	return frames[key]

func _head(x: int,y: int,side: bool,back: bool,sleeping: bool):
	for d in [-1,1]:
		artist.fur(x+8*d,y-5,3,2,coat)
		if kind == '马': continue
		var length = 9 if kind == '鹿' else 5
		for n in length:
			artist.oval(x+(5+n/3)*d,y-5-n,1,1,patch)
			if n in [4,6] and kind == '鹿': artist.oval(x+(8+n/3)*d,y-5-n,2,0,patch)
	if kind == '马': artist.fur(x-5*int(side),y-1,5,10,patch)
	artist.fur(x,y,8,7,coat)
	if back: return
	if kind == '山羊': artist.fur(x+4*int(side),y+7,2,4,CREAM)
	var nose = x+6*int(side)
	artist.fur(nose,y+4,5,3,Color('efaa99') if kind == '牛' else coat.darkened(.27))
	for d in [-1,1]:
		artist.oval(nose+2*d,y+4,0,1,INK)
		if not side or d == 1: _eye(x+4*d,y-1,sleeping)

func _eye(x: int,y: int,closed: bool):
	artist.oval(x,y,1,0 if closed else 2,INK)
	if not closed: artist.image.set_pixel(x,y-1,Color.WHITE)

func _insect(step: int):
	if kind == '蚯蚓':
		for n in 10: artist.oval(27+n,43+(n+step*2)%5/2,1,1,coat)
		return
	if kind in ['灵火','萤火虫']:
		for n in range(8,2,-1): artist.oval(32,39,n,n,Color(coat,.4-n*.04))
		artist.oval(32,39,2+step,2+step,coat)
		artist.oval(32,38,1,1,Color.WHITE)
		return
	for d in [-1,1]:
		if kind in ['蝴蝶','蜜蜂','蝉','蜻蜓']:
			var radius = 8 if kind in ['蝴蝶','蜻蜓'] else 5
			artist.fur(32+d*(radius-step*3),38-step*4,radius-step*3,5 if kind == '蝴蝶' else 2,coat if kind == '蝴蝶' else Color('bce5eb'))
		else: artist.oval(32+4*d,43-step,2,1,INK)
	artist.fur(32,40,1 if kind == '蜻蜓' else 3,4,coat)
	artist.oval(32,35,2,2,INK)
	if kind == '蜜蜂': artist.oval(32,40,3,1,INK)
	if kind == '独角仙': artist.oval(32,32,1,4,INK)
	if kind == '瓢虫':
		for d in [-1,1]: artist.oval(32+2*d,40,1,1,INK)
