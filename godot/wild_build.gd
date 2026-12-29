extends RefCounted

const Joinery = preload('res://wild_joinery.gd')
const Art = preload('res://art.gd')
const DIR = [Vector3i.BACK,Vector3i.RIGHT,Vector3i.FORWARD,Vector3i.LEFT]
const FACE = ['南','东','北','西']
const FLOORS = ['木地板','榻榻米','石地板','缘侧','木桥','石板路','碎石路','木楼梯','石阶']
const STAIRS = ['木楼梯','石阶']
const ROOFS = ['茅草屋顶','瓦屋顶','铜屋顶']
const POSTS = ['木柱','石柱','木墙','石墙','白灰墙','格子窗','障子窗','拉门','木门','朱柱']
const DOORS = ['木门','拉门','栅栏门']
const LIGHTS = ['火把','行灯','石灯笼','提灯','灵灯']
const CHESTS = ['木箱','箪笥','书架']
const LINK = 3
const ROOMS = ['木地板','榻榻米','石地板','缘侧']
const OPEN = ['鸟居','注连绳','座垫','被褥','鸡舍','牛棚','马厩','宠物窝']
const PLACES = FLOORS+ROOFS+POSTS+LIGHTS+CHESTS+['栅栏门','木栅栏','竹篱','木栏杆','朱栏杆','矮桌','木椅','座垫','被褥','屏风','花瓶','鸟居','注连绳','赛钱箱','神龛','手水钵','鸡舍','牛棚','马厩','宠物窝','稻草人']
static var RECIPES = preload('res://data/recipes/mountain.gd').sections.build

var data := {sites={},floors={},roofs={},heights={},turns={},open={},off={},boxes={},plans={},reserved={},rotation=0}
var sites: Dictionary:
	get: return data.sites
var catalog := {}
var carpentry = Joinery.new()

func seed(w):
	for key in data:
		if data[key] is Dictionary: data[key].clear()
	data.rotation = 0
	catalog.clear()
	for system in w.systems:
		for id in system.get_script().get_script_constant_map().get('PLACES',[]): catalog[id] = true

func occupied(_w,k: Vector3i) -> bool:
	return k in sites or k in data.floors or k in data.roofs or k in data.reserved

func has_at(k: Vector3i,id: String) -> bool:
	return sites.get(k)==id or data.floors.get(k)==id or data.roofs.get(k)==id

func near(k: Vector3i,id: String,radius: float = 3.) -> bool:
	var r = floori(radius)
	for x in range(-r,r+1):
		for z in range(-r,r+1):
			if x*x+z*z<=radius*radius and has_at(k+Vector3i(x,0,z),id): return true
	return false

func ground(p: Vector2,other: bool) -> float:
	var k = Vector3i(roundi(p.x),int(other),roundi(p.y))
	if not k in data.floors: return -INF
	var y: float = data.heights[k]
	if data.floors[k] in STAIRS:
		var d = DIR[data.turns[k][0]]
		var t = (p.x-k.x)*d.x+(p.y-k.z)*d.z
		y += .2*clampi(floori((.5-t)*5),0,4)
	return y

func blocks(w,p: Vector2) -> bool:
	var k = w.key(p)
	var id = sites.get(k)
	if id==null or id in OPEN or k in data.open: return false
	var d = (p-w.pos(k)).abs()
	# Full footprints at fence corners keep livestock from cutting between perpendicular runs.
	if id in ['木栏杆','朱栏杆','竹篱','木栅栏','栅栏门']: return true
	if id in DOORS or id in ['木墙','石墙','白灰墙','格子窗','障子窗','屏风']:
		return (d.x if data.turns[k][1]%2 else d.y)<.23
	return maxf(d.x,d.y)<(.25 if id in LIGHTS or id in ['木柱','朱柱','石柱'] else .48)

func _layer(id):
	if id in FLOORS: return data.floors
	if id in ROOFS: return data.roofs
	return sites

func _level(id) -> int:
	return 0 if id in FLOORS else (2 if id in ROOFS else 1)

func _limits(w,k) -> Vector2:
	var h: float = w.height(k)
	var low = h
	var high = h
	for d in DIR:
		var edge = (h+w.height(k+d))*.5
		low = minf(low,edge)
		high = maxf(high,edge)
	for x in [-1,1]:
		for z in [-1,1]:
			var corner = w.terrain_height(w.pos(k)+Vector2(x,z)*.5)
			low = minf(low,corner)
			high = maxf(high,corner)
	return Vector2(low,high)

func _base(w,k,id) -> float:
	if id in STAIRS:
		var d = DIR[data.turns[k][0] if k in data.floors else data.rotation]
		var foot = (w.height(k)+w.height(k+d))*.5
		var head = (w.height(k)+w.height(k-d))*.5
		return maxf(foot,head-.8)+.12
	var high = _limits(w,k).y
	if id=='木桥': return maxf(high+.22,w.water.surface(w,k)+.2) if w.water.pond(k) else high+.22
	return high+(.1 if id in FLOORS else .01)

func _support(k,y,skip=null) -> bool:
	for x in range(-1,2):
		for z in range(-1,2):
			var p = k+Vector3i(x,0,z)
			if p!=skip and sites.get(p) in POSTS and absf(data.heights[p]-y)<=.35: return true
	return false

func _check(w,k,id) -> String:
	if not id in catalog: return '这不是可放置的物件'
	if k.y!=int(w.other) or w.town.precinct.inside or not w.valid(k): return '请避开参道、正殿与地标'
	if k in data.reserved: return '此处已有蓝图'
	if k in _layer(id) or (id in FLOORS and occupied(w,k)): return '这一层已经有物件了'
	if w.water.paddy(k): return '请避开水田'
	if id=='木桥' and w.water.pond(k):
		if w.water.blocks(w,w.pos(k)): return '水工设施挡住了桥面'
		for system in w.systems:
			if system!=w.water and system.has_method('occupied') and system.occupied(w,k): return '桥位已有物件'
	elif not occupied(w,k) and not w.available(k): return '请先清理此地'
	if id in ROOFS:
		var y = data.heights[k] if k in data.heights else _base(w,k,id)
		if not _support(k,y): return '屋顶下方或邻格需要同高的柱子、墙或门窗'
		return ''
	if data.floors.get(k) in STAIRS: return '请勿在台阶上摆放物件'
	if id not in FLOORS and id not in OPEN and w.key(w.player)==k: return '请先走出施工格'
	if k in data.floors: return ''
	if id in STAIRS:
		var front = DIR[data.rotation]
		var rise = w.height(k-front)-w.height(k+front)
		if rise<-.1 or rise>3.: return '旋转楼梯，让正面朝向下坡，或整平陡坡'
		if absf(w.height(k+DIR[(data.rotation+1)%4])-w.height(k+DIR[(data.rotation+3)%4]))>1.: return '楼梯两侧高差过大'
	else:
		var limits = _limits(w,k)
		if limits.y-limits.x>(3. if id=='木桥' else .96): return '坡度太大，请先用铲整平或铺设楼梯'
	return ''

func _install(w,k,id,turn,y):
	_layer(id)[k] = id
	data.turns.get_or_add(k,[0,0,0])[_level(id)] = turn
	data.heights[k] = y
	if id in CHESTS: data.boxes[k] = {}
	if id in w.beasts.PLACES: w.beasts.placed(k,id)

func place(w,k: Vector3i,id: String) -> String:
	var reason = _check(w,k,id)
	if reason: return reason
	if not w.take(id): return '请先制作'+id
	var y = data.heights[k] if k in data.heights else _base(w,k,id)
	_install(w,k,id,data.rotation,y)
	w.dirty()
	return '放置了'+id

func remove(w,k: Vector3i,id: String='') -> String:
	if not id: id = sites.get(k,data.roofs.get(k,data.floors.get(k,'')))
	if not id or not has_at(k,id): return '没有可拆物件'
	if id in FLOORS and (k in sites or k in data.roofs): return '请先收走上方物件'
	if id in FLOORS and w.key(w.player)==k: return '请先离开脚下的地板'
	if id in POSTS:
		for x in range(-1,2):
			for z in range(-1,2):
				var p = k+Vector3i(x,0,z)
				if p in data.roofs and not _support(p,data.heights[p],k): return '请先拆下失去支撑的屋顶'
	if id in w.forge.PLACES and w.forge.busy(k): return '请先等待加工完成'
	if id in CHESTS and data.boxes[k]: return '请先取出收纳物品'
	var refund = id
	if id in w.beasts.PLACES:
		if id=='蜂箱' and w.beasts.data.hives[k].honey: return '请先收取蜂蜜'
		if k in w.beasts.data.stations:
			var n = w.beasts.data.stations[k].amount
			if id=='干草堆' and n!=5:
				refund = ''
				if n: w.give('牧草',n)
			elif id=='饲料槽' and n: w.give('饲料',n)
			elif id=='饮水槽' and n>=4: w.give('清水',floori(n/4.))
		w.beasts.removed(k,id)
	_layer(id).erase(k)
	if _level(id)==1:
		data.boxes.erase(k)
		data.open.erase(k)
		data.off.erase(k)
	if not occupied(w,k):
		data.turns.erase(k)
		data.heights.erase(k)
	if refund: w.give(refund)
	w.dirty()
	return '已收回'+refund if refund else '拆散草堆，剩余牧草已收回'

func _rotate(w,k=null,id='') -> String:
	if k==null:
		data.rotation = (data.rotation+1)%4
		return '下次放置朝'+FACE[data.rotation]
	if id in DOORS and w.key(w.player)==k: return '请先离开门口'
	var turns = data.turns[k]
	var layer = _level(id)
	turns[layer] = (turns[layer]+1)%4
	w.dirty()
	return id+'朝'+FACE[turns[layer]]

func _toggle(w,k,id) -> String:
	if id in DOORS and k in data.open and w.key(w.player)==k: return '请先离开门口'
	var group = data.open if id in DOORS else data.off
	if not group.erase(k): group[k] = true
	w.dirty()
	return id+('已开启' if (k in group)==(id in DOORS) else '已关闭')

# 由近至远，同距按坐标排序，不依赖存档分页顺序。
func stores(k: Vector3i) -> Array:
	var boxes = []
	if not data.boxes: return boxes
	for z in range(-LINK,LINK+1):
		for x in range(-LINK,LINK+1):
			var p = k+Vector3i(x,0,z)
			if x*x+z*z>LINK*LINK or p not in data.boxes: continue
			var i = boxes.size()
			while i and k.distance_squared_to(boxes[i-1])>x*x+z*z: i -= 1
			boxes.insert(i,p)
	return boxes

func stock(w,boxes,id) -> int:
	var n = w.count(id)
	for p in boxes: n += data.boxes[p].get(id,0)
	return n

func _transfer(w,k,id,n: int) -> String:
	var box = data.boxes[k]
	if n>0:
		if id in w.durability: return '用过的工具请随身保管'
		if not w.take(id,n): return '携带数量不足'
	else:
		if box.get(id,0)<-n: return '收纳数量不足'
		w.give(id,-n)
	box[id] = box.get(id,0)+n
	if not box[id]: box.erase(id)
	return '%s%s × %d' % ['存入' if n>0 else '取回',id,absi(n)]

func _storage(w,k):
	var options = {}
	for direction in [-1,1]:
		var group = w.items if direction>0 else data.boxes[k]
		var verb = '存入' if direction>0 else '取回'
		for id in group:
			options[verb+id+' × 1'] = _transfer.bind(w,k,id,direction)
			if group[id]>1: options['%s%s × %d' % [verb,id,group[id]]] = _transfer.bind(w,k,id,direction*group[id])
	var title = '%s　·　%d 格内工房优先取料，成品送最近箱'%[sites[k],LINK]
	if options: w.menu(title,options,_storage.bind(w,k))
	else: w.say(title+'　·　空空如也')

# The anchor is the entrance. Rooms extend backwards from it, in local metres.
func _design(k,shrine: bool,turn: int) -> Dictionary:
	var front = DIR[turn]
	var right = DIR[(turn+1)%4]
	var cells = {}
	for depth in 3:
		for x in range(-1,2):
			var wall = ''
			var side = 0
			if depth==0:
				wall = ('朱柱' if x else '注连绳') if shrine else ('白灰墙' if x else '拉门')
			elif depth==2: wall = ('朱柱' if x else '神龛') if shrine else ('木墙' if x else '障子窗')
			elif x:
				wall = '朱栏杆' if shrine else '障子窗'
				side = x
			var floor_id = '缘侧' if shrine else ('榻榻米' if not x else '木地板')
			cells[k+right*x-front*depth] = [floor_id,wall,'铜屋顶' if shrine else '瓦屋顶',posmod(turn+side,4)]
	return cells

func _plan(w,k,shrine: bool) -> String:
	if w.town.precinct.inside: return '请在户外施工'
	var design = _design(k,shrine,data.rotation)
	var top = -INF
	var low = INF
	var cost = {}
	for p in design:
		if not w.available(p) or w.water.paddy(p): return '请清空入口向内的三乘三地块（%d，%d）' % [p.x,p.z]
		var limits = _limits(w,p)
		top = maxf(top,limits.y)
		low = minf(low,limits.x)
		for layer in 3:
			var id = design[p][layer]
			if id: cost[id] = cost.get(id,0)+1
	if top-low>1.15: return '地基落差超过一米，请先用铲整平'
	data.plans[k] = {name='山间小社' if shrine else '和风小屋',cells=design,cost=cost,paid={},turn=data.rotation,y=top+.15}
	for p in design: data.reserved[p] = k
	w.dirty()
	return '已标出蓝图，靠近按调查分批交付构件'

func _clear_plan(w,k):
	for p in data.plans[k].cells: data.reserved.erase(p)
	data.plans.erase(k)
	w.dirty()

func _cancel(w,k) -> String:
	for id in data.plans[k].paid: w.give(id,data.plans[k].paid[id])
	_clear_plan(w,k)
	return '蓝图撤销，已返还全部构件'

func _supply(w,k,only='') -> String:
	var plan = data.plans[k]
	var count = 0
	var left = 0
	for id in plan.cost:
		var need = plan.cost[id]-plan.paid.get(id,0)
		if not only or only==id:
			var n = mini(need,w.count(id))
			if n:
				w.take(id,n)
				plan.paid[id] = plan.paid.get(id,0)+n
				count += n
				need -= n
		left += need
	if count: w.dirty()
	if left: return '已交付 %d 件，还需 %d 件' % [count,left] if count else '请先制作所需构件'
	var player = w.key(w.player)
	if player in plan.cells and plan.cells[player][1]: return '材料齐备，请离开墙柱和入口再竣工'
	for p in plan.cells:
		var cell = plan.cells[p]
		for layer in 3:
			if cell[layer]: _install(w,p,cell[layer],cell[3] if layer==1 else plan.turn,plan.y)
	_clear_plan(w,k)
	return plan.name+'竣工，构件可单独调整'

func _project(w,k):
	if not k in data.plans:
		menu(w)
		return
	var plan = data.plans[k]
	var options = {'交付背包中的构件 / 竣工':_supply.bind(w,k)}
	for id in plan.cost:
		options['%s　%d / %d　持有 %d' % [id,plan.paid.get(id,0),plan.cost[id],w.count(id)]] = _supply.bind(w,k,id)
	options['撤销蓝图　·　取回全部构件'] = _cancel.bind(w,k)
	w.menu(plan.name+'　·　交付构件',options,_project.bind(w,k))

func _action(w,k,id) -> Callable:
	if id in DOORS or id in LIGHTS: return _toggle.bind(w,k,id)
	if id in CHESTS: return _storage.bind(w,k)
	if id in w.forge.PLACES: return w.forge.station.bind(w,k,id)
	if id in w.beasts.PLACES or id in ['鸡舍','牛棚','马厩','宠物窝']: return w.beasts.menu.bind(w)
	if id=='被褥': return _bed.bind(w,k)
	if id=='手水钵': return _wash.bind(w)
	if id in ['神龛','赛钱箱']: return _pray.bind(w)
	return Callable()

func _room(k: Vector3i) -> bool:
	return sites.get(k)=='被褥' and data.floors.get(k) in ROOMS and k in data.roofs and _support(k,data.heights[k])

func sheltered(w) -> bool:
	var precinct = w.town.precinct
	if not precinct.active or precinct.inside or w.town.mystery: return false
	var target = w.target()
	if sites.get(target)=='被褥': return _room(target)
	return _room(w.key(w.player))

func _bed(w,k):
	var title = '屋内安睡　·　勤作、保暖至正午' if _room(k) else '露宿　·　被褥下铺地板、上盖屋顶可安睡'
	w.menu(title,{'睡到明早六点':w.town.sleep_night,'查看日历与等待':w.town.calendar_menu})
func _wash(w) -> String:
	if not w.take('清水'): return '净手需要清水'
	w.energy = minf(100,w.energy+8)
	return '清水净手，略微恢复了体力'

func _pray(w) -> String:
	if not w.take('供奉年糕'): return '祈愿需要供奉年糕'
	w.effect('护佑',360)
	return '奉上年糕，获得六小时护佑'

# Thin doors stop movement after the player's rounded cell has crossed the threshold.
func _focus(w) -> Vector3i:
	var p = w.key(w.player)
	if sites.get(p) in DOORS and not p in data.open: return p
	var target = w.target()
	if sites.get(p)=='被褥' and target not in data.reserved and w.held not in catalog:
		if target not in sites or not _action(w,target,sites[target]).is_valid(): return p
	return target

func prompt(w) -> String:
	var k = _focus(w)
	if k in data.reserved: return '交付 · '+data.plans[data.reserved[k]].name
	if sites.get(k)=='被褥': return '被褥 · 屋内安睡' if _room(k) else '被褥 · 露宿'
	if k in sites and _action(w,k,sites[k]).is_valid(): return '使用 · '+sites[k]
	if w.held in catalog and not k in _layer(w.held): return '放置 · '+w.held
	if occupied(w,k): return '调整 · '+sites.get(k,data.floors.get(k,data.roofs.get(k,'')))
	return ''

func interact(w) -> bool:
	var k = _focus(w)
	if k in data.reserved: _project(w,data.reserved[k])
	elif k in sites and _action(w,k,sites[k]).is_valid():
		var result = _action(w,k,sites[k]).call()
		if result is String: w.say(result)
	elif w.held in catalog and not k in _layer(w.held): w.say(place(w,k,w.held))
	else: menu(w)
	return true

func menu(w):
	var k = w.target()
	var options = {}
	if w.town.precinct.inside:
		w.menu('正殿　·　自由建造请移步户外',{'制作构件':w.forge.menu.bind(w)})
		return
	if k in data.reserved: options['交付构件 / 撤销蓝图'] = _project.bind(w,data.reserved[k])
	for layer in [sites,data.roofs,data.floors]:
		if not k in layer: continue
		var id = layer[k]
		var action = _action(w,k,id)
		if action.is_valid(): options['使用　'+id] = action
		if id not in STAIRS: options['旋转　'+id+'　朝'+FACE[data.turns[k][_level(id)]]] = _rotate.bind(w,k,id)
		options['拆除并收回　'+id] = remove.bind(w,k,id)
	options['旋转待放物　·　正面朝'+FACE[data.rotation]] = _rotate.bind(w)
	for id in w.items:
		if id in catalog: options['放置　%s × %d' % [id,w.count(id)]] = place.bind(w,k,id)
	options['蓝图　和风小屋　入口向内 3 × 3'] = _plan.bind(w,k,false)
	options['蓝图　山间小社　入口向内 3 × 3'] = _plan.bind(w,k,true)
	options['制作构件与家具'] = w.forge.menu.bind(w)
	w.menu('建造　%d，%d　·　先地板，再墙柱，后屋顶' % [k.x,k.z],options,menu.bind(w))

func draw(w,a,c: Vector2i):
	var ghost
	for z in range(c.y*16,c.y*16+16):
		for x in range(c.x*16,c.x*16+16):
			var k = Vector3i(x,int(w.other),z)
			if k in data.reserved:
				if not ghost:
					ghost = Art.new()
					a.add_child(ghost)
					ghost.begin_volume()
				var plan = data.plans[data.reserved[k]]
				var cell = plan.cells[k]
				for layer in 3:
					var id = cell[layer]
					if not id: continue
					var color = '84efaa' if plan.paid.get(id,0)==plan.cost[id] else '71d7fa'
					carpentry.draw(ghost,k,plan.y,id,cell[3] if layer==1 else plan.turn,false,false,color)
			if not k in data.heights: continue
			var y = data.heights[k]
			var turn = data.turns[k]
			if not k in data.floors and k in sites and y-w.height(k)>.04:
				a.box(x,y-.08,z,.96,.16,.96,'847266')
			if k in data.floors or (k in sites and y-w.height(k)>.04):
				for dx in [-.36,.36]:
					for dz in [-.36,.36]:
						var h = y-w.terrain_height(Vector2(x+dx,z+dz))+.14
						if h>0: a.box(x+dx,y-h*.5,z+dz,.14,h,.14,'655044')
			if k in data.floors: carpentry.draw(a,k,y,data.floors[k],turn[0])
			if k in sites:
				var id = sites[k]
				if id in w.forge.PLACES:
					var start = a.transforms.size()
					w.forge.draw_station(a,k,y,id)
					carpentry.rotate(a,k,start,turn[1])
				else: carpentry.draw(a,k,y,id,turn[1],k in data.open,k in data.off)
			if k in data.roofs: carpentry.draw(a,k,y,data.roofs[k],turn[2])
	if ghost: ghost.finish()
