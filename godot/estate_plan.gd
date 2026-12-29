extends RefCounted

# Front vectors point out of the door. South-facing construction grids rotate
# about the lot center, so adjoining units still have independent stairs.
const ZONES = ['旧商街','朝日团地','青叶台','水岸町','樱庭里','鸣坂本町']
const HONMACHI = 5
const TOWN = Rect2(-144,-60,128,120)
const STATION = Vector2(-75,-35)
const HALF = 68
const PITCH = 164
const CENTERS = [Vector2.ZERO,Vector2(98,0),Vector2(262,0),Vector2(98,164),Vector2(262,164)]
const ESTATE = Rect2(16,-82,328,328)
const DISTRICT = Rect2(-144,-82,488,328)
const START = Vector2(98,71)
const SHOP_OFFSETS = [-15,-10,10,15,-50,-45,-35,-30,30,35,45,50]
const ORDER = [4,0,1,2,3,5]
const SHOPS = preload('res://data/buildings/shops.tres')
const FRONTS = [Vector2.DOWN,Vector2.RIGHT,Vector2.UP,Vector2.LEFT]
const SIDES = ['南','东','北','西']
const TRADES = [['麦穗面包房','山手洋菓子','日和烘焙','小麦工房'],['青空果蔬店','丸吉菜店','晨市青果','田野蔬果'],['白鸥洗衣房','日新洗衣','净衣工房','朝露干洗']]
static var _lots: Array = []

static func zone(p: Vector2) -> int:
	if p.x < TOWN.end.x: return HONMACHI
	return 0 if p.x < 16 else 1+int(p.x >= 180)+2*int(p.y >= 82)

static func gates(section: int) -> Dictionary:
	if section == HONMACHI: return {}
	var c: Vector2 = CENTERS[section]
	return {'南门':c+Vector2.DOWN*HALF,'东门':c+Vector2.RIGHT*HALF,'北门':c+Vector2.UP*HALF,'西门':c+Vector2.LEFT*HALF,
		'西小门':c+Vector2(-HALF,-54),'东小门':c+Vector2(HALF,54)}

static func _add(section: int,kind: String,title: String,id: int,floors: int,center: Vector2,facing: Vector2,clerk := false):
	var footprint = Vector2(5,8) if kind == 'shop' else Vector2(10 if kind == 'villa' else 16,10)
	var size = footprint if facing.y else Vector2(footprint.y,footprint.x)
	var palette = (int(-center.x)+int(center.y))%4 if section == HONMACHI else section-1
	_lots.append({section=section,palette=posmod(palette,4),kind=kind,title=title,id=id,floors=floors,center=center,facing=facing,
		footprint=footprint,bounds=Rect2(center-size*.5,size),door=center+facing*(footprint.y*.5-1.5),clerk=clerk})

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
		# Break each commercial street at the entrance and both corners.
		for side in 4:
			var front: Vector2 = FRONTS[side]
			for i in SHOP_OFFSETS.size():
				var trade = (i+side)%3
				var clerk = section == 1 and side == 0 and i < 3
				var title = designs[9+trade].title if clerk else name+SIDES[side]+'·'+TRADES[trade][i%4]
				var center = c+front*(HALF+4)+front.orthogonal()*SHOP_OFFSETS[i]
				_add(section,'shop',title,9+trade,2 if i%2 or clerk else 1,center,front,clerk)
		# Two parallel wings per row, each with three separate stair cores.
		var block = 0
		for z in [-18,18,-35,35,-52,52]:
			var front = Vector2.DOWN if z < 0 else Vector2.UP
			for wing in [-34,34]:
				block += 1
				for unit in 3:
					var title = '%s%d栋%d单元' % [name,block,unit+1]
					var center = c+Vector2(wing+(unit-1)*16,z)
					_add(section,'flat',title,12+(unit+block+section)%8,[0,6,5,4,4][section],center,front)
		_add(section,'villa',name+'别院1号',6+section%3,2,c+Vector2(51,62.5),Vector2.LEFT)
	_add(HONMACHI,'civic','鸣坂站',6,1,Vector2(-75,-44),Vector2.DOWN)
	_add(HONMACHI,'civic','鸣坂高中',6,2,Vector2(-125,-42),Vector2.DOWN)
	_add(HONMACHI,'civic','市立图书馆',7,2,Vector2(-99,-42),Vector2.DOWN)
	_add(HONMACHI,'civic','本町诊所',8,2,Vector2(-49,-42),Vector2.DOWN)
	_add(HONMACHI,'civic','河原町会所',6,1,Vector2(-58,35),Vector2.DOWN)
	_add(HONMACHI,'civic','西町工房',7,1,Vector2(-91,36),Vector2.DOWN)
	# Shoppers arrive from the station; deliveries use the lane behind the shops.
	for row in [['川口屋駅前',3,-84],['駅前茶房',0,-89],['星野音盤',1,-94],['本町青果',10,-61],['春野麵包',9,-56],['坂下洗衣',11,-51],['花日和',5,-46],['川風冰室',2,-41]]:
		_add(HONMACHI,'shop',row[0],row[1],2,Vector2(row[2],-8),Vector2.DOWN)
	for row in [['松风',-133,-15],['榎木',-116,-14],['山吹',-105.5,-14],['朝雾',-29,-41],['若松',-27,-16],['小川',-44,35],['青柳',-23,35],['南野',-62,52],['松原',-46,52],['川岛',-25,52]]:
		_add(HONMACHI,'villa',row[0]+'宅',6+_lots.size()%3,2,Vector2(row[1],row[2]),Vector2.DOWN if row[2]<50 else Vector2.UP)
	for i in 2:
		_add(HONMACHI,'flat','本町%d栋1单元' % (i+1),12+i,3,Vector2(-92+i*34,-23),Vector2.DOWN)
	return _lots
