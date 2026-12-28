extends RefCounted

# Coordinates run from the crown down to the tips of the roots.
const BARK := [Color('342637'), Color('503044'), Color('764145'), Color('a35f48'), Color('ce8857')]
const CHERRY := [Color('62324f'), Color('903e61'), Color('b95271'), Color('da6a81'), Color('f58c97'), Color('ffadb2'), Color('ffd1c1'), Color('fff1d9')]
const LEAF := [Color('1b3540'), Color('214b49'), Color('2e6251'), Color('417c50'), Color('62974a'), Color('8bb94d'), Color('b5d464'), Color('e3e986')]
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
			image.fill_rect(Rect2i(p.x-r+1,p.y-r+1,1,r),BARK[4 if i%9<3 else 3])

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
				var tone := light-roundi(1.6*row/ry+.8*x/rx)+rng.randi_range(-1,0)
				_fan(p,clampi(tone,0,5))

func _fan(p: Vector2i, tone: int):
	var r := rng.randi_range(2,4)
	image.fill_rect(Rect2i(p.x-r,p.y-1,2*r+1,3),shades[tone])
	image.fill_rect(Rect2i(p.x-r+1,p.y-2,2*r,5),shades[tone])
	image.fill_rect(Rect2i(p.x-r,p.y-2,r+1,2),shades[tone+1])
	if blossom:
		image.fill_rect(Rect2i(p.x-1,p.y-3,2,4),shades[tone+2])
		image.fill_rect(Rect2i(p.x-2,p.y-2,4,2),shades[tone+2])
		image.set_pixelv(p+Vector2i.UP,shades[tone])
		if tone>=4: image.set_pixelv(p+Vector2i.RIGHT,Color('ffd681'))
	else:
		image.fill_rect(Rect2i(p.x+1,p.y-2,3,2),shades[tone+1])
		image.fill_rect(Rect2i(p.x-2,p.y-3,2,2),shades[tone+2])
		image.set_pixelv(p+Vector2i(2,1),shades[tone+1])
