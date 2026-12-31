extends RefCounted

const Paint = preload('res://wild_mines_art.gd')
static var RECIPES = preload('res://data/recipes/mountain.gd').sections.mines
const STOPS = {'南参道落枝坡':Vector2(4,11),'泉池砂洲':Vector2(-4,14),'东山采石场':Vector2(25,12),'西山旧矿洞':Vector2(-24,12)}
const GUIDE = ['碎石、树枝','细沙、砂砾、黏土','石材、花岗岩、青石、黏土','煤炭、铜矿、铁矿、金矿']
const START_X = [4,5,8,9]
const START_Z = [11,13,15]
const POND_X = [-4,-5,-6,-9]
const POND_Z = [14,15,16]
const LOOSE = ['碎石','树枝']
const BEDS = ['砂砾','黏土','细沙']
# Minimum grade, layers, material per layer. Each layer costs one tool use.
const VEINS = {
	'岩石':[0,3,3],'青石':[1,3,2],'花岗岩':[1,4,2],'煤炭':[1,4,3],
	'铜矿':[1,5,2],'铁矿':[1,5,2],'金矿':[2,3,1],'灵石':[2,3,1]
}
const NOTES = {
	'树枝':'随身手作可削成木棍。','碎石':'两块碎石和一根木棍能做石镐。',
	'岩石':'把石材送到切石台可制石砖。','铁矿':'熔炉炼铁，备三块铁锭做铁砧。',
	'铜矿':'熔炉炼铜，在铁砧上敲成铜件。','金矿':'金锭是神具制作台的材料。',
	'黏土':'与石材砌熔炉，或用陶窑烧瓦。','细沙':'用熔炉烧玻璃。',
	'煤炭':'在西山旧矿洞用石镐开采，可为熔炉供火。',
	'青石':'在东山采石场用石镐开采，也能取得石材。',
	'花岗岩':'在东山采石场用石镐开采，也能取得石材。',
	'灵石':'在里世界两处矿场用铁镐开采，入夜增产，采空后三夜再生。'
}
var data := {nodes={},floor={},walls={},spent={},pits={},seen={}}

func seed(w):
	data = {nodes={},floor={},walls={},spent={},pits={},seen={}}
	# The abandoned house uses ordinary recoverable building pieces, not a renewable loot point.
	var door = Vector3i(18,0,10)
	var cells = w.build._design(door,false,0)
	for k in cells:
		var parts = cells[k]
		if k==door: continue
		if k==door+Vector3i.FORWARD: parts[1]='箪笥'
		for layer in 3:
			if layer==2 and k.x==19: continue
			w.build._install(w,k,parts[layer],parts[3],w.height(k)+.1)
	w.build.data.boxes[door+Vector3i.FORWARD] = {'玻璃':2,'铁钉':3,'铜件':1}
	for side in 2:
		_yard(Vector3i(25,side,9),false)
		_yard(Vector3i(-24,side,9),true)
		for z in START_Z:
			for x in START_X:
				_put(Vector3i(x,side,z),LOOSE[(x+(z-11)/2)%2])
		for x in POND_X:
			for z in POND_Z:
				var k = Vector3i(x,side,z)
				if w.available(k): _put(k,BEDS[(z+x+9)%3])

func _put(k: Vector3i,id: String):
	data.nodes[k] = {id=id,left=VEINS[id][1] if id in VEINS else 1}

func _yard(center: Vector3i,cave: bool):
	# Keep the approach and the working face clear of forest and construction.
	for x in range(-3,4):
		for z in range(-4,4):
			var k = center+Vector3i(x,0,z)
			data.floor[k] = true
			if z == -4 or (absi(x)==3 and z<=1): data.walls[k] = true
	var ore = ['煤炭','铜矿','铁矿','金矿','铁矿','煤炭','铜矿','铁矿'] if cave else ['岩石','花岗岩','岩石','青石','岩石','花岗岩','岩石','岩石']
	if center.y:
		ore[1] = '灵石'
		ore[4] = '灵石'
	var spots = [Vector3i(-2,0,1),Vector3i(-2,0,-1),Vector3i(-2,0,-3),Vector3i(0,0,-3),Vector3i(2,0,-3),Vector3i(2,0,-1),Vector3i(2,0,1),Vector3i(-2,0,0)]
	for i in spots.size(): _put(center+spots[i],ore[i])
	if not cave:
		for i in 3: _put(center+Vector3i(i-3,0,2),BEDS[i])

func occupied(_w,k: Vector3i) -> bool:
	return k in data.nodes or k in data.floor

func blocks(w,p: Vector2,k=w.key(p)) -> bool:
	return k in data.walls or (k in data.nodes and data.nodes[k].id in VEINS and p.distance_squared_to(w.pos(k)) < .245)

func day(w):
	for k in data.spent.keys():
		var s = data.spent[k]
		if s.due > w.days: continue
		if s.id in BEDS and w.weather not in ['雨','雪']: continue
		if k not in data.floor and (not w.available(k) or w.water.paddy(k) or k in data.pits): continue
		if w.town.precinct.active and k == w.key(w.player): continue
		_put(k,s.id)
		data.spent.erase(k)

func _focus(w):
	var k = w.target()
	return k if k in data.nodes else w.near(data.nodes,1.55)

func _diggable(w,k: Vector3i) -> bool:
	return k not in data.pits and not w.water.paddy(k) and w.available(k)

func _label(w,k: Vector3i) -> String:
	var node = data.nodes[k]
	var id = node.id
	if id in LOOSE: return '拾取'+id
	if id in BEDS: return '挖取'+id+' · '+('木铲' if id=='细沙' else '石铲')
	return '开采%s · %s镐 · 余%d层' % [id,w.GRADES[VEINS[id][0]],node.left]

func prompt(w) -> String:
	var k = _focus(w)
	if k != null: return _label(w,k)
	if w.held.ends_with('铲') and _diggable(w,w.target()): return '掘取泥土'
	return ''

func interact(w) -> bool:
	var k = _focus(w)
	if k != null: w.say(_harvest(w,k))
	elif w.held.ends_with('铲'): w.say(_dig(w,w.target()))
	else: return false
	return true

func _dig(w,k: Vector3i) -> String:
	if k != w.target() or not _diggable(w,k): return '请选择未挖过的空地，避开山道、水田和建筑。'
	if not w.use_tool('铲',0,k): return '需要木铲或更好的铲子。'
	data.spent.erase(k)
	data.pits[k] = true
	w.water.data.levels[k] = w.height(k)-.24
	w.give('泥土',2)
	w.dirty()
	return '泥土 ×2　地面降低了 24 厘米，可在水系手帐中整平。'

func _harvest(w,k: Vector3i) -> String:
	if k not in data.nodes or k.y != int(w.other) or w.player.distance_squared_to(w.pos(k))>2.56: return '请走近矿层或拾取物。'
	var node = data.nodes[k]
	var id: String = node.id
	var amount = 3
	var also = ''
	if id in VEINS:
		var grade: int = VEINS[id][0]
		var tool: int = w.tool('镐')
		if not w.use_tool('镐',grade,k): return '开采%s至少需要%s镐。' % [id,w.GRADES[grade]]
		amount = VEINS[id][2]+maxi(0,tool-maxi(grade,1))
		if id=='灵石' and (w.hour>=19 or w.hour<5): amount += 1
		if id in ['青石','花岗岩']:
			w.give('石材',2)
			also = '　石材 ×2'
	elif id in BEDS:
		var grade = 0 if id=='细沙' else 1
		amount += maxi(0,w.tool('铲')-1)
		if not w.use_tool('铲',grade,k): return '挖取%s至少需要%s铲。' % [id,w.GRADES[grade]]
	else: w.animate_tool('gather',k)
	node.left -= 1
	if not node.left:
		data.nodes.erase(k)
		if id in LOOSE or id in BEDS or id=='灵石':
			data.spent[k] = {id=id,due=w.days+(3 if id=='灵石' else 2)}
	var item = '石材' if id=='岩石' else id
	w.give(item,amount)
	var message = '%s ×%d%s' % [item,amount,also]
	if id in VEINS: message += ('　余 %d 层' % node.left) if node.left else '　矿层已尽'
	if id not in data.seen:
		data.seen[id] = true
		if id in NOTES: message += '　'+NOTES[id]
	w.dirty(k)
	return message

func menu(w):
	if w.town.precinct.inside:
		w.say('请离开正殿再进山采集。')
		return
	var choices = {}
	var k = _focus(w)
	if k != null: choices[_label(w,k)] = _harvest.bind(w,k)
	var target = w.target()
	if _diggable(w,target): choices['挖取面前的泥土　·　木铲'] = _dig.bind(w,target)
	var i = 0
	for place in STOPS:
		var resources: String = GUIDE[i]
		if w.other and i>=2: resources += '、灵石'
		choices['步行至%s　·　%s' % [place,resources]] = w.town.minimap.guide.bind(place,STOPS[place])
		i += 1
	if not w.other: choices['步行至山腰旧民居　·　朝北翻找箪笥、回收旧屋'] = w.town.minimap.guide.bind('山腰旧民居',Vector2(18,10))
	choices['采掘笔记　·　已发现 %d 种' % data.seen.size()] = _notes.bind(w)
	w.menu('山野拾遗　·　'+('里世界' if w.other else '表世界'),choices,menu.bind(w))

func _notes(w):
	var hints = {
		'树枝削木棍，碎石组装石镐':'手作石镐：木棍 ×1、碎石 ×2。不需要工作台。',
		'东山采石场':'木镐采岩石，石镐采花岗岩和青石。三者均能取得石材。',
		'西山旧矿洞':'石镐采煤、铜和铁，铁镐采金。越好的镐产量越高。',
		'砂洲与陶土':'木铲挖泥土或细沙，石铲挖黏土或砂砾。采尽的砂土隔两天逢雨雪补充。',
		'御神镜后的矿脉':'穿过北山御神镜，重访两座矿场。灵石在入夜后增产，采空三夜后重新结晶。'
	}
	var choices = {}
	for title in hints: choices[title] = w.say.bind(hints[title])
	for id in data.seen:
		var remaining = 0
		for k in data.nodes:
			if k.y==int(w.other) and data.nodes[k].id==id: remaining += data.nodes[k].left
		choices['%s　·　本界尚存 %d 层' % [id,remaining]] = w.say.bind(NOTES.get(id,'在泉池砂洲或东山采石场用铲挖取。'))
	w.menu('采掘笔记',choices)

func draw(w,a,c: Vector2i):
	var side = int(w.other)
	for z in range(c.y*16,c.y*16+16):
		for x in range(c.x*16,c.x*16+16):
			var k = Vector3i(x,side,z)
			if k in data.floor and k not in data.walls:
				a.box(x,w.height(k)-.035,z,.996,.085,.996,'544e50' if x<0 else '8f7e68')
			if k in data.nodes:
				var r = data.nodes[k]
				var fraction = float(r.left)/VEINS[r.id][1] if r.id in VEINS else 1.0
				Paint.node(a,k,w.height(k),r.id,fraction)
			elif k in data.pits and not w.water.pond(k): Paint.soil(a,k,w.height(k))
	for x in [25,-24]:
		var k = Vector3i(x,side,9)
		if w.chunk(k)==c: Paint.yard(a,k,w.height(k),x<0)
