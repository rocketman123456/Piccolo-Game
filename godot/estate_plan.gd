extends RefCounted

# Front vectors point out of the door. South-facing construction grids rotate
# about the lot center, so adjoining units still have independent stairs.
const ZONES = ['旧商街','朝日团地','青叶台','水岸町','樱庭里','鸣坂本町']
const HONMACHI = 5
const TOWN = Rect2(-124,-60,108,108)
const STATION = Vector2(-75,-35)
const HALF = 32
const PITCH = 2*(HALF+11)
const WEST_CENTER = Vector2(16+PITCH/2,0)
const CENTERS = [Vector2.ZERO,WEST_CENTER,WEST_CENTER+Vector2.RIGHT*PITCH,WEST_CENTER+Vector2.DOWN*PITCH,WEST_CENTER+Vector2.ONE*PITCH]
const ESTATE = Rect2(16,-PITCH/2,PITCH*2,PITCH*2)
const DISTRICT = Rect2(TOWN.position,ESTATE.end-TOWN.position)
const START = WEST_CENTER+Vector2.DOWN*(HALF+3)
const Catalog = preload('res://estate_catalog.gd')
# East and west rows leave a second passage at the pedestrian gate.
const SHOP_ROWS = [[-25,-20,-15,-10,10,15,20,25],[-25,-20,-15,-10,7,17,22,27]]
const ASAHI_COUNTERS = {-10:9,-15:10,10:11}
# Local centres and entrance directions, in address order within each court.
const FLATS = [[],
	[Vector2(-14,-18),Vector2(14,-18),Vector2(-15,19)],
	[Vector2(-20,-19),Vector2(20,-19),Vector2(-20,19)],
	[Vector2(-14,-20),Vector2(20,-19)],
	[Vector2(-19,-19),Vector2(14,-19),Vector2(19,19)]]
const FRONTAGES = [[],[Vector2.DOWN,Vector2.DOWN,Vector2.UP],
	[Vector2.RIGHT,Vector2.LEFT,Vector2.RIGHT],
	[Vector2.DOWN,Vector2.LEFT],[Vector2.RIGHT,Vector2.DOWN,Vector2.LEFT]]
const VILLAS = [[],[Vector2(20,19)],
	[Vector2(20.5,20),Vector2(10,20)],
	[Vector2(20.5,18),Vector2(10,18),Vector2(-10,21),Vector2(-20.5,21)],
	[Vector2(-19,19),Vector2(-8,19)]]
const FRONTS = [Vector2.DOWN,Vector2.RIGHT,Vector2.UP,Vector2.LEFT]
const SIDES = ['南','东','北','西']
const ORDER = [4,0,1,2,3,5]
const SHOPS = preload('res://data/buildings/shops.tres')
const TRADES = [['麦穗面包房','山手洋菓子','日和烘焙','小麦工房'],['青空果蔬店','丸吉菜店','晨市青果','田野蔬果'],['白鸥洗衣房','日新洗衣','净衣工房','朝露干洗']]
static var _lots: Array = []

static func zone(p: Vector2) -> int:
	if p.x < TOWN.end.x: return HONMACHI
	var split = ESTATE.get_center()
	return 0 if p.x < ESTATE.position.x else 1+int(p.x >= split.x)+2*int(p.y >= split.y)

static func gates(section: int) -> Dictionary:
	if section == HONMACHI: return {}
	var c: Vector2 = CENTERS[section]
	return {'南门':c+Vector2.DOWN*HALF,'东门':c+Vector2.RIGHT*HALF,'北门':c+Vector2.UP*HALF,'西门':c+Vector2.LEFT*HALF,
		'西小门':c+Vector2(-HALF,-12),'东小门':c+Vector2(HALF,12)}

static func _add(section: int,kind: String,title: String,id: int,floors: int,center: Vector2,facing: Vector2,clerk := false,stall := {}):
	var footprint = Vector2(5,8) if kind == 'shop' else Vector2(10 if kind == 'villa' else 16,10)
	var size = footprint if facing.y else Vector2(footprint.y,footprint.x)
	var palette = (int(-center.x)+int(center.y))%4 if section == HONMACHI else section-1
	_lots.append({section=section,palette=posmod(palette,4),kind=kind,title=title,id=id,floors=floors,center=center,facing=facing,
		footprint=footprint,bounds=Rect2(center-size*.5,size),door=center+facing*(footprint.y*.5-1.5),clerk=clerk,stall=stall})

static func lots() -> Array:
	if _lots: return _lots
	var designs = {}
	for entry in SHOPS.entries: designs[entry.id] = entry
	for i in ORDER.size():
		var shop = designs[ORDER[i]]
		_add(0,'shop',shop.title,shop.id,shop.floors,Vector2(-12.5+5*i,-7.5),Vector2.DOWN)
	for section in range(1,5):
		var c: Vector2 = CENTERS[section]
		var name: String = ZONES[section].left(2)
		for wing in FLATS[section].size():
			var center = c+FLATS[section][wing]
			_add(section,'flat','%s%d栋1单元' % [name,wing+1],12+(wing+section+1)%8,[0,6,5,4,4][section],center,FRONTAGES[section][wing])
		for house in VILLAS[section].size():
			var front = Vector2.LEFT if section == 1 else Vector2.UP
			_add(section,'villa','%s别院%d号' % [name,house+1],6+(section+house)%3,2,c+VILLAS[section][house],front)
		var index = 0
		for front in FRONTS:
			for offset in SHOP_ROWS[int(front.x != 0)]:
				var center = c+front*(HALF+4)+front.orthogonal().abs()*offset* (-1 if front == Vector2.LEFT else 1)
				if section == 1 and front == Vector2.DOWN and ASAHI_COUNTERS.has(offset):
					var id = ASAHI_COUNTERS[offset]
					_add(section,'shop',designs[id].title,id,2,center,front,true)
				else:
					var stall = Catalog.ROWS[section][index]
					_add(section,'shop',stall.title,9,1,center,front,false,stall)
					index += 1
	_add(HONMACHI,'civic','鸣坂站',6,1,Vector2(-75,-44),Vector2.DOWN)
	_add(HONMACHI,'civic','鸣坂高中',6,2,Vector2(-114,-42),Vector2.DOWN)
	_add(HONMACHI,'civic','市立图书馆',7,2,Vector2(-96,-42),Vector2.DOWN)
	_add(HONMACHI,'civic','本町诊所',8,2,Vector2(-54,-42),Vector2.DOWN)
	_add(HONMACHI,'civic','河原町会所',6,1,Vector2(-60,34),Vector2.DOWN)
	_add(HONMACHI,'civic','西町工房',7,1,Vector2(-88,34),Vector2.DOWN)
	# Shoppers arrive from the station; deliveries use the lane behind the shops.
	for row in [['川口屋駅前',3,-84],['駅前茶房',0,-89],['星野音盤',1,-94],['本町青果',10,-61],['春野麵包',9,-56],['坂下洗衣',11,-51],['花日和',5,-46],['川風冰室',2,-41]]:
		_add(HONMACHI,'shop',row[0],row[1],2,Vector2(row[2],-8),Vector2.DOWN)
	var villa_index = 0
	for row in [['松风',-117,-14],['榎木',-105.5,-14],['山吹',-43,-23],['朝雾',-36,-42],['若松',-23,-23],['小川',-46,34],['青柳',-23,34],['南野',-33,-23],['松原',-35,34],['川岛',-23,-42]]:
		_add(HONMACHI,'villa',row[0]+'宅',6+villa_index%3,2,Vector2(row[1],row[2]),Vector2.DOWN)
		villa_index += 1
	for i in 2:
		_add(HONMACHI,'flat','本町%d栋1单元' % (i+1),12+i,3,Vector2(-92+i*34,-23),Vector2.DOWN)
	return _lots
