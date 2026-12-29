extends RefCounted

# Coordinates run from the crown down to the tips of the roots.
const BARK := [Color('342e34'), Color('513c38'), Color('755045'), Color('a47050'), Color('cca16e')]
const CHERRY := [Color('573e57'), Color('824f68'), Color('ab687b'), Color('d98992'), Color('f2a9a5'), Color('ffcac0'), Color('ffe1cd'), Color('fff4dd')]
const LEAF := [Color('193438'), Color('254b43'), Color('36654d'), Color('528351'), Color('7ba253'), Color('a4c25f'), Color('ccdb81'), Color('f3e9a6')]
# x, y, horizontal and vertical reach, light level. Back boughs first.
const BACK := [
	[31,56,20,11,1], [78,54,21,12,1], [54,45,29,16,1],
	[20,68,12,7,2], [92,65,11,8,2], [62,62,15,9,1],
]
const FRONT := [
	[79,32,18,14,3], [32,34,19,14,3], [55,23,21,14,4],
	[87,49,16,11,3], [72,44,14,10,4], [23,51,15,10,4],
	[39,49,16,11,3], [57,36,18,12,4], [80,59,12,8,3],
	[31,62,10,7,3], [53,56,13,9,3],
]

var image: Image
var rng := RandomNumberGenerator.new()
var shades: Array
var blossom: bool

func paint(pink: bool, seed_value: int) -> Texture2D:
	rng.seed = seed_value
	blossom = pink
	shades = CHERRY if pink else LEAF
	image = Image.create(112,120,false,Image.FORMAT_RGBA8)
	_crown(BACK)
	# Crooked, tapering limbs leave windows of sky between the lower sprays.
	_limb(56,113,53,92,6,5)
	_limb(53,92,60,73,5,4)
	_limb(60,73,53,43,4,2)
	_limb(53,91,35,76,4,2)
	_limb(35,76,13,63,2,1)
	_limb(36,76,31,52,2,1)
	_limb(31,69,22,56,1,1)
	_limb(56,83,80,74,4,2)
	_limb(80,74,96,55,2,1)
	_limb(76,75,78,47,2,1)
	_limb(58,72,74,37,3,1)
	_limb(55,70,40,42,2,1)
	for root in [-17,-9,4,14]:
		_limb(56,105,56+root,119-absi(root)/4,5,1)
	for i in 18:
		var p := Vector2i(rng.randi_range(46,65),rng.randi_range(112,117))
		image.fill_rect(Rect2i(p,Vector2i(3,2)),LEAF[rng.randi_range(1,4)])
	_crown(FRONT)
	image.fix_alpha_edges()
	image.generate_mipmaps()
	return ImageTexture.create_from_image(image)

func _limb(x: int,y: int,end_x: int,end_y: int,start: int,tip: int):
	var steps := maxi(absi(x-end_x),absi(y-end_y))
	for i in steps+1:
		var t := float(i)/steps
		var p := Vector2i(Vector2(x,y).lerp(Vector2(end_x,end_y),t).round())
		var r := roundi(lerpf(start,tip,t))
		image.fill_rect(Rect2i(p.x-r,p.y-r,2*r+1,2*r+1),BARK[0])
		image.fill_rect(Rect2i(p.x-r+1,p.y-r+1,2*r-1,2*r-1),BARK[1])
		image.fill_rect(Rect2i(p.x-r+1,p.y-r+1,r,r*2-1),BARK[2])
		if r>1:
			# Broken ridges follow the limb, in shade immediately beneath the crown.
			var ridge := p.x-r+1
			var top := p.y-r+1
			image.fill_rect(Rect2i(ridge,top,1,r),BARK[4 if p.y>80 and (i+x)%11<4 else 3])
			if r>=4:
				var split := (i/6+x)%3
				image.fill_rect(Rect2i(ridge+2+split,top,1,r),BARK[1])
				image.fill_rect(Rect2i(p.x+r-2,top,1,r),BARK[0 if split==1 else 2])
				if p.y>101 and split!=1:
					image.fill_rect(Rect2i(ridge,top,2,r),LEAF[2+split])

func _crown(boughs: Array):
	for b in boughs:
		var center := Vector2i(b[0]+rng.randi_range(-2,2),b[1]+rng.randi_range(-2,2))
		var rx: int = b[2]
		var ry: int = b[3]
		var light: int = b[4]
		if not blossom and center.y<40:
			center.y -= 2
			rx -= 3
		# Lay in a continuous deep shadow, then scallop its rim with leaf fans.
		for y in range(-ry,ry+1):
			var w := roundi(rx*sqrt(1.0-float(y*y)/(ry*ry)))
			image.fill_rect(Rect2i(center.x-w,center.y+y,w*2+1,1),shades[light-1])
		for row in range(ry,-ry-1,-3):
			var span := roundi(rx*sqrt(1.0-float(row*row)/(ry*ry)))
			for x in range(-span,span+1,4):
				var p := center + Vector2i(x+rng.randi_range(-1,1),row+rng.randi_range(-1,1))
				# Broad planes of shade, with occasional leaves catching the light.
				var tone := light-roundi(1.8*row/ry+1.1*x/rx)-int(rng.randf()<.18)
				# Group neighbouring fans into lit shelves rather than uniform stippling.
				var shelf := hash(Vector2i(p.x/9,p.y/6))%5
				_fan(p,clampi(tone-int(shelf==0)+int(shelf==4),0,5))

func _fan(p: Vector2i, tone: int):
	var r := rng.randi_range(2,4)
	image.fill_rect(Rect2i(p.x-r,p.y-1,2*r+1,3),shades[tone])
	image.fill_rect(Rect2i(p.x-r+1,p.y-2,2*r,5),shades[tone])
	var shade: Color = shades[maxi(0,tone-1)]
	var fleck := (p.x*7+p.y*3)%5
	image.fill_rect(Rect2i(p.x+1,p.y+1,r,2),shade)
	image.fill_rect(Rect2i(p.x-r,p.y-2,r+1,2),shades[tone+1])
	if blossom:
		var petal: Color = shades[tone+1+int(fleck<2)]
		image.fill_rect(Rect2i(p.x-1,p.y-3,2,4),petal)
		image.fill_rect(Rect2i(p.x-2,p.y-2,4,2),petal)
		image.set_pixelv(p+Vector2i.UP,shades[tone])
		image.set_pixelv(p+Vector2i(-1,-2),shades[tone+2])
		if tone>=4 and fleck<2: image.set_pixelv(p+Vector2i.RIGHT,Color('ffd681'))
	else:
		image.fill_rect(Rect2i(p.x+1,p.y-2,3,2),shades[tone+1])
		image.fill_rect(Rect2i(p.x-1,p.y-1,1,2),shade)
		image.set_pixelv(p+Vector2i(-2,0),shades[tone+1])
		if rng.randf()<.36:
			image.fill_rect(Rect2i(p.x-2,p.y-3,2,2),shades[tone+2])
			image.set_pixelv(p+Vector2i(2,1),shades[tone+1])
		elif fleck==3:
			image.fill_rect(Rect2i(p.x+1,p.y-2,2,1),shades[tone+2])
