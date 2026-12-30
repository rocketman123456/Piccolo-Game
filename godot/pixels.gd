extends RefCounted

const Looks = preload('res://looks.gd')

# One palette and texture cache per recipe. Tool metal and leather stay independent
# of the cloth dyes. Uppercase stitches generally face the sun, lowercase the shade.
const PIXEL_SIZE = .039
const STANDING_HEIGHT = 44 * PIXEL_SIZE
const INK = Color('241e32')
const IVORY = Color('fff6d9')
const DYES = {
	'#': INK, 'w': IVORY, 'v': Color('bebbc1'), 'g': Color('ffc760'),
	'o': Color('754536'), 'O': Color('b87848'), 'I': Color('7992ab'),
	'B': Color('492f2e'), 'y': Color('e0af68'), 'V': Color('a8a099'),
	'a': Color('224966'), 'n': Color('383556'), 't': Color('248480'),
	'T': Color('61d2bd'), 'G': Color('91ca53'), 'L': Color('467b45'), 'u': Color('99edff')
}
var look: Dictionary
var _frames := {}
var _sheet: Image
var _dyes := DYES.duplicate()

func _init(recipe: Dictionary):
	look = recipe.duplicate()
	var hair := Looks.color(look,'hair')
	var skin := Looks.color(look,'skinTone')
	var eyes := Looks.color(look,'eyeColor')
	_dyes.merge({
		'd': hair.lerp(INK,0.78), 'b': hair.lerp(Color('302337'),0.48), 'h': hair,
		'l': hair.lerp(Color('f2b573'),0.30), 'H': hair.lerp(IVORY,0.57),
		'J': Looks.color(look,'coat').lerp(INK,0.68),
		'K': Looks.color(look,'pants').lerp(INK,0.66), 'Y': Color('ffe099'),
		'q': skin.lerp(Color('44232f'),0.79), 'z': skin.lerp(Color('ce6654'),0.25),
		's': skin.lerp(Color('833e38'),0.39), 'f': skin, 'F': skin.lerp(IVORY,0.19),
		'p': skin.lerp(Color('c9594f'),0.43), 'm': skin.lerp(Color('501e28'),0.78),
		'e': eyes, 'E': eyes.lerp(IVORY,0.23), 'W': skin.lerp(IVORY,0.75)
	})
	_ramp('coat','j','c','C')
	_ramp('pants','k','i','P')
	_ramp('accent','r','R','A')

func _ramp(field: String, shade: String, dye: String, light: String):
	var base := Looks.color(look,field)
	_dyes[shade] = base.lerp(INK,0.44)
	_dyes[dye] = base
	_dyes[light] = base.lerp(IVORY,0.38)

func frame(direction: int, step: int, action: String) -> Texture2D:
	if not _frames.has(action): _frames[action] = {}
	var variants: Dictionary = _frames[action]
	var key := Vector2i(direction,step)
	if not variants.has(key):
		variants[key] = ImageTexture.create_from_image(paint(direction,step,action))
	return variants[key]

func _stamp(x: int, y: int, rows: Array):
	for i in rows.size(): _stamp_row(x,y+i,rows[i])

func _stamp_row(x: int, y: int, row: String):
	for j in row.length():
		var k := row[j]
		if k != ' ': _sheet.set_pixel(x+j,y,_dyes[k])

func _box(x: int, y: int, width: int, height: int, k: String):
	_sheet.fill_rect(Rect2i(x,y,width,height),_dyes[k])

func _stroke(a: Vector2i, b: Vector2i, width: int, k: String):
	var span := maxi(1,maxi(absi(b.x-a.x),absi(b.y-a.y)))
	var radius := width >> 1
	for i in span+1:
		var point := Vector2(a).lerp(Vector2(b),float(i)/span).round()
		_box(int(point.x)-radius,int(point.y)-radius,width,width,k)

# The cap carries the key light. A different edge meets each of the three views.
const CAPS = [
	['         dd  d','     ddddlhddh#','   ddlHllhhhlhb#','  dHllhhhhlhhbb#',' dhllhhlhhbbhhhb#','dhlhhlHlhhhbhhbb#','dlhhlhhbbhhbhbbb#'],
	['     dddd  dd','   ddlHllddhhd','  dHllhhhbdhlhd',' dlhhhlhbbdhllh#','dlhlHlhhbdbhhlhb#','dhllhhbbddbhhhbb#','dhhhbbbd  dbbhbb#'],
	['      ddddd','    ddlHllhdd','  ddlHllhhhhlh#',' dhlhlhhhhhhhbb#',' dlhlhhhlhhhhhbd','dhlHHllllhhlhhbb#','dllhhlhhlhhhbhbb#'],
	['      ddddd','   dddllHllhd','  dhlHllhhhllhd',' dhllhhhlhhhhhb#',' dlhlhhlhhhbbbb#','dhHlllhhhbbhhhbb#','dhhllhhbbhhhhhbd#'],
	['   ddd  dddd','  dlHhddllhhdd',' dhllhlHhhblhh#','dlhbbhllhhlhbbhd','dhlhlhbbbhhhhblh#',' dlHlhhhlHhbbhhb#','dlhhbbhlhhbhhbbd'],
	['     dddddd','   ddlHllhhd d','  dlHllhhhhhdh#',' dhllhhhhhlhhhb#',' dlhlhhhhhhhbhb#','dhlHHllhlHllhbbb#','dlhlhhhlhhhlhbhb#']
]
const FRINGE = [
	['dhhbhhblhhbhbbhb#','dbbhlhbbhbbdbbh#',' #bhbdsbbds sdb#',' dbbd  dd    db#','  db   d     bd','  d          d'],
	['dlhhbbd   sdbbhb#','dhhbbd      dbbb#','dbbd         dbb#',' db           bd','  d           d'],
	['dhhhlhhbhhbbhhbb#','dhhbhhbbhhbdhbhb#','dhhbbbdshbd dbhb#','dhhbd  sbd  dbhb#','dlhb    d   dbhb#','dhhb         bhb#','dbhb         bhb#','dbhbd       dbbb#','dbbbd       dbbd#',' dbbd        dbd','  dbd         d','   d'],
	['dhhlhbbhhbdbhhb#','dbhhbbhbd  dbbb#',' dbbhhbd    dbb#',' dbhb        bb#',' dbbd        db#',' dbd          d','  d'],
	['dbhlhbbhbbhhbhbb#',' dbbbd bhbdbbbb#','dbbd   dd    dbb#',' #bd          bd','  db          d','   d'],
	['dhhhbhhhbhhhbhhb#','dlhbbbhbbbbbhhhb#','dhhbdsddsdssdbhb#','dhhb         bhb#','dhhb         bhb#','dhbb         bhb#','dhbb         bbh#','dbbb         bbh#','dbbd         dbb#',' dbd         dbd','  d           d']
]
const TEMPLE = [
	['dhhbbhlhhbhhhhhhb#','dbbhhbhhbbbdhhbhb#',' dhbbbhlbbs dbbdb#','dbbhbbhbbd   db d',' dbbd bhbd    d','dbbb  dbd',' dbbd  d','  dbbd','  #dbbd','    d d'],
	['dhhbhhlhhbd dbhb#','dbhlhlhhbd   dbh#','dhhlhhbbd     db#',' dbhbbbd       d',' dbbb  d','  dbd','  dbb','   dbd','    d'],
	['dhhhlhhhlhhbbhhb#','dlhhlhbhhlhbdbb#','dhhlhhbhhhbd db#','dhhlhbbhhbb   d','dhhhb  dhbb','dhhbb  dbhb','dhhbbd dbhb','dhbbbd dbbb','dhbbbd  dbb','dbbbbd  dbd','dbbbbd   d'],
	['dhhhbbhhbbhhbhhb#','dbbhhlhbbdbhhbhb#',' dbhhbbd   dbbhb#',' dbbbd      dbb#','  dbd   b    db#','  db   db     d','   bd   d','   dd'],
	['dhhblhhbhblhhbhb#',' dbhhbbhlhbbhbb#','dhhbbhbbbd  dbhb#','dbbbbhbbd    dbd',' dbbd  db     d','dbbb   db',' dbbd   d',' dbbd','  dd'],
	['dhhlhhhhlhhbhhhb#','dlhhlhbhhhbbbbbb#','dhhlhhbhhhbdssdd','dhhhbhbhhhb','dhhhbhbhhhb','dhhhbhbhhhb','dhhbbhbhhbb','dhbbbhbhbbb','dbbbbbbbbbd','dbbbbbbbbd',' dddddddd']
]
const NAPES = [
	['dhhbhhlhhbbhhbhb#','dbhhlhhhbhhbhbbb#','dhhbbhbhhhbbhbbd#',' dbbhhbhbbbhbbbd','dbbhbbbbbhbbbdb#',' dbbbdbbbdbbbbd','  dbdbbbdbbdbd','  d dbdddbd d','     d  d'],
	['dhhlhbhhhbhhlhbb#','dhhhbhhhbbhhbhbb#','dbhhbhhhbbhhbbbd#',' dbbhhhbhbbbdbb#',' dbbbbhbbbbbdbd#','  dbbbbbbbdbbd#','   ddbbbbbbdd','     dddddd'],
	['dhhhhlhbhhhhlhbb#','dhhlhbhhbhhhbhbb#','dhhlhhhbbhhbbhhb#','dhlhhhbbhhbbbhhb#','dhhlhbhhhhbhbhhb#','dhhhbbhhbhhhbhbb#','dhhhbbbhhhbbbhbb#','dhhbbhbhhhbbbhbb#','dhhbhhbhhbbbhhbb#','dhbbhhbhbbbhhbbbd','dhbbhbbhbbbhhbbbd','dbbhbbbhbbbhbbbd#','dbbhbbbhbbbhbbbd#','dbbbdbbbbdbbbbdd',' dbbdbbbbdbbbdd',' dbd dbbddbbd d','  d   dbd dd','       d'],
	['dhhhbbhhbbhhbhbb#','dbhhhhbbdbbhhhbb#',' dbhhbbdddbbhbb#',' dbbbbdrrrdbbbb#','  dbbbrAgRrbbb#','   dbbbrrrbbbd','    ddbbbbbdd','      ddddd'],
	['dhhbbhhlhhbbhbhb#',' dbhhlhbbhhblhh#','dhbbhhbbhbhhhbbd#','dbhhbbhhbbbhhbb#',' dbbbhbbbdbhbbb#','  dbbbdbbbdbbd#','   ddbbbdbbbdd','     dd d dd'],
	['dhhlhbhhhbhhhbhb#','dhhlhhhbhhhbhhhb#','dhhhhhhbbhhbhhhb#','dhhlhbhbbhhbhhbb#','dhhhhbhbhhbbbhbb#','dhbhhbhbhhbbhhbb#','dbbhbbbbhhbbbbbb#','dbbbbbbbbbbbbbb#',' dbbbbbbbbbbbbd','  dddddddddddd']
]
const PONY = ['    dddd','  ddlHhhdd',' dlHlhhbbbd',' dhhbbdRAgR','dhhbbd rRr','dlhbbd','dhhbbd','dhhbbbd',' dbhhbbd','  dbhhbbd','   dbhbbd','   dhbbbd','  dbbbbd',' ddbbbd','   ddd']

func _locks(x: int,y: int,direction: int,sway: int,running := false):
	if look.cut == 3:
		var offset := -9 if direction == 2 else (-1 if direction == 1 else -5)
		for i in PONY.size():
			var drift := (sway - (5 if running and direction == 2 else 0))*i/14
			_stamp_row(x+offset+drift,y+i+(6 if direction == 1 else 2),PONY[i])
	elif look.cut == 2 or look.cut == 5:
		var locks: Array = NAPES[look.cut]
		for i in locks.size():
			var row: String = locks[i]
			if direction == 2: row = row.left(7)
			_stamp_row(x+(sway if i>9 else 0),y+7+i,row)

func _eye(x: int,y: int,closed: bool,right := false):
	if closed:
		_stamp_row(x-1,y+1,'d##' if right else '##d')
	else:
		_stamp(x,y,['##','#e','eE'] if right else ['##','e#','Ee'])
	if look.expression == 2: _stamp_row(x,y-1,'sd' if right else 'ds')

func _face(x: int,y: int,profile: bool,closed: bool):
	if profile:
		_stamp(x+4,y+6,['dssssssssssq','dsszzzffzffq','dssfffffFFFq','dssfFFFFFFFq','dssffFFFFFFq','dssfFFFFFFFfq','dsssffzffffFq'])
		_stamp(x+5,y+13,[['ssszfffffsq',' qssfffffq','   qsssss#','     qqqq'],['sssffffffFq',' qssfffffsq','  qssssssq','    qqqqq'],['sssffffffFq',' ssfffffffq',' qsssssssq','  qqqqqqq']][look.face])
		_stamp(x+4,y+10,[' qss','qffz','qzsf',' qs'])
		_eye(x+12,y+10,closed)
		_stamp_row(x+10,y+13,'pz')
		_stamp_row(x+14,y+14,'ms' if look.expression == 1 else 's')
	else:
		_stamp(x+1,y+6,[' qsssssssssssq',' qsssszzzzsssq',' qzfFFFFFFFfsq',' qsFFFFFFFFfsq','qsfFFFFFFFFffsq','zffFFFFFFFFffsz','qsfffffFfffffsq',' qszpffFffpzsq'])
		_stamp(x+2,y+14,[['  qsfffffsq','   qszffsq','     qqq'],[' qszffffffsq','  qsszffssq','    qqqqq'],[' qsfffffffsq',' qsszzfzsssq','  qqqqqqqqq']][look.face])
		_stamp_row(x+7,y+14,[' s','smz','sms'][look.expression])

func _head(p: Vector2i,direction: int,bent: bool,sway: int):
	var x := p.x-8
	var y := p.y
	var profile := direction == 2
	if direction != 1: _face(x,y,profile,bent)
	_stamp(x,y,CAPS[look.cut])
	if direction == 1:
		if look.cut not in [2,5]: _stamp(x,y+7,NAPES[look.cut])
		_locks(x,y,direction,sway)
	else:
		_stamp(x,y+7,TEMPLE[look.cut] if profile else FRINGE[look.cut])
		if not profile:
			_eye(x+5,y+10,bent)
			_eye(x+10,y+10,bent,true)
	match look.extras:
		2: _stamp(x+(4 if profile else 1),y+5,[' Rr R','AWgAR',' rYR',' ARr'])
		3:
			if profile: _stamp(x+6,y+9,['     BBBBB','oOOoBy   B','     B   o','     o   o','      OOO'])
			elif direction == 0: _stamp(x+3,y+9,['BBBBB BBBBB','y   BOB   o','B   B B   B','o   o o   o',' OOO   OOO'])
		4:
			_stamp(x,y+5,['rRAAAARRRRRRRRrr#','rRRRRRrrrrrrrrrr#'])
			if direction != 0: _stamp(x+(-3 if profile else 5),y+5,['   ARr',' rRYR','rRr Rr','Rr  rr','r   r'])

# Short school blazer, carpenter's apron, cable knit and wrap jacket.
const FRONTS = [
	['CvwqssqwvC','cCvwsswvCj','ccCvwRvCcj','CccjRArccj','cCccrRrjcj','cCccjRjccj','ccccjrcvcj','ccCccYjccj','cCcccjcccj','cjcjcgjcjj','jcccjjccjj','jjjjjjjjjJ'],
	['CcwqssqwCc','ACcvwwvcAR','ARcjvvjcAr','ARccjjccAr','YriiiiiiYr','iPPPPPPiik','iijjjjjjii','iiccccjiii','iiPiiykiik','iiiiiikiik','kPiiiiiiik','kkkkiikkkk'],
	['CRrqssqrRc','rRRAAAARRr','RAAARRRrrr','rrRRrrrRAr','cCccccjRAr','CcCccCjRRr','cRccRRjRrr','RARRAARggy','cRccRRccRj','CcCccCcccj','ccjcjccjcj','jcjcjcjcjj'],
	['Cvwqssqwvc','cCvwsswvCj','ccCvwvwCcj','CccCvwCccj','cCccwvCcjj','cccwvCccjj','ccwvCccjcj','rRRRRRRRrr','RAAyYgAARr','rrRRrrRrrr','jccCjccjcj','jcCjjcccjj']
]
const BACKS = [
	['CvvvvvvvvC','cCwwwwwwCj','ccRvvvvRcj','ccjRRRRjcj','cCccjjcccj','ccCccjcccj','cCcccjcccj','cCcccjcccj','ccjccjccjj','ccjccjccjj','jjjjjjjjjJ','JjjjjJjjjJ'],
	['Cvvvvvvvvc','CARccccARj','cCARccARcj','ccCARARccj','cCccYgcccj','ccARjrRccj','cARccjrRcj','ARcccjcrRj','iPPPPPPPii','iiikkkiiii','jcccjjccjj','jjjjjjjjJJ'],
	['cRRRrrRRRc','rRAAAAARRr','rRRRRRRrrr','RArRrrrjjj','RArccCcccj','RrrCcccCcj','gyccRRccRj','RARRAARRAr','cRccRRccRj','cCcCccCccj','cjcjcjcjcj','jcjcjcjcjj'],
	['Cvvvvvvvvc','ccCwwwwCcj','cccCvvCccj','cCccjjcccj','ccCccjcccj','cRRrccrRRj','cAARRRRAAc','rRARgyRARr','rRRRrrRRRr','rrrRrrRrrr','cCcccjccjj','jcjccjccjj']
]
const SIDES = [
	['vwwwvw','ccCcvw','ccccvR','cccccA','cCccjr','cCcccR','ccccjr','ccccjc','ccjcjc','jjccjc','ccjjjj','jjjjjJ'],
	['vwwwwv','cCcARc','cccARc','cccARc','cccAYi','cCcjPi','ccccii','cccjii','iiiPii','kkkiik','cccjii','jjjjkk'],
	['RRRAAr','AARRRR','RRRrrr','rjcjRA','ccccRr','ccCjRr','ccRcRr','RARRgy','ccRccj','cCcccj','ccjcjc','jcjcjj'],
	['vwwwwv','ccccvw','cccccw','cccccC','cCcccC','cccccC','ccccCj','RRRRRr','AAAAAr','rrrrrr','ccccCj','jjccjj']
]

func _coat(p: Vector2i,direction: int,build: int):
	var profile := direction == 2
	var half := (5 if profile else 7)+build
	var x := p.x-half
	var y := p.y
	for i in 14:
		var inset := 2 if i == 0 else int(i == 1 or (i in [8,9] and look.outfit != 2))
		var width := 2*(half-inset)
		_box(x+inset,y+i,width,1,'#')
		_box(x+inset+1,y+i,width-2,1,'J' if i>11 else 'j')
		if i<12: _box(x+inset+1,y+i,width-3,1,'c')
	if profile:
		_stamp(p.x+half-7,y+1,SIDES[look.outfit])
		if look.outfit == 2: _stamp(x-3,y+1,['  RAAR',' RARRr','RAr#','Rr#','r#'])
	else:
		_stamp(p.x-5,y+1,BACKS[look.outfit] if direction == 1 else FRONTS[look.outfit])
	if look.outfit in [1,3]:
		var skirt: bool = look.outfit == 3
		var hem := (half+1 if skirt else half-1)
		for i in (7 if skirt else 4):
			var span := hem-int(i<2 and skirt)
			_box(p.x-span,y+12+i,span*2,1,'#')
			_box(p.x-span+1,y+12+i,span*2-2,1,'k')
			_box(p.x-span+1,y+12+i,span*2-4,1,'i')
		if skirt:
			_stamp(p.x-3,y+12,['Pkiiik','PkiiPi','ikiiPi','ikkiik','Pikiik','Pkiiik','kkKkkk'])
			_stamp(p.x+hem-4,y+15,[' R','RYR',' R'])
		elif direction != 1:
			_stamp(p.x-3,y+11,['PPPPPi','kiiiik','kiiyik',' kkkk'])
		else: _stamp(p.x-3,y+10,['roOOor','rRgyRr','Rr  rR'])

func _satchel(p: Vector2i,direction: int,build: int):
	var side := 1 if direction == 1 else -1
	var bag := p+Vector2i(side*(5+build),10)
	if direction == 2: bag += Vector2i(-1,-1)
	var strap := p+Vector2i(-side*4,1)
	_stroke(strap,bag,3,'B')
	_stroke(strap,bag,1,'O')
	_stamp(bag.x-4,bag.y-1,['  #BB##','#ByyyOoo#','#yOOOOoo#','#OoOOooo#','#BoBygBB#','#OoBYgBo#','#OooBooo#','#BoooooB#',' #######'])

# One leg from landing through push-off and recovery: reach, heel lift, knee reach.
# The other leg and the same-side arm are half a cycle ahead.
const GAITS = {
	'walk': {
		'leg': [Vector3i(6,0,4),Vector3i(3,0,4),Vector3i(0,0,1),Vector3i(-3,0,0),
			Vector3i(-6,1,-2),Vector3i(-5,4,1),Vector3i(-1,5,4),Vector3i(4,3,5)],
		'swing': [7,5,0,-5,-7,-5,0,5]
	},
	'run': {
		'leg': [Vector3i(7,0,5),Vector3i(2,0,5),Vector3i(-3,0,2),Vector3i(-8,3,-2),
			Vector3i(-10,7,-3),Vector3i(-7,8,0),Vector3i(-1,6,5),Vector3i(5,4,7)],
		'swing': [9,6,0,-6,-9,-6,0,6]
	}
}

func _leg(side: int, direction: int, pose: Vector3i, bend: int, pelvis: Vector2i, build: int):
	var profile := direction == 2
	var hip := pelvis+Vector2i((side if profile else (3+build)*side),0)
	var foot := Vector2i(32+(pose.x if profile else side*3),44-pose.y)
	if bend > 0: foot.x += side*2
	if not profile:
		# Foreshorten the stride without hiding the feet under a short character's hem.
		var depth := pose.x if direction == 0 else -pose.x
		var lift := maxi(pose.y,maxi(0,-depth)/3)
		foot.y = 44-mini(lift,42-pelvis.y)
		foot.x += side*(absi(pose.x)/6)
	var knee := (foot+hip)/2
	if profile:
		knee.x = knee.x+bend if pose == Vector3i.ZERO else 32+pose.z
		if pose.x < 0: knee.y += mini(2,pose.y/3)
		else: knee.y -= pose.y/3
	else:
		knee.x += side*((absi(pose.z)+pose.y)/6)
		knee.y -= absi(pose.z)/3
	var shadow := (profile and side < 0) or (not profile and pose.y >= 3)
	var trouser := 'k' if shadow else 'i'
	var width := 6+build
	_stroke(hip,knee,width+1,'#')
	_stroke(knee,foot,width,'#')
	_stroke(hip,knee,width-1,trouser)
	_stroke(knee,foot,width-2,trouser)
	if not shadow:
		_stroke(hip+Vector2i.LEFT,knee+Vector2i.LEFT,1,'P')
		_stamp(knee.x-2,knee.y-1,[' Pii','Piik',' kkK'])
		if foot.y-knee.y > 3: _stamp(foot.x-2,foot.y-3,['iiiK','Pikk','kKkk'])
	if look.outfit == 1:
		_stamp(foot.x-2,foot.y-3,['oOoB','ByoB','BooB'])
	elif look.outfit == 3:
		_box(foot.x-2,foot.y-2,4,3,'v' if shadow else 'w')
	if profile:
		if pose.x < -3 and pose.y >= 3:
			_stamp(foot.x-4,foot.y-1,['#Boo#','#BoOO#',' #Booy#','  #Boo#','   #BB#','    ##'])
		else:
			_stamp(foot.x-3,foot.y,['#BooO##','#BoooOyo#','#BB#BBBB#',' ## ####'])
	elif direction == 1 and pose.y >= 3:
		_stamp(foot.x-3,foot.y,[' #oo#','#ByOo#','#BoBB#','#BooB#',' ####'])
	elif direction == 1:
		_stamp(foot.x-3,foot.y,['#Byoo#','#OooB#','#BBBB#',' ####'])
	else:
		_stamp(foot.x-3,foot.y,['#BooB#','#yOoo#','#ooBB#',' ####'])

func _hand(p: Vector2i):
	_stamp(p.x-2,p.y-1,['qFFsq','qFfzq',' qssq','  qq'])

func _swing_arm(shoulder: Vector2i, side: int, direction: int, swing: int, running: bool):
	var hand: Vector2i
	var elbow: Vector2i
	if direction == 2:
		# A runner drives the elbow back while keeping the forearm folded forward.
		if running:
			elbow = shoulder+Vector2i(swing/2-2,6-maxi(0,-swing)/2)
			hand = shoulder+Vector2i(4+swing*3/4,6-swing/2-maxi(0,-swing)/3)
		else:
			elbow = shoulder+Vector2i(swing/2-1,6-absi(swing)/4)
			hand = shoulder+Vector2i(swing+1,10-absi(swing)/2)
	else:
		var toward := swing if direction == 0 else -swing
		elbow = shoulder+Vector2i(side*(2+absi(swing)/5),6-absi(swing)/5)
		hand = shoulder+Vector2i(side*(1-toward/3),10-absi(swing)/3)
		if running: hand.y -= 2+swing/3
		else: hand.y += toward/3
	_arm(shoulder,hand,direction == 2 and side < 0,elbow)

func _arm(shoulder: Vector2i, hand: Vector2i, far: bool, elbow := Vector2i.ZERO):
	if elbow == Vector2i.ZERO:
		elbow = (shoulder+hand)/2
		elbow.y += 2 if absi(hand.x-shoulder.x) > 4 else 0
	var cuff := Vector2i(Vector2(elbow).lerp(Vector2(hand),0.55).round())
	var width := 8 if look.outfit == 3 else 6
	# Round the sleeve cap into the collar instead of squaring off the shoulders.
	var inward := signi(32-shoulder.x)
	var cap := shoulder+Vector2i(inward,-1)
	_stroke(cap,shoulder,width-1,'#')
	_stroke(shoulder+Vector2i.DOWN,elbow,width,'#')
	_stroke(elbow,cuff,width,'#')
	_stroke(cuff,hand,5,'#')
	_stroke(cap,shoulder,width-3,'j' if far else 'c')
	_stroke(shoulder+Vector2i.DOWN,elbow,width-2,'j' if far else 'c')
	_stroke(elbow,cuff,width-2,'j' if far else 'c')
	if not far:
		_stroke(shoulder+Vector2i(-1,-2),elbow+Vector2i(-2,-1),1,'C')
		_stamp(shoulder.x-2,shoulder.y-2,[' CC','CCcj','Cc j','c  J'])
		match look.outfit:
			0: _stamp(shoulder.x-2,shoulder.y+1,['Cccj','cRAj','cyrj'])
			1: _stamp(elbow.x-2,elbow.y-2,['Cccj','wwvv','vVjj'])
			2: _stamp(shoulder.x-2,shoulder.y+1,['RccR','ARRA','RccR'])
			3: _stamp(elbow.x-3,elbow.y-1,['Cccj j','cRccjj','RYRjjJ','jRjjJJ',' jJJJ#'])
	_stroke(cuff,hand,3,'s')
	if far: _box(cuff.x-2,cuff.y-1,4,2,'j')
	elif look.outfit == 1: _stamp(cuff.x-2,cuff.y-1,['wvvV','vVVj'])
	elif look.outfit == 2: _stamp(cuff.x-2,cuff.y-1,['Ccjc','cjcj'])
	else: _stamp(cuff.x-2,cuff.y-1,['ARRr','rRyr'])
	_hand(hand)

# Wind-up, apex, contact, follow-through. Hand and tool paths share the same grip.
const MOTION = {
	'hoe':     [Vector2i(44,28),Vector2i(45,22),Vector2i(47,34),Vector2i(44,35)],
	'hammer':  [Vector2i(44,29),Vector2i(45,21),Vector2i(48,32),Vector2i(45,30)],
	'water':   [Vector2i(42,31),Vector2i(44,28),Vector2i(45,29),Vector2i(43,31)],
	'sow':     [Vector2i(39,32),Vector2i(44,29),Vector2i(49,32),Vector2i(46,34)],
	'harvest': [Vector2i(43,33),Vector2i(46,40),Vector2i(48,34),Vector2i(45,28)],
	'gather':  [Vector2i(43,32),Vector2i(47,40),Vector2i(46,35),Vector2i(44,30)],
	'reach':[Vector2i(38,34),Vector2i(42,31),Vector2i(44,29),Vector2i(39,33)]
}
const BEND = {
	'hoe':[0,-1,4,2], 'hammer':[0,-1,3,1], 'water':[0,1,2,1],
	'sow':[1,0,2,1], 'harvest':[1,5,3,0], 'gather':[1,5,3,0], 'reach':[0,-1,0,1]
}

func paint(direction: int, step: int, action: String) -> Image:
	_sheet = Image.create(64,48,false,Image.FORMAT_RGBA8)
	var profile := direction == 2
	var working := MOTION.has(action)
	var moving := GAITS.has(action)
	var running := action == 'run'
	var bend: int = BEND[action][step] if working else 0
	var lean := bend if profile else (bend>>1)
	var build: int = look.build-1
	var height: int = 2*(1-look.height)
	var coat := Vector2i(32+lean,20+bend+height)
	var head := coat+Vector2i(lean,-16+maxi(0,bend>>1))
	if action == 'inspect':
		# Tilt only the upper body. The stance and hands stay relaxed.
		coat += Vector2i(1 if profile else 0,1)
		head += Vector2i(step if profile else 0,step)
	var swing := 0
	var sway := 0
	var near_leg := Vector3i.ZERO
	var far_leg := Vector3i.ZERO
	if moving:
		var gait: Dictionary = GAITS[action]
		# Keep the torso planted while walking; only lift it during running flight.
		if running and step%4 == 3: coat.y -= 1
		near_leg = gait.leg[step]
		far_leg = gait.leg[(step+4)%8]
		swing = gait.swing[step]
		sway = signi(swing)
		if running:
			if profile: coat.x += 2
			head = coat+Vector2i(2,-15) if profile else coat+Vector2i(0,-14 if direction == 0 else -16)
	var near_arm := coat+Vector2i(-1 if profile else 7+build,4)
	var far_arm := coat+Vector2i(2 if profile else -7-build,4)
	var near_hand := near_arm+Vector2i(0 if profile else 1,11)
	var far_hand := far_arm+Vector2i(0 if profile else -1,11)
	if working:
		near_hand = MOTION[action][step]
		if direction == 1: near_hand.y -= 3
		if action == 'sow': far_hand = coat+Vector2i(6 if profile else -5,10)
		elif action == 'hoe' and profile: far_hand = near_hand+Vector2i(3,1)
		else: far_hand += Vector2i(-bend,-absi(bend))
	var pelvis := Vector2i(32,coat.y+10)
	_leg(-1,direction,far_leg,bend,pelvis,build)
	_leg(1,direction,near_leg,bend,pelvis,build)
	if direction != 1: _locks(head.x-8,head.y,direction,sway,running)
	if moving:
		if profile or direction == 1: _swing_arm(far_arm,-1,direction,swing,running)
		if direction == 1: _swing_arm(near_arm,1,direction,-swing,running)
	elif profile and working: _arm(far_arm,far_hand,true)
	_coat(coat,direction,build)
	if moving:
		if direction == 0: _swing_arm(far_arm,-1,direction,swing,running)
	elif not profile: _arm(far_arm,far_hand,false,far_arm+Vector2i(-2,6))
	if look.extras == 1: _satchel(coat,direction,build)
	if action == 'sow':
		_stamp(far_hand.x-2,far_hand.y-3,[' ######','#gggggg#','#wwwwww#','#wwLGww#','#wwGLww#','#vvvvvv#',' ######'])
		_hand(far_hand)
	if moving:
		if direction != 1: _swing_arm(near_arm,1,direction,-swing,running)
	elif not working:
		if profile: _arm(near_arm,near_hand+Vector2i(3,0),false,near_arm+Vector2i(-1,5))
		else: _arm(near_arm,near_hand,false,near_arm+Vector2i(2,6))
	else: _arm(near_arm,near_hand,false)
	if direction == 1:
		_stamp(coat.x-4,coat.y-4,['#qqssssq#','#qsssssq#','#ssfffsq#',' #vvvvv#',' #vwwwv#'])
	elif profile:
		_stamp(coat.x-3,coat.y-2,['#ssssf#','#ssssf#','#vvvvww#'])
		if look.outfit == 0: _stamp(coat.x-2,coat.y+1,['#wvvvR#',' #ccr#'])
	_head(head,direction,bend >= 3 or (action == 'inspect' and step == 2),sway)
	if working:
		match action:
			'hoe','hammer': _swing(action,step,near_hand)
			'water': _water(step,near_hand)
			'sow': _sow(step,near_hand)
			'harvest','gather': _pickup(action,step,near_hand)

	return _sheet

func _swing(action: String, step: int, grip: Vector2i):
	var hoe := action == 'hoe'
	var reach: Vector2i = [Vector2i(7,-11),Vector2i(-1,-15),Vector2i(10,6),Vector2i(9,6)][step]
	if not hoe: reach = [Vector2i(6,-8),Vector2i(1,-11),Vector2i(9,4),Vector2i(8,-3)][step]
	var tip := grip+reach
	var butt := grip-reach/2
	_stroke(butt,tip,4,'#')
	_stroke(butt,tip,2,'o')
	_stroke(butt+Vector2i.LEFT,tip+Vector2i.LEFT,1,'O')
	if hoe:
		if step < 2:
			_stamp(tip.x-5,tip.y-3,[' ##########','#vwwwwwwww#','#IIIIIIvII#',' #aa##o###','     #g#'])
		else:
			_stamp(tip.x-4,tip.y-2,['    ###','   #vIw#','  #vIIw#',' #vIIw#','#vIIw# ','#IIw#','#ww#',' ##'])
	else:
		_stamp(tip.x-5,tip.y-4,[' ####    ##','#vwwv####I#','#vIIvIIIv# ','#aIIaIIIa# ',' ####naaIv#','    #og# ##','    #oo#'])
	_hand(grip)
	if step == 2:
		if hoe:
			_stamp(tip.x-9,tip.y-2,['   o          o','  oO         Oo','        o',' O     Oo','oo          O','  Oo       oo'])
		else:
			_stamp(tip.x-5,tip.y+2,[' g   w   g','  w  g  w','   g g g','   gwwwg','    ggg'])

func _water(step: int, grip: Vector2i):
	var pouring := step in [1,2]
	var spout := grip+Vector2i(12,7 if pouring else 2)
	var base := grip+Vector2i(4,7)
	_stroke(base,spout,5,'#')
	_stroke(base,spout,3,'t')
	_stroke(base,spout,1,'T')
	_stamp(spout.x-2,spout.y-2,[' ### ','#vww#','#IvvI#',' ####'])
	_stamp(grip.x-5,grip.y-1,[
		'   #####','  #T###t#','  #t# #t#',' ##########','#TTTTTTTTTT#',
		'#twTtttttta#','#twTttggtta#','#tTTttggtta#','#tTttttttta#','#aaaaaaaaaa#',' ##########'
	])
	_hand(grip)
	if step == 1:
		_stamp(spout.x-1,spout.y+2,[' u  u',' w  u','    w','  u','  w'])
	elif step == 2:
		_stamp(spout.x-2,spout.y+2,[' u u u',' w   wu','   u  w',' u w',' w  u  u','    w  w',' u u','w  w  u','      w'])
	elif step == 3:
		_stamp(spout.x,spout.y+5,['  u','  w','      u','      w',' u',' w'])

func _sow(step: int, grip: Vector2i):
	match step:
		1: _stamp(grip.x+2,grip.y-2,['  go','go o','o'])
		2: _stamp(grip.x+2,grip.y,['        g','   go   o','   o      go','          o',' go',' o    go','      o'])
		3: _stamp(grip.x+6,grip.y+5,['     go','go   o','o       go','        o','   go','   o'])

func _pickup(action: String, step: int, grip: Vector2i):
	var p := Vector2i(48,41) if step == 0 else grip+Vector2i(3,1)
	if action == 'harvest':
		_stamp(p.x-4,p.y-8,[
			'   ##  ##','## #G##G#','#G##GGGL#','#LGGLGL#',' #LLLL#',
			'  ######',' #vwwwww#','#vwwwwwwv#','#vwwwvvvs#',' #vvvvvs#','  ##ss##','    #s#','     #'
		])
	else:
		_stamp(p.x-5,p.y-5,[
			'  ######', ' #ggOOOo##','#gOOoooooo#','#Ooo####oo#',' ##gOOOO##',
			' #gOOooooo#','#goooooOgg#','#OoOOooOgo#',' ##ooooOo#','   ######'
		])
	if step > 0: _hand(grip)
	if step == 3: _stamp(p.x+6,p.y-8,['  g','  w','gwwwg','  w','  g'])
