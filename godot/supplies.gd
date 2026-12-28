extends RefCounted

const Bag = preload('res://bag.gd')
enum { TREE, ROCK, GLASS, GRASS }
# The outer banks are picked from the path side, beyond the last plantable row.
const POINTS = [
	Vector2(2,4.4),Vector2(4,4.4),Vector2(6,4.4),Vector2(7.5,4.4),
	Vector2(7.78,-1.15),Vector2(7.8,-5.55),Vector2(6.1,-5.66),
	Vector2(4.7,-5.66),Vector2(2.35,-5.66)]
const KINDS = [TREE,ROCK,GLASS,GRASS,GRASS,TREE,ROCK,GRASS,GLASS]
const TITLES = ['砍伐松树','开采岩石','回收旧窗玻璃','割杂草作饲料']
const DROPS = [Bag.WOOD,Bag.STONE,Bag.GLASS,Bag.FEED]
const LABELS = ['木材','石材','玻璃','饲料']
signal changed
var day := 0
var depleted := {}
var last_success := false

func type_at(i: int) -> int:
	return KINDS[i]

func title(i: int) -> String:
	return TITLES[type_at(i)]

func nearest_available(kind: int,p: Vector2) -> int:
	var best := -1
	var distance := INF
	for i in POINTS.size():
		if KINDS[i] != kind or depleted.has(POINTS[i]): continue
		var d := p.distance_squared_to(POINTS[i])
		if d < distance:
			distance = d
			best = i
	return best

func remaining(kind: int) -> int:
	var count := 0
	for i in POINTS.size():
		if KINDS[i] == kind and not depleted.has(POINTS[i]): count += 1
	return count

func nearby(p: Vector2) -> int:
	var nearest := -1
	var distance := .88
	for i in POINTS.size():
		var d := p.distance_squared_to(POINTS[i])
		if d < distance and not depleted.has(POINTS[i]):
			nearest = i
			distance = d
	return nearest

func collect(bag, i: int) -> String:
	last_success = false
	if i < 0 or i >= POINTS.size(): return '请靠近采集点'
	if depleted.has(POINTS[i]): return '今天已采集，明天再来吧'
	var kind := type_at(i)
	var item: int = DROPS[kind]
	var before: int = bag.items[item]
	var result: String = bag.gather(kind)
	if bag.items[item] == before: return result
	last_success = true
	depleted[POINTS[i]] = true
	changed.emit()
	var tool: int = Bag.GATHER_TOOLS[kind]
	return '%s  ·  %s耐久 %d  ·  明日恢复' % [result,Bag.NAMES[tool],bag.items[tool]]

func new_day(next: int) -> bool:
	if next <= day: return false
	day = next
	var regrown := not depleted.is_empty()
	depleted.clear()
	last_success = false
	if regrown: changed.emit()
	return regrown

func snapshot() -> Dictionary:
	return {day=day,depleted=depleted.duplicate()}

func restore(data: Dictionary):
	day = data.day
	depleted = data.depleted.duplicate()
	last_success = false
	changed.emit()

func draw(art):
	for i in POINTS.size():
		var p: Vector2 = POINTS[i]
		var ready := not depleted.has(p)
		match type_at(i):
			TREE: _pine(art,p.x,p.y,ready)
			ROCK: _rock(art,p.x,p.y,ready)
			GLASS: _salvage(art,p.x,p.y,ready)
			GRASS: _grass(art,p.x,p.y,ready)

func _pine(art,x,z,ready):
	art.box(x,.14,z,.34,.28,.34,'704333')
	art.box(x,.29,z,.29,.025,.29,'efba77')
	art.box(x,.306,z,.17,.01,.17,'ca8849')
	for side in [-1,1]:
		art.box(x+.21*side,.065,z,.18,.13,.13,'925637')
		art.box(x,.06,z+.21*side,.13,.12,.18,'824837')
	if not ready: return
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
