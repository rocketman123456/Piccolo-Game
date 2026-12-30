extends RefCounted

# Coordinates are integer texels, measured from the top left. The sole is row 46.
const INK = Color('302538')
const IVORY = Color('fff2cb')
const COOL = Color('514362')
const ROSE = Color('d77c70')
const WAVE = [0,1,2,1,0,-1,-2,-1]
var image: Image
var frames := {}

func begin():
	image = Image.create(64,48,false,Image.FORMAT_RGBA8)

func finish(key: Vector3i) -> Texture2D:
	var texture = ImageTexture.create_from_image(image)
	frames[key] = texture
	image = null
	return texture

func light(c: Color) -> Color:
	return c.lerp(IVORY,.44)

func shade(c: Color) -> Color:
	return c.lerp(COOL,.34).lerp(INK,.11)

func edge(c: Color) -> Color:
	return c.lerp(INK,.68)

func bar(x: int,y: int,w: int,c: Color,h := 1):
	image.fill_rect(Rect2i(x,y,w,h),c)

func stroke(x: int,y: int,u: int,v: int,c: Color,w := 1):
	var n = maxi(absi(u-x),absi(v-y))
	if not n:
		bar(x-w/2,y-w/2,w,c,w)
		return
	for i in n+1:
		var t = float(i)/n
		bar(x+roundi((u-x)*t)-w/2,y+roundi((v-y)*t)-w/2,w,c,w)

# Two independent edges allow a sloping forehead, tuck-up or trailing wing.
# Draw the rim outside the profile, keeping vertical steps joined at corners.
func form(x: int,y: int,left: Array,c: Color,right: Array = [],grow := 0):
	if right.is_empty(): right = left
	var dark = shade(c)
	var sun = light(c)
	var rim = edge(c)
	var last = left.size()-1
	for i in left.size():
		var l = x-maxi(0,left[i]+grow)
		var w = x+maxi(0,right[i]+grow)-l+1
		bar(l-1,y+i-1,w+2,rim,2)
		if i>=last/2: bar(l-1,y+i+1,w+2,INK)
	for i in left.size():
		var l = x-maxi(0,left[i]+grow)
		var w = x+maxi(0,right[i]+grow)-l+1
		bar(l,y+i,w,dark)
		if i >= last-1: continue
		var lit = w-mini(w-1,1+int(i>last/2)+int(i>=last-3))
		bar(l,y+i,lit,sun if i == 0 else c)
		if i in [1,2,3] and lit >= 4: bar(l+1,y+i,mini(lit-1,5-i),sun)

func stamp(x: int,y: int,rows: Array,c: Color,accent: Color,d := 1):
	var dyes = {'#':INK,'r':edge(c),'s':shade(c),'c':c,'l':light(c),'a':accent,'b':shade(accent),'w':IVORY,'p':ROSE}
	for i in rows.size():
		var row: String = rows[i]
		for j in row.length():
			if row[j] != ' ': bar(x+d*j,y+i,1,dyes[row[j]])

func eye_at(x: int,y: int,closed: bool,iris: Color,d := 1):
	if closed:
		bar(x-1,y,3,INK)
		bar(x+d*2,y-1,1,INK)
		return
	bar(x-1,y-2,3,INK,4)
	bar(x,y+2,1,INK)
	bar(x-d,y,1,iris)
	bar(x,y+1,1,light(iris))
	bar(x-1,y-1,1,IVORY)

# Knee and hock move separately from the planted toe. Far limbs recede.
func limb(x: int,y: int,foot: int,sole: int,bend: int,base: Color,toe: Color,far: bool,hoof: bool,profile: bool):
	var knee = (x+foot)/2+bend
	var joint = (y+sole)/2
	var c = shade(base) if far else base
	var paw = shade(toe) if far else toe
	stroke(x,y,knee,joint,edge(c),5)
	stroke(knee,joint,foot,sole-2,INK,4)
	stroke(x,y,knee,joint,c,3)
	stroke(knee,joint,foot,sole-2,shade(c) if far else c,2)
	if not far: bar(knee-1,joint-1,1,light(c),2)
	var end = foot+int(profile)
	bar(end-3,sole-2,5,INK,3)
	bar(end-2,sole-2,3,paw,2)
	bar(end-2,sole-2,2,light(paw) if not far else paw)
	if hoof: bar(end,sole-1,1,INK)
	elif profile: bar(end+1,sole-1,1,paw)
