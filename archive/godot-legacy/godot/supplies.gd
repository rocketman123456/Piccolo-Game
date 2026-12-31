extends RefCounted

const Bag = preload('res://bag.gd')
enum { TREE, ROCK, GLASS, GRASS }
var seed_site: Callable
var initial_points: Array
var kinds: Array
const TITLES = ['砍伐松树','开采岩石','回收旧窗玻璃','割杂草作饲料']
const DROPS = [Bag.WOOD,Bag.STONE,Bag.GLASS,Bag.FEED]
const LABELS = ['木材','石材','玻璃','饲料']
const SPROUT_DAY = 2
const SAPLING_DAY = 4
const MATURE_DAY = 6
const SEED_INTERVAL = 3
const STAGES = {0:'树桩',SPROUT_DAY:'嫩芽',SAPLING_DAY:'小树'}
signal changed
var day := 0
var points: Array
var depleted := {}
# Tree indices never move. Each growing tree stores its equivalent felling day.
var growing := {}
var removed := {}
var rng := RandomNumberGenerator.new()
var last_success := false

# Trunks and stone bases remain after harvest. Index by metre for route probes.
var obstacles := {}

func _init(layout := [],types := []):
	initial_points = layout
	kinds = types
	points = layout.duplicate()
	_rebuild_obstacles()

func _rebuild_obstacles():
	obstacles.clear()
	for i in points.size():
		if type_at(i) != GRASS and not removed.has(i): _add_obstacle(i)

func _add_obstacle(i: int):
	var half = Vector2(.36,.36) if type_at(i) == TREE else Vector2(.57,.44)
	var base = Rect2(points[i]-half,half*2)
	for x in range(floori(base.position.x),floori(base.end.x)+1):
		for z in range(floori(base.position.y),floori(base.end.y)+1):
			obstacles.get_or_add(Vector2i(x,z),[]).append(base)

func blocked(p: Vector2,from: Vector2) -> bool:
	var bases = obstacles.get(Vector2i(p.floor()))
	if not bases: return false
	for base in bases:
		if not base.has_point(p): continue
		# Players saved on top of an old bank can still walk out.
		if not base.has_point(from) or p.distance_squared_to(base.get_center()) <= from.distance_squared_to(base.get_center()): return true
	return false

func type_at(i: int) -> int:
	return kinds[i] if i < kinds.size() else TREE

func available(i: int) -> bool:
	return i >= 0 and i < points.size() and not removed.has(i) and not growing.has(i) and not depleted.has(points[i])

func total(kind: int) -> int:
	var initial := kinds.count(kind)
	return initial+points.size()-initial_points.size()-removed.size() if kind == TREE else initial

func stage(i: int) -> int:
	if not growing.has(i): return MATURE_DAY
	var age: int = day-growing[i]
	if age >= SAPLING_DAY: return SAPLING_DAY
	return SPROUT_DAY if age >= SPROUT_DAY else 0

func title(i: int) -> String:
	if growing.has(i):
		var label = STAGES[stage(i)]
		return '%s · %d 天后成熟 · 处理树根' % [label,MATURE_DAY-day+growing[i]]
	return TITLES[type_at(i)]

func nearest_available(kind: int,p: Vector2) -> int:
	var best := -1
	var distance := INF
	for i in points.size():
		if type_at(i) != kind or not available(i): continue
		var d := p.distance_squared_to(points[i])
		if d < distance:
			distance = d
			best = i
	return best

func remaining(kind: int) -> int:
	if kind == TREE: return total(TREE)-growing.size()
	var count := 0
	for i in kinds.size():
		if kinds[i] == kind and not depleted.has(points[i]): count += 1
	return count

func nearby(p: Vector2) -> int:
	var nearest := -1
	var distance := .88
	for i in points.size():
		var d := p.distance_squared_to(points[i])
		if d < distance and available(i):
			nearest = i
			distance = d
	return nearest

func root_nearby(p: Vector2) -> int:
	for i in growing:
		if p.distance_squared_to(points[i]) < .88: return i
	return -1

func uproot(bag,i: int) -> String:
	last_success = false
	if not growing.has(i): return '树根已变化'
	var reason = bag.requirement('gather',TREE)
	if reason: return reason
	bag.wear(Bag.AXE)
	growing.erase(i)
	removed[i] = true
	_rebuild_obstacles()
	last_success = true
	changed.emit()
	return '已砍掉树根 · 此处不再生长'

func collect(bag, i: int) -> String:
	last_success = false
	if i < 0 or i >= points.size() or removed.has(i): return '请靠近采集点'
	if growing.has(i): return '松树尚未成熟'
	if depleted.has(points[i]): return '今天已采集，明天再来吧'
	var kind := type_at(i)
	var item: int = DROPS[kind]
	var before: int = bag.items[item]
	var result: String = bag.gather(kind)
	if bag.items[item] == before: return result
	last_success = true
	if kind == TREE: growing[i] = day
	else: depleted[points[i]] = true
	changed.emit()
	var tool: int = Bag.GATHER_TOOLS[kind]
	var recovery = '留根 6 天后长成' if kind == TREE else '明日恢复'
	return '%s  ·  %s耐久 %d  ·  %s' % [result,Bag.NAMES[tool],bag.items[tool],recovery]

func new_day(next: int,player := Vector2.INF) -> bool:
	if next <= day: return false
	var regrown := not depleted.is_empty()
	depleted.clear()
	last_success = false
	while day < next:
		day += 1
		for i in growing.keys():
			match day-growing[i]:
				SPROUT_DAY,SAPLING_DAY: regrown = true
				MATURE_DAY:
					growing.erase(i)
					regrown = true
		if seed_site.is_valid() and day%SEED_INTERVAL == 0 and seed_site.call(player): regrown = true
	if regrown: changed.emit()
	return regrown

func snapshot() -> Dictionary:
	return {day=day,depleted=depleted.duplicate(),growing=growing.duplicate(),removed=removed.duplicate(),seeded=points.slice(initial_points.size())}

func restore(data: Dictionary):
	day = data.day
	depleted = data.depleted.duplicate()
	points = initial_points.duplicate()
	points.append_array(data.get('seeded',[]))
	growing = data.get('growing',{}).duplicate()
	removed = data.get('removed',{}).duplicate()
	if not data.has('growing'):
		for i in initial_points.size():
			if kinds[i] == TREE and depleted.erase(initial_points[i]): growing[i] = day
	_rebuild_obstacles()
	last_success = false
	changed.emit()

func draw(art):
	for i in points.size():
		if removed.has(i): continue
		var p: Vector2 = points[i]
		var ready := not depleted.has(p)
		match type_at(i):
			TREE: _pine(art,p.x,p.y,stage(i))
			ROCK: _rock(art,p.x,p.y,ready)
			GLASS: _salvage(art,p.x,p.y,ready)
			GRASS: _grass(art,p.x,p.y,ready)

func _pine(art,x,z,age):
	art.box(x,.14,z,.34,.28,.34,'704333')
	art.box(x,.29,z,.29,.025,.29,'efba77')
	art.box(x,.306,z,.17,.01,.17,'ca8849')
	for side in [-1,1]:
		art.box(x+.21*side,.065,z,.18,.13,.13,'925637')
		art.box(x,.06,z+.21*side,.13,.12,.18,'824837')
	if age == 0: return
	if age == SPROUT_DAY:
		art.box(x,.44,z,.06,.27,.06,'679349')
		art.box(x-.09,.5,z,.18,.08,.12,'81bb48')
		art.box(x+.08,.57,z,.16,.09,.14,'c4dc64')
		return
	if age == SAPLING_DAY:
		art.box(x,.5,z,.14,.4,.14,'925637')
		art.box(x,.73,z,.72,.23,.62,'397650')
		art.box(x,.91,z,.48,.21,.48,'67a052')
		art.box(x,1.08,z,.25,.15,.25,'b4cd64')
		return
	art.box(x,.64,z,.28,.79,.28,'925637')
	art.box(x,.52,z,.3,.09,.3,'efc67a')
	for j in 4:
		var width = 1.16-.24*j
		var y = .94+.32*j
		art.box(x,y,z,width,.34,width*.78,'235344' if j < 2 else '448354')
		art.box(x,y+.065,z,width*.74,.27,width,'397650' if j < 2 else '67a052')
		art.box(x,y+.19,z,width*.85,.09,width*.82,'76a94e' if j < 3 else 'b4cd64')

func _rock(art,x,z,ready):
	art.box(x,.06,z,.82,.12,.58,'706961')
	art.box(x-.35,.10,z+.21,.28,.2,.23,'929691')
	art.box(x+.33,.09,z-.21,.23,.18,.3,'767f85')
	if not ready: return
	art.box(x,.29,z,.72,.48,.6,'78818a')
	art.box(x-.05,.54,z-.04,.53,.18,.49,'adb4ac')
	art.box(x+.27,.23,z+.14,.37,.33,.42,'939ea6')
	art.box(x-.16,.64,z-.1,.19,.04,.15,'dbe0cc')
	art.box(x-.14,.34,z+.31,.1,.25,.03,'c4d3ca')

func _salvage(art,x,z,ready):
	art.box(x,.06,z,.83,.12,.5,'69483b')
	for side in [-1,1]: art.box(x,.17,z+side*.24,.86,.18,.06,'ae7049')
	if not ready: return
	for j in 3:
		var h = .72-.14*j
		var px = x-.08+.08*j
		var pz = z-.14+.14*j
		art.box(px,.12+h*.5,pz,.55,h,.055,'67b8bc' if j%2 else '90d4ca')
		for side in [-1,1]: art.box(px+.29*side,.12+h*.5,pz,.06,h,.08,'87513d')
		art.box(px,.12+h,pz,.64,.05,.09,'d69662')
		art.box(px-.17,h+.025,pz,.13,.045,.061,'e3fff3')

func _grass(art,x,z,ready):
	art.box(x,.04,z,.69,.08,.46,'748444')
	for j in 9:
		var px = x-.27+.27*(j%3)
		var pz = z-.18+.18*(j/3)
		var h = .36+.06*(j*3%5) if ready else .11
		art.box(px,h*.5,pz,.055,h,.055,'44793b')
		if not ready: continue
		art.box(px-.07,h*.54,pz,.14,.09,.07,'669736')
		art.box(px+.06,h*.67,pz,.13,.11,.06,'a2c550')
		art.box(px,h,pz,.09,.16,.08,'ffdc78' if j%2 else 'd7e974')
