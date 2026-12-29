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
		'd': hair.lerp(INK,0.64), 'b': hair.lerp(INK,0.33), 'h': hair,
		'l': hair.lerp(Color('efb986'),0.22), 'H': hair.lerp(IVORY,0.38),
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
	_dyes[shade] = base.lerp(INK,0.34)
	_dyes[dye] = base
	_dyes[light] = base.lerp(IVORY,0.24)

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

# Crowns wrap around the head. Bangs, temples and the nape cover the join at row 6.
const CROWNS = [
	[
		'       ####  ##', '    ###hhhh##h#', '  ##hhllllhhhh##',
		' #hhlHHllhhhhhhh#', ' #hllllhhhhhhbbhb#', '#bhhhhhhbhhhhhbbb#'
	],[
		'     #### ####', '   ##hhhh#hhhh#', '  #hhllhhbhhhhh#',
		' #hllHhlhbbhllhh#', ' #lHllhhbbdhhllhb#', '#bhllhhbbdbbhhhhh#'
	],[
		'      #######', '    ##hhhhhhh##', '  ##hhhllllhhhh#',
		' #hhhllHllhhhhhh#', ' #hlHllhhhhhhllhb#', '#bhllhhhhbhhhhhhb#'
	],[
		'       #####', '    ###hhhhh##', '  ##hhhllllhhh##',
		' #bhhllHHlllhhhh#', ' #hhlllhhhhhhhhhh#', '#bhhhhhhhhhhbbhhb#'
	],[
		'    ####   ###', '  ##hllh###hhh##', ' #hhlllhhhllhhhb#',
		' #lHlhhhlHlhhbbh#', '#bhhhbbhllhhbhhhh#', '#hhllhhhhbbhhhllh#'
	],[
		'     ########', '   ##hhhhhhhh##', '  #hhhllllhhhhb#',
		' #hhllHllllhhhhb#', ' #hlHHllhhhhllhh#', '#bhlhllhhhhhhllhb#'
	]
]
const BANGS = [
	[
		'#bhhhhhhbhhhbbhhb#', '#bhhhhbbhhbbdbbbb#', '#bhhbbdhbbds sdbb#',
		' #bbdsdbds    sdb#', ' #bds ds       db#', ' #bd           db#', '  d            d'
	],[
		'#bhhhhbbdsdbbhhhb#', '#bhhhbbds  sbbhhb#', '#bhbbds     sdbhb#',
		'#bbbds       sdbb#', '#dbd          dbd#', ' #bd          db#', '  d            d'
	],[
		'#bhhhhhhhbhhhhhhb#', '#bhhhhbbbhhhhhbhb#', '#bhhhbbdhhhbbbhhb#',
		'#bhhbdshbbds  bhb#', '#bhbd  ds     bhb#', '#bhb          bhb#',
		'#bbd          dbb#', '#bbd          dbb#', '#bhb          bhb#',
		'#bhb          bhb#', '#bbb         dbb#', ' #bbd        dbb#', ' #dbd        dbd#', '  #d#        #d#'
	],[
		'#bbbhhhhhhhbbbhhb#', '#dbbhhhhhbbdsbbhb#', ' #bbhhhbbds  sdbb#',
		' #bbbbds      db#', ' #hbd         db#', ' #bd          db#', '  d           db#', '               d'
	],[
		'#bhhhbbhhhbhhlhhb#', '#bbbhhhbbbhhhbbbd#', ' #bhhbbdhhbdbbhb#',
		'#bhbds  bds sdbhb#', '#bbd    s     dbb#', ' #bd          db#', '  d            d'
	],[
		'#bhhhhhhhhhhhhhhb#', '#bhhhhhhhbhhhhbhb#', '#bhbbbbbbdbbbbhhb#',
		'#bhbdssss ssddbhb#', '#bhb          bhb#', '#bhb          bhb#',
		'#bhb          bhb#', '#bhb          bhb#', '#bhb          bhb#',
		'#bbb          bbb#', '#bbb          bbb#', '#dbbd        dbbd#', ' #ddd        ddd#', '  ###        ###'
	]
]
# Right-facing fringe and temple. The hairline opens above the visible eyebrow.
const SIDE = [
	[
		'#bhhbbhhhlhhbbhhhh#', '#bhbbhhhhlhhbbbhhhb#', ' #bbhhbbhhbhdsdbhhb#',
		'#bbhhbbbhhbd   sdbb#', '#bhbbdbbhbd      #d#', ' #bbd  bbd        #', ' #dbd  dbd',
		'#bbbd   d', '#ddbbd', '  #bbbd', '  #dbbdd', '   #d##'
	],[
		'#bhhhbhhbbbhhhbhb#', '#bhhbhhbbdbbhhhbb#', '#bbhhhbbds sdbbhb#',
		'#bhhhbbds     sdb#', '#bbhbds         d#', ' #bbd   d', ' #dbd',
		'  #bd', '  #dbd', '   #dd', '    ##'
	],[
		'#bhhbhhhbhhhbhhhb#', '#bhhbhhhbhhbbhhbb#', '#bhhbhhbbhbdssdbb#',
		'#bhhbhhbbbd    sd#', '#bhhbbhbbbd', '#bhhbbhbbbd', '#bhhbbhbbbd',
		'#bhhbbhbbbd', '#bhbbbhbbbd', '#bhbbbhbbbd', '#bhbbbbbbbd',
		'     dbbbbd', '     dbbbd#', '      #dd#', '       ##'
	],[
		'#bbbhhhbbbhhhbhhb#', '#dbbhhhhhbbhhhbbb#', ' #dbbbhhhhbbdssdb#',
		' #dbbhhbbbds    d#', ' #dbbds dbd', '  #bd   dd', '  #dd   d',
		'   #d', '   #dd', '    ##'
	],[
		'#hhbhhlhbhhhbhhhb#', '#bhhbhhhbhhbbhbhb#', ' #bbhhbbbhbdssdbb#',
		'#bhhbbbhbbds    d#', '#bbhbds dbd', ' #dbd   dd', '#bhbd   d',
		'#dbbd', ' #dbbd', '  #bdd', '   ###'
	],[
		'#bhhhhhbhhhhhhhhb#', '#bhhhbhbhhbhhhbhb#', '#bhhhbhbhhbbbbbbb#',
		'#bhhhbhbhbds ssdd#', '#bhhhbhbhbd', '#bhhhbhbhbd', '#bhhhbhbhbd',
		'#bhhhbhbhbd', '#bhhbbhbhbd', '#bhhbbhbhbd', '#bbhbbhbbbd',
		'#dbbbbbbbbd', ' #dddddddd#', '  ########'
	]
]
const BACK = [
	'#bhhhhhhbhhhhhhhb#', '#bhhhhhbhhhhhhhbb#', '#bbhhhbhhhhhbbhbb#',
	'#bbhhbhhhhbbbhbbb#', '#dbbbhhhhbbbhbbbd#', ' #bbbhhhbbbhbbbb#',
	' #dbbhbbbhbbdbbd#', '  #bbbbbhbbdbbd#', '  #dbdbbbbdbbdd#',
	'   #ddbbdddbdd#', '    #dd#ddd#d#', '     ##s#d#s#', '       sssss'
]
# Long hair falls in broad overlapping locks, with a loose, moving hem.
const FALL = [
	'#bhhhhhhbhhhhhhhb#', '#bhhhhhbhhhhhhhbb#', '#bhhhhbblhhhhhbhb#',
	'#bhhlhbhllhhbhbhb#', '#bhllhbhhlhhbhhbb#', '#bhlhhbhhhhhbhhbb#',
	'#bhhhbhhhhhbbhhbb#', '#bhhhbhhhhhbbhhbb#', '#bhhhbhhhhbbhhbbb#',
	'#bbhhbhhhhbbhhbbb#', '#bbhhbhhhbbbhbbbd#', '#bbhbbhhbbbbhbbbd#',
	'#bhhbbhhbbbhhbbbd#', '#bhhbbhhbbbhhbbbd#', '#bhbbbhbbbhhbbbbd#',
	'#bhbbdhbbbhbbbbbd#', '#bbbdbbbbhbbdbbbd#', '#bbddbbbbbdddbbd#',
	' #dd#dbbbdd##dd#', '  ##  #dd#   ##', '       ##'
]
const BOB_END = ['#bhbbbhhhbbbhbbbd#', '#dbbbbhbbbbbbbbdd#', ' #ddddbbbbddddd##', '  ####dddd####', '      ####']
const SIDE_FALL = ['#bhhhbhbbbd','#bhhhbhbbbd','#bhhbbhbbbd','#bhhbbhbbbd','#bhbbbhbbbd','#bhbbbhbbd#','#bbbbbhbbd#','#bbdbbbbd#',' #d#dbbd#','  # #dd#','     ##']
const TAIL = [
	'   #####', '  #hlhhh##', ' #hlhhbbRR#', '#bhhhb#rAg#', '#bhhb# ###',
	'#bhbb#', '#bhbb#', '#bhbb#', ' #bhbb#', ' #bhhb#', '  #bhb#',
	'  #dbbb#', '   #dbb#', '    #db#', '     #d#', '      #'
]
const TRAILING_TAIL = [
	'     #####', '   ##hlhhh##', '  #hlhhbbbRR#', ' #hlhhbb#rAg#', ' #bhhb## ###',
	'#bhhb#', '#bhbb#', '#bhbb#', '#bhbb#', '#bhb#', '#dbb#', '#db#', ' #d#', '  #'
]

func _locks(x: int, y: int, direction: int, sway: int, running := false):
	if look.cut == 3 and direction != 1:
		if direction == 2 and running:
			_stamp(x-10,y+2+sway,TRAILING_TAIL)
		else:
			_stamp(x+(-8 if direction == 2 else -6),y+2+sway,TAIL)
	elif look.cut == 2 or look.cut == 5:
		if direction == 2:
			if look.cut == 2: _stamp(x+sway,y+15,SIDE_FALL)
		else:
			var long_hair: bool = look.cut == 2
			for row in (FALL.size() if long_hair else 10):
				_stamp_row(x+(sway if row >= 12 else 0),y+6+row,FALL[row])
			if not long_hair: _stamp(x+sway,y+16,BOB_END)

# Half widths for cheeks, jaw and chin. The eye line stays registered to the hair.
const JAWS = [[7,7,6,4,2],[8,8,7,6,4],[8,8,8,7,5]]

# The nose projects past the brow; the jaw recedes towards the neck, not the ear.
const PROFILE_JAWS = [
	['dssffzfffFFfq',' dssfffffffq','  dssffffsfq','    qsssss#','      ####'],
	['dssffzfffFFFfq',' dssffffffFfq','  dssffffffq','    qsssssq','     #####'],
	['dssffzfffFFFfq',' dssfffffffFq',' dsssffffffsq','   qsssssssq','    #######']
]

func _profile(x: int, y: int, bent: bool):
	_stamp(x+5,y+7,[
		'dsssssssssssq', 'dsssfffffffFq', 'dssffFFFFFFFq',
		'dssfffFFFFFFq', 'ssssfFFFFFFFq', 'fsfsfFFFFFFFfq', 'ssfssfFFFFFFFq'
	])
	_stamp(x+5,y+14,PROFILE_JAWS[look.face])
	_stamp(x+4,y+10,[' dss','qfFfs','qzsf',' qfs','  ss'])
	_eye(x+14,y+11,false,bent)
	_stamp_row(x+11,y+14,'zpz')
	_stamp(x+14,y+15,['m',' mm'] if look.expression == 1 else ['mm'])

func _face(x: int, y: int, bent: bool):
	for row in range(6,19):
		var half: int = 8 if row < 14 else JAWS[look.face][row-14]
		var left := x+9-half
		var width := 2*half
		_box(left,y+row,width,1,'q')
		if row == 18: break
		_box(left+1,y+row,width-2,1,'s')
		if row < 8: continue
		_box(left+1,y+row,width-3,1,'f')
		if row < 17: _box(left+2,y+row,width-5,1,'F')
	_stamp(x,y+11,[' q              q','qFs            sfq','qpf            fpq',' qs            sq'])
	_eye(x+5,y+11,false,bent)
	_eye(x+12,y+11,true,bent)
	_stamp(x+4,y+14,['zpz  s zpz','    W'])
	if look.expression == 1:
		_stamp(x+7,y+15,['m  m',' mm'])
	else:
		_stamp_row(x+8,y+16,'mmm' if look.expression == 2 else 'mm')

func _eye(x: int, y: int, right: bool, bent: bool):
	if look.expression == 2:
		_stamp(x-1,y-1,[' dd','d'] if right else ['dd','  d'])
	else:
		_stamp_row(x-1,y-1,'bbs' if right else 'sbb')
	if bent:
		_stamp_row(x-1,y+1,'d##' if right else '##d')
	else:
		_stamp(x-1,y+1,['e##','EeW'] if right else ['##e','WeE'])

func _head(p: Vector2i, direction: int, bent: bool, sway: int):
	var x := p.x-9
	var y := p.y
	var profile := direction == 2
	if direction == 1: _locks(x,y,direction,sway)
	elif profile: _profile(x,y,bent)
	else: _face(x,y,bent)
	_stamp(x,y,CROWNS[look.cut])
	if direction == 0:
		_stamp(x,y+6,BANGS[look.cut])
	elif direction == 1:
		if look.cut != 2 and look.cut != 5: _stamp(x,y+6,BACK)
		if look.cut == 3: _stamp(x+5+sway,y+5,TAIL)
	else:
		_stamp(x,y+6,SIDE[look.cut])
	match look.extras:
		2:
			_stamp(x+(4 if profile else 1),y+6,['   Ar',' RARr','rwyR',' Rrr',' r'])
		3:
			if profile: _stamp(x+7,y+10,['     BBBBB','BoooBy   B','     B   B','     o   o','      OOO'])
			elif direction == 0: _stamp(x+3,y+10,['BBBBB  BBBBB','y   BBBB   o','B   B  B   B','o   o  o   o',' OOO    OOO'])
		4:
			if profile:
				_stamp(x-3,y+6,['   #rrRRRRRAAAAAAAAr#','  #rRRRRRRRRRRRRRRRr#',' #RAr#','#R# R#',' #  r#','    #'])
			else:
				_stamp(x,y+6,['#rAAAAAAAAAAAAARr#','#rRRRRRRRRRRRRRrr#'])
			if direction == 1: _stamp(x+6,y+6,['Rr  Rr',' rAAr',' RrRr','Rr  Rr'])

# Front, back and side seams, in order: sailor collar, utility jacket, knit, kimono.
const FRONTS = [
	['RRwvssvwRR','cRRwffwRRc','ccRRwwRRcj','CccjAAjccj','CccRrrRccj','cccRjRcccj','cccjjRcccj','ccccjycCcj','cCccjcccjj','ccjcjyccjj','jjjjjjjjjj'],
	['CCwvssvwCc','RCCvwwvCRc','ARjCvvCjAR','ARccjjjcAR','gycccccjgy','iPPPPPPPii','iijjjjjiii','iiPPPPiiii','iiiiykiiii','jiiiiiiiik','jikkkkkkik'],
	['Ccvwsswvcc','CCcRwwRccj','CCCcrrcccj','cCccccccCj','cRccRRccRj','RARRAARRAr','cRccRRccRj','CccCcccccj','cCcccccjcj','ccccjjccjj','cjcjcjcjcj'],
	['CCwvssvwCc','ccCwvfwCcj','cccCwwCccj','Ccccwvcccj','cccwvCcccj','ccwvCccjcj','rRRRRRRRrr','RAAgyAAARr','rrRRRRRrrr','jccCccjcjj','jccCccjcjj']
]
const BACKS = [
	['CvvvvvvvvC','cRwwwwwwRc','cRvvvvvvRc','cRRRRRRRRc','cjccccccjc','ccCccccccj','jcCccccccj','jcccccccjj','jccjcccjjj'],
	['CwwwwwwwwC','cARccccARc','ccARccARcc','cccARRRccc','ccccRrcccc','cccRccRccc','ccARccARcc','ciPPPPPiic','jikkkkkkij'],
	['CvvvvvvvvC','cRRRRRRRRc','ccCccccCcc','cccCccCccc','cRccRRccRj','RARRAARRAr','cRccRRccRj','CccCcccccj','cCcccccjcj','ccccjjccjj','cjcjcjcjcj'],
	['CvvvvvvvvC','ccCccccCcc','ccccjccccc','ccccjccccc','cRRrccrRRc','cAARRRRAAc','rRRRgyRRRr','rRRRrrRRRr','rrrRrrRrrr']
]
const SIDES = [
	['vwwwwv','ccccvw','cccccR','cccccR','cccccR','cccccR'],
	['vwwwwv','cccccR','ccccRc','cccRcc','ccRcci','ccccii','ccciii','cciiii','ciiiii'],
	['vwwwwv','RRRRRR','cccccv','cccccC','RccRRc','ARRAAR','RccRRc'],
	['vwwwwv','cccccw','cccccw','cccccC','ccccCc','ccccCc','RRRRRR','AAAAAA','rrrrrr']
]

func _coat(p: Vector2i, direction: int, build: int):
	var profile := direction == 2
	var half := (5 if profile else 7)+build
	var x := p.x-half
	var y := p.y
	_box(x+2,y,half*2-4,12,'#')
	_box(x+1,y+1,half*2-2,11,'#')
	_box(x,y+2,half*2,9,'#')
	_box(x+1,y+2,half*2-2,9,'j')
	_box(x+1,y+2,half*2-3,6,'c')
	_stamp(x+1,y+2,['CC','C','C','C','c','jc','jcC','jcc'])
	if profile:
		_stamp(p.x-3,y+1,SIDES[look.outfit])
		_stamp(p.x+half-2,y+2,['C#','cC#','cc#','cj#','jj#','j#'])
		if look.outfit == 0: _stamp(p.x+half-2,y+1,['ww','vR#','Ar#',' R#',' r#'])
	elif direction == 1: _stamp(p.x-5,y+1,BACKS[look.outfit])
	else: _stamp(p.x-5,y+1,FRONTS[look.outfit])
	if look.outfit == 3:
		_box(x,y+11,half*2,5,'#')
		_box(x+1,y+11,half*2-2,4,'i')
		_box(x+1,y+14,half*2-2,1,'k')
		_stamp(p.x-3,y+11,['Pkiiik','PkiiPi','ikiiPi','ikkiik'])
	elif look.outfit == 1:
		_box(x+1,y+10,half*2-2,2,'o')
		_stamp(p.x+(half-4 if profile else -1),y+10,['gyy','yBy'])

func _satchel(p: Vector2i, direction: int, build: int):
	var side := 1 if direction == 1 else -1
	var bag := p+Vector2i(side*(5+build),9)
	if direction == 2: bag += Vector2i(-2,-1)
	var strap := p+Vector2i(-side*4,1)
	_stroke(strap,bag,3,'o')
	_stroke(strap,bag,1,'O')
	_stamp(bag.x-4,bag.y-1,[' #######','#OyyyyyOo#','#OOOOOOoo#','#oOOOOooB#','#BooBBooB#','#OoowyoB#','#OOoyooB#','#ooooooB#',' #######'])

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
	var shadow := profile and side < 0
	var trouser := 'k' if shadow else 'i'
	var width := 6+build
	_stroke(hip,knee,width+1,'#')
	_stroke(knee,foot,width,'#')
	_stroke(hip,knee,width-1,trouser)
	_stroke(knee,foot,width-2,trouser)
	if not shadow:
		_stroke(hip+Vector2i.LEFT,knee+Vector2i.LEFT,1,'P')
		_stamp(knee.x-1,knee.y,['iP',' kk'])
		if foot.y-knee.y > 3: _stamp(foot.x-2,foot.y-3,['Piik','iiik','PPii'])
	if look.outfit == 1:
		_box(foot.x-2,foot.y-2,4,2,'o')
	elif look.outfit == 3:
		_box(foot.x-2,foot.y-2,4,3,'v' if shadow else 'w')
	if profile:
		if pose.x < -3 and pose.y >= 3:
			_stamp(foot.x-4,foot.y-1,['#Boo#','#BooO#',' #BooO#','  #BoO#','   #BB#','    ##'])
		else:
			_stamp(foot.x-3,foot.y,['#BooO##','#BoooOOo#','#BBBBBBB#',' #######'])
	elif direction == 1 and pose.y >= 3:
		_stamp(foot.x-3,foot.y,[' ####','#oOOo#','#BBBB#','#BooB#',' ####'])
	elif direction == 1:
		_stamp(foot.x-3,foot.y,['#oOoo#','#oooo#','#BBBB#',' ####'])
	else:
		_stamp(foot.x-3,foot.y,['#oooo#','#OOoo#','#BBBB#',' ####'])

func _hand(p: Vector2i):
	_stamp(p.x-2,p.y-2,[' qqq','qFFfq','qFfsq','qsfsq',' qqq'])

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
	var width := 7 if look.outfit == 3 else 6
	_stroke(shoulder,elbow,width,'#')
	_stroke(elbow,cuff,width,'#')
	_stroke(cuff,hand,5,'#')
	_stroke(shoulder,elbow,width-2,'j' if far else 'c')
	_stroke(elbow,cuff,width-2,'j' if far else 'c')
	if not far:
		_stroke(shoulder+Vector2i(-1,-2),elbow+Vector2i(-2,-1),1,'C')
		_stamp(shoulder.x-2,shoulder.y-2,[' CCc','CCcj','Cc j','c  j'])
		if look.outfit == 2: _stamp(shoulder.x-2,shoulder.y+1,['RccR','ARRA','RccR'])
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
	var coat := Vector2i(32+lean,22+bend+height)
	var head := coat+Vector2i(lean,-18+maxi(0,bend>>1))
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
			head = coat+Vector2i(2,-17) if profile else coat+Vector2i(0,-16 if direction == 0 else -18)
	var near_arm := coat+Vector2i(-1 if profile else 7+build,4)
	var far_arm := coat+Vector2i(2 if profile else -7-build,4)
	var near_hand := near_arm+Vector2i(0 if profile else 1,10)
	var far_hand := far_arm+Vector2i(0 if profile else -1,10)
	if working:
		near_hand = MOTION[action][step]
		if direction == 1: near_hand.y -= 3
		if action == 'sow': far_hand = coat+Vector2i(6 if profile else -5,10)
		elif action == 'hoe' and profile: far_hand = near_hand+Vector2i(3,1)
		else: far_hand += Vector2i(-bend,-absi(bend))
	var pelvis := Vector2i(32,coat.y+10)
	_leg(-1,direction,far_leg,bend,pelvis,build)
	_leg(1,direction,near_leg,bend,pelvis,build)
	if direction != 1: _locks(head.x-9,head.y,direction,sway,running)
	if moving:
		if profile or direction == 1: _swing_arm(far_arm,-1,direction,swing,running)
		if direction == 1: _swing_arm(near_arm,1,direction,-swing,running)
	elif profile and working: _arm(far_arm,far_hand,true)
	_coat(coat,direction,build)
	if moving:
		if direction == 0: _swing_arm(far_arm,-1,direction,swing,running)
	elif not profile: _arm(far_arm,far_hand,false)
	if look.extras == 1: _satchel(coat,direction,build)
	if action == 'sow':
		_stamp(far_hand.x-2,far_hand.y-3,[' ######','#gggggg#','#wwwwww#','#wwLGww#','#wwGLww#','#vvvvvv#',' ######'])
		_hand(far_hand)
	if moving:
		if direction != 1: _swing_arm(near_arm,1,direction,-swing,running)
	elif profile and not working:
		_arm(near_arm,near_hand+Vector2i(2,0),false,near_arm+Vector2i(-1,5))
	else: _arm(near_arm,near_hand,false)
	if profile:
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
