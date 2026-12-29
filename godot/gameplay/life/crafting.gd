extends RefCounted

const Bag = preload('res://bag.gd')
const Cabin = preload('res://cabin.gd')
const Supplies = preload('res://supplies.gd')
const DESK = Vector2(2.5,-3.35)
static var STATIONS := []
static var UPGRADES := []
static var PARTS = preload('res://data/recipes/town_parts.tres').workshop()
static var GEAR = preload('res://data/recipes/town_gear.tres').workshop()
static var FARM = preload('res://data/recipes/town_farm.tres').workshop()

static func _static_init():
	for station in preload('res://data/recipes/workshop.tres').entries:
		if not STATIONS.is_empty(): UPGRADES.append(station.cost)
		STATIONS.append(station.label)
var level := 0

func near(town) -> bool:
	return not town.precinct.active and not town.mystery and town.player.distance_squared_to(DESK) <= 1.05*1.05

func blocked(p: Vector2,from: Vector2) -> bool:
	var d = (p-DESK).abs()
	return d.x < .72 and d.y < .43 and d.length_squared() <= from.distance_squared_to(DESK)

func title() -> String:
	return STATIONS[level] if level else '工作台用地 · 可手作搭建'

func draw(a):
	var x = DESK.x
	var z = DESK.y
	for side in [-1,1]:
		for end in [-1,1]: a.box(x+side*.48,.34,z+end*.22,.1,.68,.1,'714634')
	a.box(x,.68,z,1.21,.12,.61,'b77947')
	a.box(x,.51,z+.26,1.02,.24,.07,'543933')
	a.sign_text('工 房' if not level else '工 房 · %d' % level,Vector3(x,.51,z+.303),.15)
	a.box(x-.22,.75,z,.52,.02,.37,'e7d3a5')
	if level >= 1:
		a.box(x+.29,.8,z,.38,.12,.15,'cf9352')
		a.box(x+.4,.88,z,.09,.08,.27,'606670')
	if level >= 2:
		a.box(x-.32,.83,z,.42,.16,.32,'818993')
		for side in [-1,1]: a.box(x-.32+side*.18,.94,z,.07,.14,.32,'50556a')
	if level >= 3:
		for side in [-1,1]: a.box(x+side*.51,1,z-.25,.07,.61,.08,'774231')
		a.box(x,1.29,z-.25,1.17,.08,.22,'ce9256')
		for i in 4: a.box(x-.33+i*.22,1.13,z-.22,.06,.26,.07,'bbced2')

func _pay(town,cost: Dictionary,outputs: Dictionary) -> String:
	var bag = town.bag
	var carried = {}
	for id in cost:
		carried[id] = mini(cost[id],bag.carried.available(id))
		var missing = cost[id]-carried[id]
		if missing and (not near(town) or Bag.Chest.category(id) != 3 or bag.storage.available(id) < missing):
			return '缺少未锁定的'+Bag.NAMES[id]
	if not bag.trade(carried,outputs): return '背包没有空间存放成品'
	for id in cost:
		if cost[id] > carried[id]: bag.storage.remove(id,cost[id]-carried[id])
	town.autosave_due = true
	return ''

func upgrade(town) -> String:
	if level == UPGRADES.size(): return '已达最高级'
	if not near(town): return '请到北山田地北侧的工作台'
	var error = _pay(town,UPGRADES[level],{})
	if error: return error
	level += 1
	town.refresh_life()
	return '建成'+title()

func make(town,recipe: Array) -> String:
	if recipe[0] and (level < recipe[0] or not near(town)): return '需要在'+STATIONS[recipe[0]]+'或更高等级工作台旁制作'
	var id: int = recipe[2]
	var error = _pay(town,recipe[1],{id:recipe[3]})
	if error: return error
	var text = '制成 %s×%d' % [Bag.NAMES[id],recipe[3]]
	if id in Bag.PANELS:
		town.cabin.finishes[Cabin.WALL] = Cabin.PANEL_START+Bag.PANELS.find(id)
		text += ' · 已选作墙体材质，四格一米'
	return text

func _page(town,recipes: Array):
	var options = {}
	for r in recipes:
		var label = '%s×%d　·　%s　·　' % [Bag.NAMES[r[2]],r[3],STATIONS[r[0]]]
		var items = []
		for id in r[1]:
			var n = town.bag.carried.available(id)
			if near(town) and Bag.Chest.category(id) == 3: n += town.bag.storage.available(id)
			items.append('%s %d/%d' % [Bag.NAMES[id],n,r[1][id]])
		options[label+'  '.join(items)] = make.bind(town,r)
	town.menu('配方簿 · 未锁定 / 所需　·　'+('建材可取储物箱' if near(town) else '仅随身材料'),options,_page.bind(town,recipes))

func _housing(town):
	var options = {}
	var c = town.cabin
	for id in town.bag.plans:
		var piece = c.preview(id-Bag.BOARD)
		var cost = c.price(piece)
		var inputs = {}
		for i in 3: inputs[Bag.MATERIALS[i]] = cost[i]
		for i in 2: inputs[Bag.PANELS[i]] = c.panel_price(piece)[i]
		var label = '%s　·　%d×%d 格　·　' % [Bag.NAMES[id],piece.rect.size.x,piece.rect.size.y]
		options[label+town.life._list(inputs)] = _place.bind(town,id)
	town.menu('宅地现场制作 · 选定后放置扣料，尺寸与材质可调',options)

func _place(town,id: int):
	if not town.cabin.lot_bounds.has_point(town.player):
		town.minimap.guide('宅地',town.cabin.lot_bounds.get_center())
		town.tell('前往宅地，到达后从配方簿选择构件')
		return
	town.build(KEY_B)
	town.bag.equip(town.bag.find_slot(id))
	town.hotbar.stage = 0
	town.hotbar.tool = 0
	town.hotbar.choices = []
	town.selection_changed()

func _route(town):
	if town.precinct.active:
		if town.precinct.inside: return '请先从正门出殿'
		if town.precinct.other: return '请先到山顶照镜返回表世界'
		town.precinct._walk(town,'北山山道')
		town.precinct.interact(town)
	town.farm.clear_selection()
	town.minimap.guide('工作台',DESK)
	return ''

func _production(town):
	var f = town.farm.facilities
	var options = {'作物 · 选种后在湿润耕地播种':f._guide.bind(town),
		'鸡蛋 / 牛奶 · 领养、喂饲料、次日收取':town.life.pasture.menu.bind(town),
		'蜂蜜 / 干菜 / 肥料 / 种子 · 蜂箱、晒架、堆肥、育苗':f.menu.bind(town,-1)}
	for i in Supplies.DROPS.size():
		var label = Supplies.LABELS[i]+' · '+Supplies.TITLES[i]
		options[label] = _gather.bind(town,i)
	town.menu('生产与采集 · 选择来源',options)

func _gather(town,i: int) -> String:
	var index = town.supplies.nearest_available(i,town.player)
	if index < 0: return '暂无成熟松树 · 留根 6 天后长成，杉林也会自然长苗' if i == Supplies.TREE else '今天已采尽，明日恢复'
	town.minimap.guide(Supplies.LABELS[i],town.supplies.points[index])
	return ''

func menu(town):
	var options = {'建材 · 木板、石砖、玻璃与预制墙':_page.bind(town,PARTS),
		'工具与工作服':_page.bind(town,GEAR),'饲料与肥料':_page.bind(town,FARM),
		'烹饪 · 随身、燃气灶、御厨房与发酵缸':town.life.kitchen.menu.bind(town)}
	if not near(town): options['前往北山工作台 · 田北储物箱西侧'] = _route.bind(town)
	if level < UPGRADES.size():
		options['搭建'+STATIONS[level+1]+' · '+town.life._list(UPGRADES[level])] = upgrade.bind(town)
	if town.precinct.active and town.cabin.lot_bounds.has_point(town.player):
		options['神社 · 全部构件、家具与庭院'] = _housing.bind(town)
	if not town.precinct.active:
		options['住宅 · 全部构件、家具与庭院'] = _housing.bind(town)
		options['农场设施 · 建造与扩田'] = town.farm.facilities._plans.bind(town)
		options['生产 · 采集、种植、加工与畜牧'] = _production.bind(town)
	town.menu('配方簿 · '+title(),options,menu.bind(town))
