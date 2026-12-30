extends RefCounted

const W = 468
const H = 231
const INK = Color('333746')
const CREAM = Color('fff0c3')
const GLASS = Color('416077')
const SUN = Color('ffe09a')
const ROAD = Color('998f86')
const CURB = Color('ead6ae')
const VERMILION = Color('db4930')
const LEAVES = [
	[Color('234847'),Color('316451'),Color('578044'),Color('94ad52')],
	[Color('305249'),Color('518351'),Color('8baa4f'),Color('c9ce69')],
	[Color('21454a'),Color('295d56'),Color('408365'),Color('89ac61')],
	[Color('724958'),Color('b86b79'),Color('ee9b93'),Color('ffd1ac')]]
const TILE = [
	[Color('394558'),Color('53677c'),Color('758b99'),Color('adc0bc')],
	[Color('753e3b'),Color('aa5040'),Color('d6744d'),Color('f7a867')],
	[Color('2e4a53'),Color('386768'),Color('528f88'),Color('98b8a2')],
	[Color('694451'),Color('895560'),Color('af7265'),Color('da9b7e')]]
const AWNING = [Color('d65743'),Color('efae43'),Color('589760'),Color('5095af'),Color('a879a7')]

var canvas := Image.create(W,H,false,Image.FORMAT_RGBA8)
var rng := RandomNumberGenerator.new()

static func paint() -> Image:
	var view = new()
	view.rng.seed = 19960406
	view._foothills()
	view._river()
	view._roads()
	view._shrine()
	view._market()
	view._neighborhood()
	view._honmachi()
	return view.canvas

func _box(x: int,y: int,w: int,h: int,c: Color):
	var left := maxi(0,x)
	var top := maxi(0,y)
	var right := mini(W,x+w)
	var bottom := mini(H,y+h)
	if left < right and top < bottom:
		canvas.fill_rect(Rect2i(left,top,right-left,bottom-top),c)

func _oval(x: int,y: int,rx: int,ry: int,c: Color):
	for j in range(-ry,ry+1):
		var span := roundi(rx*sqrt(1.0-pow(j/(ry+0.4),2)))
		_box(x-span,y+j,span*2+1,1,c)

# Irregular banks of foliage, with gaps between the sunlit leaf clusters.
func _tree(x: int,y: int,r: int,tone: int):
	var p = LEAVES[tone]
	_oval(x+3,y,r+1,2,Color('4a6652'))
	_box(x-1,y-r,2,r+1,Color('563f39'))
	var cy := y-r-2
	_oval(x,cy,r,r,p[0])
	for i in 7:
		var u := x+rng.randi_range(-r+2,r-2)
		var v := cy+rng.randi_range(-r+2,1)
		var size := ceili(r*0.55)
		_oval(u,v,size,size,p[1])
		_oval(u-1,v-1,size-1,size-1,p[2])
		_box(u-2,v-size,2,1,p[3])
		_box(u-3,v-size+1,1,1,p[3])

func _cedar(x: int,y: int,h: int):
	var p = LEAVES[2]
	_box(x-1,y-h,2,h,Color('423941'))
	for j in range(h-2):
		var r := floori(j*0.23)+int(j%5 >= 3)
		var v := y-h+j
		_box(x-r,v,r*2+1,1,p[0])
		_box(x-r,v,r+1,1,p[1] if j%5 >= 3 else p[2])
		if j%3 == 0: _box(x-r,v,2,1,p[3])

func _foothills():
	canvas.fill(Color('a6b969'))
	for i in 2100:
		_box(rng.randi_range(0,W),rng.randi_range(0,H),rng.randi_range(1,7),1,
			Color('cdd376') if i%3 else Color('819e58'))
	# Three ridges in aerial perspective. The valley opens towards the east.
	_box(0,0,W,26,Color('f5d7a2'))
	for layer in 3:
		var color: Color = [Color('92ac9c'),Color('659083'),Color('427362')][layer]
		for x in W:
			var u := x+layer*73
			var y := roundi(5+layer*10+7*sin(u*.043)+3*sin(u*.11)+2*cos(u*.27))+rng.randi_range(-1,1)
			_box(x,y,1,43-y,color)
			if layer == 2 and x%3 == 0: _box(x,y+5,2,6,Color('51816a'))
	for y in range(5,116,7):
		for x in range(-4,W+6,7):
			var limit := 42+roundi(49*exp(-pow(x/151.0,2))+6*sin(x*.08))
			if y > limit or (y < 33 and x > 180): continue
			var v := y+rng.randi_range(-3,3)
			if x < 180 and rng.randi_range(0,2) == 0: _cedar(x,v,rng.randi_range(15,25))
			else: _tree(x,v,rng.randi_range(4,7),rng.randi_range(0,2))
	# Terraced paddies split by grassy dikes.
	for i in 6:
		var x := 282+i*32
		var y := 49-roundi(maxi(0,i-2)*2.5)
		for j in 2:
			var top := y+j*13
			_box(x,top,31,13,Color('6b874d'))
			_box(x,top,30,11,Color('c8cb62') if (i+j)%3 else Color('90b9a0'))
			for k in range(2,30,4): _box(x+k,top+1,1,9,Color('a5b253') if (i+j)%3 else Color('6ea185'))
			_box(x,top,30,1,Color('e2db81'))
	for x in range(281,468,32): _tree(x,48,4,1)
	_house(312,62,16,1)
	_house(334,62,13,0)

func _stream(x: int) -> int:
	return roundi(134+17*exp(-pow((x-165)/70.0,2))-0.23*maxi(0,x-203)+3*sin(x*.035))

func _river():
	for x in W:
		var y := _stream(x)
		var r := 11+roundi(2*sin(x*.057))
		var top := y-r
		var low := y+r
		_box(x,top-6,1,2*r+13,Color('668952'))
		_box(x,top-4,1,2*r+9,Color('dfca99'))
		_box(x,top-3,1,2*r+6,Color('7d776a'))
		_box(x,top,1,2*r,Color('397f8c'))
		_box(x,top+4+rng.randi_range(-1,1),1,2*r-5,Color('4e9b9c'))
		_box(x,low-4+rng.randi_range(-1,1),1,4,Color('79bcab'))
		_box(x,low,1,1,Color('bbe0bc'))
		if x%4 == 0: _box(x,top-2,1,2,Color('514f4f'))
		if x%6 == 0: _box(x,top,2,rng.randi_range(2,6),Color('356877'))
	for i in 470:
		var x := rng.randi_range(0,W-1)
		var y := _stream(x)+rng.randi_range(-7,8)
		_box(x,y,rng.randi_range(1,6),1,Color('7bc6be') if i%3 else Color('418b96'))
		if i%12 == 0:
			_box(x-1,y,4,1,CREAM)
			_box(x,y-1,1,3,Color('fffbd9'))
	for x in range(2,456,11):
		if absi(x-57)<15 or absi(x-185)<15 or absi(x-385)<15: continue
		_tree(x,_stream(x)+19,4,3 if x%5 == 0 else 1)

func _road(x: int,y: int,w: int,h: int):
	_box(x,y,w,h,CURB)
	if w > h:
		_box(x,y+2,w,h-4,ROAD)
		for u in range(x+2,x+w-3,10): _box(u,y+(h>>1),5,1,SUN)
	else:
		_box(x+2,y,w-4,h,ROAD)
		for v in range(y+2,y+h-3,10): _box(x+(w>>1),v,1,5,SUN)

func _bridge(x: int):
	var top := _stream(x)-19
	_box(x-5,top+6,20,28,Color('335d6b'))
	_box(x-9,top,18,38,INK)
	_box(x-8,top,16,38,CURB)
	_box(x-6,top,12,38,ROAD)
	for i in range(0,38,6):
		_box(x,top+i,1,3,SUN)
		for u in [x-9,x+7]:
			_box(u,top+i,3,3,INK)
			_box(u,top+i,3,1,CREAM)
	for u in [x-8,x+8]:
		_box(u,top,1,38,Color('ac4933'))
		_box(u-1,top,1,38,Color('ff9453'))

func _roads():
	_road(-2,106,218,11)
	_road(51,75,12,112)
	_road(179,86,12,121)
	_road(0,184,190,10)
	_road(180,200,134,10)
	_road(302,159,12,74)
	_road(308,160,160,10)
	_road(379,46,12,120)
	_road(386,115,82,9)
	for x in [57,185,385]: _bridge(x)
	for x in [69,171,196,317,370,397]:
		for i in 4: _box(x,108+i*2 if x<200 else 161+i*2,4,1,CREAM)

# Tiled hip roofs, with a deep eave and a lit ridge on the west face.
func _roof(x: int,y: int,w: int,h: int,tone: int):
	var p = TILE[tone]
	_box(x,y,w,2,INK)
	for j in h:
		var cut := (h-j)>>1
		var u := x+cut
		var v := y-h+j
		_box(u,v,w-2*cut,1,p[1] if j%3 == 2 else p[2])
		_box(u,v,1+j,1,p[3] if j%2 == 0 else p[2])
		_box(x+w-cut-j-2,v,j+2,1,p[0])
		for k in range(u+j+2,x+w-cut-j-2,4): _box(k,v,1,1,p[1])
	_box(x+(h>>1)-1,y-h-1,w-h+2,1,p[0])
	_box(x+(h>>1),y-h-1,w-h,1,p[3])

func _house(x: int,y: int,w: int,tone: int,shop: int = -1):
	var h := 14 if shop >= 0 else 10
	_box(x+3,y-h+4,w+3,h,Color('65765b'))
	_box(x,y-h,w,h+1,INK)
	_box(x+1,y-h,w-5,h,Color('f3d298'))
	_box(x+w-4,y-h,3,h,Color('93756b'))
	_box(x+1,y-h,w-5,3,Color('b18a6f'))
	for u in range(x+2,x+w-6,5):
		_box(u,y-h+3,4,4,INK)
		_box(u,y-h+4,3,2,GLASS)
		_box(u,y-h+4,1,2,Color('94c2bd'))
		_box(u,y-h+7,4,1,CREAM)
	_box(x+w-8,y-6,4,6,Color('69493e'))
	_box(x+w-7,y-5,2,2,SUN)
	_roof(x-2,y-h,w+4,6,tone)
	if shop < 0: return
	_box(x+1,y-6,w-3,6,INK)
	for u in range(x+2,x+w-4,4):
		_box(u,y-4,3,4,GLASS)
		_box(u,y-3,2,2,SUN if u%3 else Color('83bdbc'))
	for j in range(0,w,3):
		_box(x+j,y-8,3,3,AWNING[shop] if j%2 == 0 else CREAM)
		_box(x+j,y-5,3,1,Color('964a38') if j%2 == 0 else Color('cfad84'))
	_box(x+w-3,y-15,4,9,INK)
	_box(x+w-2,y-14,2,7,AWNING[shop])
	_box(x+1,y-1,5,2,Color('b36439'))
	_box(x+2,y-2,3,1,Color('ffae39'))

func _shrine():
	_oval(53,46,28,13,Color('d6b17a'))
	_box(44,42,26,37,Color('70665e'))
	for y in range(44,82,3):
		_box(46,y,22,2,Color('b7a18a'))
		_box(46,y,22,1,Color('f4d8a4'))
	for x in [22,31,75,85]: _cedar(x,46,33)
	_box(31,40,41,5,Color('704035'))
	_box(30,42,43,1,SUN)
	_box(34,27,34,14,INK)
	for x in range(35,68,6):
		_box(x,28,4,11,Color('f7da9c'))
		_box(x-2,28,2,13,VERMILION)
		_box(x-2,31,1,9,Color('ff9662'))
	_box(46,31,10,10,Color('753933'))
	_box(50,32,2,8,SUN)
	_roof(27,26,49,11,0)
	_roof(39,30,24,7,2)
	for x in [27,72,39,59]:
		var y := 24 if x == 27 or x == 72 else 28
		_box(x,y,4,3,INK)
		_box(x,y-1,2,2,SUN)
	for x in [36,75]:
		for y in [55,69,83]:
			_box(x,y-6,3,7,Color('65534d'))
			_box(x-1,y-6,5,3,Color('ffb449'))
			_box(x-2,y-7,7,1,INK)
			_box(x,y-8,3,1,INK)
	_tree(23,63,9,3)
	_tree(85,82,8,3)
	for x in [46,65]:
		_box(x,56,5,21,Color('6d3030'))
		_box(x,56,3,18,VERMILION)
		_box(x,59,1,15,Color('ff934a'))
		_box(x-1,75,7,3,INK)
	_box(40,62,36,3,Color('843232'))
	_box(40,62,35,2,VERMILION)
	_box(38,55,40,4,VERMILION)
	_box(36,53,44,3,INK)
	_box(35,52,5,2,INK)
	_box(76,52,5,2,INK)
	_box(38,56,40,1,Color('ffa154'))
	_box(55,57,6,7,Color('753534'))
	_box(56,58,4,5,SUN)
	for x in [3,12,23,34,75,83]: _tree(x,99,6,1)

func _market():
	for i in 9:
		var x := 91+i*21
		var y := 101-mini(17,maxi(0,i-4)*5)
		if i == 4: continue
		_house(x,y,18,i%4,i%5)
		_box(x-2,y+3,21,2,CURB)
		if i%3 == 0: _tree(x-3,y+2,4,1)
	_house(270,79,18,0,4)
	_house(290,78,17,2,2)
	# The timber walk follows the north embankment.
	for x in range(83,173):
		var y := _stream(x)-20
		_box(x,y,1,7,Color('bc8254') if x%3 else Color('8a5c45'))
		_box(x,y+5,1,2,Color('593f3d'))
		_box(x,y+4,1,1,SUN)
		if x%7 == 0: _box(x,y+2,2,7,Color('654339'))
	for x in [19,82,155,208,283]:
		var y := 106 if x < 180 else 96
		_box(x,y-14,2,15,Color('574844'))
		_box(x-3,y-13,8,1,INK)
		_box(x-2,y-14,2,2,CREAM)
		_box(x-2,y-4,5,4,Color('bb4238'))
		_box(x-1,y-3,3,2,SUN)
	_tree(17,119,6,0)
	_tree(31,119,5,1)
	_tree(203,122,6,3)

func _block(x: int,y: int,w: int,floors: int):
	var top := y-7*floors
	_box(x+6,top+5,w+2,y-top,Color('637262'))
	_box(x,top,w,y-top+1,INK)
	_box(x+1,top,w-7,y-top,Color('e7c69a'))
	_box(x+w-6,top,5,y-top,Color('967e7b'))
	for v in range(top,y,7):
		_box(x+1,v,w-7,2,Color('b98b70'))
		for u in range(x+2,x+w-9,5):
			_box(u,v+1,4,4,INK)
			_box(u,v+2,3,3,GLASS)
			_box(u,v+2,1,2,Color('98c9c5'))
		_box(x+w-5,v+1,2,3,GLASS)
		_box(x-1,v+5,w-4,1,CREAM)
		_box(x-1,v+6,w-4,1,Color('885f55'))
	_box(x-1,top-4,w+2,5,Color('636472'))
	_box(x,top-4,w,3,Color('b1b2aa'))
	_box(x-1,top-1,w+1,1,CREAM)
	_box(x+w-12,top-7,8,6,Color('776e6d'))
	_box(x+w-12,top-7,6,5,Color('cfaf87'))
	_box(x+w-13,top-8,9,2,CREAM)

func _neighborhood():
	for x in [404,424,451]: _tree(x,112,4,1)
	_block(316,151,26,3)
	_block(348,150,24,4)
	_block(399,155,31,3)
	_house(440,155,19,1)
	for x in [314,343,374,395,434,463]: _tree(x,157,5,3 if x == 395 else 1)
	_house(267,169,21,2)
	_tree(293,170,6,1)
	for x in [264,283,321,347,372,397,423,447]:
		_house(x,195,16,x%4)
		_tree(x-2,197,4,1)
	_road(312,202,156,9)
	for x in range(275,468,24):
		if x == 299: continue
		_house(x,232,18,(x>>3)%4)
		_tree(x-3,232,5,3 if x%5 == 0 else 0)
	for x in [5,132,323,414]:
		var y := 111 if x < 180 else 164
		_box(x,y,10,5,INK)
		_box(x,y-1,9,4,VERMILION if x == 132 else CREAM)
		_box(x+2,y,5,2,GLASS)
		_box(x+3,y-1,3,3,SUN)

func _honmachi():
	# School wing, clock tower and clay yard.
	_box(198,172,61,26,Color('d9aa76'))
	_box(201,177,54,19,Color('ebc78b'))
	_box(204,179,48,15,CREAM)
	_box(205,180,46,13,Color('e4b27d'))
	_box(227,180,1,13,CREAM)
	_block(201,179,53,3)
	_box(222,151,11,28,Color('ab6551'))
	_box(223,151,8,28,Color('d88c61'))
	_box(221,150,13,2,INK)
	_box(221,149,13,1,CREAM)
	_oval(227,156,4,4,INK)
	_oval(227,156,3,3,CREAM)
	_box(227,154,1,3,INK)
	_box(227,156,3,1,INK)
	_box(224,172,7,8,GLASS)
	_box(221,171,13,2,CREAM)
	for x in [198,212,246,256]: _tree(x,194,5,3 if x == 212 else 1)
	for x in [3,14,75,88,126,151,163]: _tree(x,179,6,1)
	# Track bed and overhead line; the line bends south past the campus.
	for x in range(238):
		var y := 219+(maxi(0,x-161)>>2)
		_box(x,y-5,1,12,Color('847266'))
		_box(x,y-3,1,8,Color('5a5152'))
		if x%3 == 0: _box(x,y-4,1,10,Color('382f38'))
		for v in [y-2,y+2]:
			_box(x,v,1,2,INK)
			_box(x,v,1,1,Color('c6c5b9'))
		_box(x,y-17,1,1,Color('51464b'))
		if x%37 == 0:
			_box(x,y-19,2,15,INK)
			_box(x-3,y-18,8,1,INK)
	for x in [63,108]:
		_box(x,208,44,13,INK)
		_box(x+1,209,42,9,Color('f6deae'))
		_box(x+1,216,42,3,Color('206261'))
		_box(x+1,215,42,1,Color('cb5235'))
		_box(x,207,44,2,Color('8d9692'))
		for u in range(x+2,x+42,5):
			_box(u,210,4,4,INK)
			_box(u,211,3,2,GLASS)
			_box(u,211,1,2,Color('8ababa'))
		for u in [x+6,x+32]:
			_box(u,206,6,2,Color('c1bbb2'))
			_box(u,220,6,2,INK)
	_box(4,206,54,5,Color('686574'))
	_box(4,206,54,1,SUN)
	_house(13,205,31,2)
	_box(5,199,50,2,INK)
	_box(5,198,50,1,SUN)
	for x in [7,22,33,51]: _box(x,200,2,6,INK)
	for x in range(4,468,12):
		if x < 160 or x > 230: _tree(x,239,rng.randi_range(5,7),rng.randi_range(0,2))
