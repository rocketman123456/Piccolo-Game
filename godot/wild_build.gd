extends RefCounted

const Joinery = preload('res://wild_joinery.gd')
const Art = preload('res://art.gd')
const DIR = [Vector3i.BACK,Vector3i.RIGHT,Vector3i.FORWARD,Vector3i.LEFT]
const FACE = ['南','东','北','西']
const Housing = preload('res://wild_housing.gd')
const UP = Housing.UP
const FLOORS = ['草坪','木地板','榻榻米','石地板','缘侧','木桥','石板路','碎石路','木楼梯','石阶']
const STAIRS = ['木楼梯','石阶']
const ROOFS = ['茅草屋顶','瓦屋顶','铜屋顶']
const POSTS = ['木柱','石柱','木墙','石墙','白灰墙','格子窗','障子窗','拉门','木门','朱柱']
const DOORS = ['木门','拉门','栅栏门']
const LIGHTS = ['火把','行灯','石灯笼','提灯','灵灯']
const CHESTS = ['双门冰箱','木箱','箪笥','书架']
const LINK = 3
const SITE_METADATA = ['box_quality','box_names','box_groups','production','routes']
const YARD = Rect2i(-19,6,5,5)
const ENTRY = Vector2(-17,11)
const DEMO = Vector3i(-17,0,9)
const ROOMS = ['木地板','榻榻米','石地板','缘侧']
const OPEN = ['室内梯','鸟居','注连绳','座垫','被褥','鸡舍','牛棚','马厩','宠物窝']
const PLACES = Housing.HOME+FLOORS+ROOFS+POSTS+LIGHTS+CHESTS+['栅栏门','木栅栏','竹篱','木栏杆','朱栏杆','矮桌','木椅','座垫','被褥','屏风','花瓶','鸟居','注连绳','赛钱箱','神龛','手水钵','鸡舍','牛棚','马厩','宠物窝','稻草人']
static var RECIPES = preload('res://data/recipes/mountain.gd').sections.build

var data := {sites={},floors={},roofs={},heights={},turns={},open={},off={},boxes={},plans={},reserved={},rotation=0}:
	set(value):
		data = value
		reset(null)
var sites: Dictionary:
	get: return data.sites
var catalog := {}
var carpentry = Joinery.new()

var housing = Housing.new()
var editor = preload('res://wild_blueprints.gd').new()

func upper() -> Dictionary:
	if not data.has('upper'): data.upper = {sites={},floors={},roofs={},heights={},turns={},open={},off={},boxes={}}
	return data.upper

func story(k) -> Dictionary: return upper() if k.y>=2 else data
func site_map(k) -> Dictionary: return story(k).sites
func store_map(k) -> Dictionary: return story(k).boxes
func upstairs(w) -> bool: return data.get('upper_side',-1)==int(w.other)
func active_key(w,k) -> Vector3i: return k+UP if k.y<2 and upstairs(w) else k

func leave_upper(w):
	data.erase('upper_side')
	editor.stop()
	housing.last_cell = null
	housing.update_cut(w)

func reset(_w):
	editor.reset()
	housing.last_cell = null
	housing.cut.clear()

func tick(w,_delta):
	housing.update_cut(w)
	editor.tick(w)

func seed(w):
	reset(w)
	for field in ['upper','upper_side','home_taken','prints','box_quality']: data.erase(field)
	for key in data:
		if data[key] is Dictionary: data[key].clear()
	data.rotation = 0
	data.kit_taken = false
	catalog.clear()
	for system in w.systems:
		for id in system.get_script().get_script_constant_map().get('PLACES',[]): catalog[id] = true

func occupied(_w,k: Vector3i) -> bool:
	return k in story(k).heights or k in data.reserved

func has_at(k: Vector3i,id: String) -> bool:
	return _layer(id,k).get(k)==id

func near(k: Vector3i,id: String,radius: float = 3.) -> bool:
	var r = floori(radius)
	for x in range(-r,r+1):
		for z in range(-r,r+1):
			if x*x+z*z<=radius*radius and has_at(k+Vector3i(x,0,z),id): return true
	return false

func ground(p: Vector2,other: bool) -> float:
	var k = Vector3i(roundi(p.x),int(other),roundi(p.y))
	if data.get('upper_side',-1)==int(other) and k+UP in upper().heights: return upper().heights[k+UP]
	if not k in data.floors: return -INF
	var y: float = data.heights[k]
	if data.floors[k] in STAIRS:
		var d = DIR[data.turns[k][0]]
		var t = (p.x-k.x)*d.x+(p.y-k.z)*d.z
		y += .2*clampi(floori((.5-t)*5),0,4)
	return y

func blocks(w,p: Vector2) -> bool:
	var k = w.key(p)
	if upstairs(w) and p.distance_squared_to(w.player)<1.:
		k += UP
		if k not in upper().floors: return true
		var standing = active_key(w,w.key(w.player))
		if absf(upper().heights[k]-upper().heights[standing])>.35: return true
	var s = story(k)
	var id = s.sites.get(k)
	if id==null or id in OPEN or k in s.open: return false
	var d = (p-w.pos(k)).abs()
	# Full footprints at fence corners keep livestock from cutting between perpendicular runs.
	if id in ['木栏杆','朱栏杆','竹篱','木栅栏','栅栏门']: return true
	if id in DOORS or id in ['木墙','石墙','白灰墙','格子窗','障子窗','屏风']:
		return (d.x if s.turns[k][1]%2 else d.y)<.23
	return maxf(d.x,d.y)<(.25 if id in LIGHTS or id in ['木柱','朱柱','石柱'] else .48)

func _layer(id,k):
	var s = story(k)
	if id in FLOORS: return s.floors
	if id in ROOFS: return s.roofs
	return s.sites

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
	if k.y>=2: return data.heights[k-UP]+Housing.RISE
	if id in STAIRS:
		var d = DIR[data.turns[k][0] if k in data.floors else data.rotation]
		var foot = (w.height(k)+w.height(k+d))*.5
		var head = (w.height(k)+w.height(k-d))*.5
		return maxf(foot,head-.8)+.12
	var high = _limits(w,k).y
	if id=='木桥': return maxf(high+.22,w.water.surface(w,k)+.2) if w.water.pond(k) else high+.22
	return high+(.1 if id in FLOORS else .01)

func _support(k,y,skip=null) -> bool:
	var s = story(k)
	for x in range(-2,3):
		for z in range(-2,3):
			var p = k+Vector3i(x,0,z)
			if p!=skip and s.sites.get(p) in POSTS and absf(s.heights[p]-y)<=.35: return true
	return false

func _check(w,k,id) -> String:
	if not id in catalog: return '这不是可放置的物件'
	if k.y>=4: return '双层图纸请从一楼开始施工'
	if k.y%2!=int(w.other) or w.town.precinct.inside or not w.valid(k-UP if k.y>=2 else k): return '请避开参道、正殿与地标'
	if k in data.reserved: return '此处已有蓝图'
	if k in _layer(id,k) or (id in FLOORS and occupied(w,k)): return '这一层已经有物件了'
	if id not in FLOORS and id not in OPEN and id not in ROOFS and active_key(w,w.key(w.player))==k: return '请先走出施工格'
	if k.y>=2:
		var base = k-UP
		if id in FLOORS:
			if id not in ROOMS or data.floors.get(base) not in ROOMS or base in data.roofs: return '请先铺一楼地板，拆除下方屋顶，选用室内楼板'
			if not _support(base,data.heights[base]): return '二楼楼板下两格内需要同高墙柱'
		elif k not in upper().floors: return '请先铺二楼地板'
		elif id in ROOFS:
			if not _support(k,upper().heights[k]): return '请先在二楼补墙柱'
		elif sites.get(base)=='室内梯': return '请留出楼梯口'
		elif id in w.beasts.PLACES or id in ['室内梯','鸡舍','牛棚','马厩','宠物窝','稻草人']: return '请在地面层放置'
		return ''
	if id=='室内梯' and (data.floors.get(k) not in ROOMS or k+UP in upper().sites or k in data.roofs): return '请在有地板、上下畅通的位置安装楼梯'
	if id in ROOFS and (k+UP in upper().floors or sites.get(k)=='室内梯'): return '二楼楼板和梯口不能覆盖屋顶'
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
	var s = story(k)
	housing.last_cell = null
	_layer(id,k)[k] = id
	s.turns.get_or_add(k,[0,0,0])[_level(id)] = turn
	story(k).heights[k] = y
	if id in CHESTS: s.boxes[k] = {}
	if id in w.beasts.PLACES: w.beasts.placed(k,id)

func place(w,k: Vector3i,id: String) -> String:
	var reason = _check(w,k,id)
	if reason: return reason
	if upstairs(w) and id not in OPEN and id not in FLOORS and id not in ROOFS:
		if not w.count(id): return '请先制作'+id
		return editor.apply(w,[[k,id,data.rotation,null]])
	if k.y>=2 and not upstairs(w): return editor.apply(w,[[k,id,data.rotation,null]])
	if not w.take(id): return '请先制作'+id
	var y = story(k).heights[k] if k in story(k).heights else _base(w,k,id)
	_install(w,k,id,data.rotation,y)
	if id not in w.beasts.PLACES: editor.record([[k,id,data.rotation,y]],false)
	w.dirty()
	return '放置了'+id

func remove(w,k: Vector3i,id: String='') -> String:
	var s = story(k)
	if not id: id = s.sites.get(k,s.roofs.get(k,s.floors.get(k,'')))
	if not id or not has_at(k,id): return '没有可拆物件'
	if id not in w.beasts.PLACES: return editor.apply(w,[editor.cell(w,k,id)],true)
	var refund = id
	if id=='蜂箱' and w.beasts.data.hives[k].honey: return '请先收取蜂蜜'
	if k in w.beasts.data.stations:
		var n = w.beasts.data.stations[k].amount
		if id=='干草堆' and (n!=5 or w.beasts.data.stations[k].has('quality')):
			refund = ''
			if n: w.beasts.refund_feed(w,k)
		elif id=='饲料槽' and n: w.beasts.refund_feed(w,k)
		elif id=='饮水槽' and n>=4: w.give('清水',floori(n/4.))
	w.beasts.removed(k,id)
	erase(k,id)
	if refund: w.give(refund)
	w.dirty()
	return '已收回'+refund if refund else '拆散草堆，剩余牧草已收回'

func erase(k,id):
	var s = story(k)
	housing.last_cell = null
	_layer(id,k).erase(k)
	if _level(id)==1:
		s.boxes.erase(k)
		s.open.erase(k)
		s.off.erase(k)
		for field in SITE_METADATA:
			if field in data: data[field].erase(k)
	if k not in s.floors and k not in s.sites and k not in s.roofs:
		s.turns.erase(k)
		s.heights.erase(k)

func _rotate(w,k=null,id='') -> String:
	if k==null:
		data.rotation = (data.rotation+1)%4
		return '下次放置朝'+FACE[data.rotation]
	if id in DOORS and active_key(w,w.key(w.player))==k: return '请先离开门口'
	if not has_at(k,id): return '原构件已经改变'
	var turns = story(k).turns[k]
	var layer = _level(id)
	editor.record([editor.cell(w,k,id)],false,true)
	turns[layer] = (turns[layer]+1)%4
	w.dirty()
	return id+'朝'+FACE[turns[layer]]

func _toggle(w,k,id) -> String:
	if id in DOORS and k in story(k).open and active_key(w,w.key(w.player))==k: return '请先离开门口'
	var group = data.open if id in DOORS else story(k).off
	if not group.erase(k): group[k] = true
	w.dirty()
	return id+('已开启' if (k in group)==(id in DOORS) else '已关闭')

# 由近至远，同距按坐标排序，不依赖存档分页顺序。
func stores(k: Vector3i) -> Array:
	var boxes = []
	if not store_map(k): return boxes
	for z in range(-LINK,LINK+1):
		for x in range(-LINK,LINK+1):
			var p = k+Vector3i(x,0,z)
			if x*x+z*z>LINK*LINK or p not in store_map(k): continue
			var i = boxes.size()
			while i and k.distance_squared_to(boxes[i-1])>x*x+z*z: i -= 1
			boxes.insert(i,p)
	return boxes

func stock(w,boxes,id) -> int:
	var n = w.count(id)
	for p in boxes: n += store_map(p)[p].get(id,0)
	return n

func box_grades(k,id) -> Array:
	var counts = data.get('box_quality',{}).get(k,{}).get(id,[0,0,0])
	return [store_map(k)[k].get(id,0)-counts[1]-counts[2],counts[1],counts[2]]

func box_give(k,id,n,quality=0):
	var box = store_map(k)[k]
	box[id] = box.get(id,0)+n
	if quality: data.get_or_add('box_quality',{}).get_or_add(k,{}).get_or_add(id,[0,0,0])[quality] += n

func box_take(k,id,n) -> Array:
	var box = store_map(k)[k]
	var result = [0,0,0]
	if box.get(id,0)<n: return result
	box[id] -= n
	if not box[id]: box.erase(id)
	var stock = data.get('box_quality',{}).get(k,{})
	if id in stock:
		for q in [2,1]:
			result[q] = mini(stock[id][q],n)
			stock[id][q] -= result[q]
			n -= result[q]
		if not stock[id][1] and not stock[id][2]: stock.erase(id)
	result[0] = n
	return result

func _transfer(w,k,id,n: int) -> String:
	var box = store_map(k)[k]
	if n>0:
		if id in w.durability: return '用过的工具请随身保管'
		var grades = w.flora.grades(w,id,n)
		if not w.take(id,n): return '携带数量不足'
		for q in 3:
			if grades[q]: box_give(k,id,grades[q],q)
	else:
		if box.get(id,0)<-n: return '收纳数量不足'
		var grades = box_take(k,id,-n)
		for q in 3:
			if grades[q]: w.flora.award(w,id,grades[q],q)
	return '%s%s × %d' % ['存入' if n>0 else '取回',id,absi(n)]

func _storage(w,k):
	var options = {}
	for direction in [-1,1]:
		var group = w.items if direction>0 else store_map(k)[k]
		var verb = '存入' if direction>0 else '取回'
		for id in group:
			options[verb+id+' × 1'] = _transfer.bind(w,k,id,direction)
			if group[id]>1: options['%s%s × %d' % [verb,id,group[id]]] = _transfer.bind(w,k,id,direction*group[id])
	var title = '%s　·　%d 格内工房优先取料，成品送最近箱'%[site_map(k)[k],LINK]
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

static func in_yard(k: Vector3i) -> bool:
	return k.y==0 and YARD.has_point(Vector2i(k.x,k.z))

func _at_yard(w) -> bool:
	return not w.other and not w.town.precinct.inside and (in_yard(w.key(w.player)) or w.player.distance_squared_to(ENTRY)<=2.25)

func _kit(w) -> String:
	if data.get('kit_taken',false): return '本册已领取，拆除可收回构件'
	for cell in _design(DEMO,false,0).values():
		for layer in 3:
			if cell[layer]: w.give(cell[layer])
	data.kit_taken = true
	return '已领取一套和风小屋构件，可按蓝图施工或逐件放置'

func _trial(w) -> String:
	var previous = data.rotation
	data.rotation = 0
	var result = _plan(w,DEMO,false)
	data.rotation = previous
	return result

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
	if id=='桧木浴桶': return _bath.bind(w,k)
	if id in DOORS or id in LIGHTS: return _toggle.bind(w,k,id)
	if id in CHESTS: return _storage.bind(w,k)
	if id in w.forge.PLACES: return w.forge.station.bind(w,k,id)
	if id in w.beasts.PLACES or id in ['鸡舍','牛棚','马厩','宠物窝']: return w.beasts.menu.bind(w)
	if id=='被褥': return _bed.bind(w,k)
	if id=='手水钵': return _wash.bind(w)
	if id in ['神龛','赛钱箱']: return _pray.bind(w)
	return housing.action(w,k,id)

func _room(k: Vector3i) -> bool:
	return site_map(k).get(k)=='被褥' and story(k).floors.get(k) in ROOMS and housing.covered(self,k) and _support(k,story(k).heights[k])

func sheltered(w) -> bool:
	var precinct = w.town.precinct
	if not precinct.active or precinct.inside or w.town.mystery: return false
	var target = active_key(w,w.target())
	if site_map(target).get(target)=='被褥': return _room(target)
	return _room(active_key(w,w.key(w.player)))

func _bed(w,k):
	var title = '屋内安睡　·　勤作、保暖至正午' if _room(k) else '露宿　·　被褥下铺地板、上盖屋顶可安睡'
	w.menu(title,{'睡到明早六点':w.town.sleep_night,'查看日历与等待':w.town.calendar_menu})
func _bath(w,k):
	w.menu('桧木浴桶 · 热水浴',{'烧水泡澡 30 分钟 · 清水 ×2、木炭 ×1':housing.rest.bind(w,k,'桧木浴桶')})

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
	var p = active_key(w,w.key(w.player))
	var s = story(p)
	if s.sites.get(p) in DOORS and not p in s.open: return p
	var target = active_key(w,w.target())
	if _landing(target): return target
	if (_landing(p) or s.sites.get(p)=='室内梯') and target not in s.sites and w.held not in catalog: return p
	if s.sites.get(p)=='被褥' and target not in data.reserved and w.held not in catalog:
		if target not in s.sites or not _action(w,target,s.sites[target]).is_valid(): return p
	return target

func _landing(k) -> bool:
	return k.y>=2 and k in upper().floors and sites.get(k-UP)=='室内梯'

func prompt(w) -> String:
	if editor.mode: return editor.hint()
	var k = _focus(w)
	var s = story(k)
	if _landing(k): return '室内梯 · 下楼'
	if k in data.reserved: return '交付 · '+data.plans[data.reserved[k]].name
	if s.sites.get(k)=='被褥': return '被褥 · 屋内安睡' if _room(k) else '被褥 · 露宿'
	if k in s.sites and _action(w,k,s.sites[k]).is_valid(): return '使用 · '+s.sites[k]
	if w.held in catalog and not k in _layer(w.held,k): return '放置 · '+w.held
	if occupied(w,k): return '调整 · '+s.sites.get(k,s.floors.get(k,s.roofs.get(k,'')))
	if _at_yard(w): return '房屋试建场'
	return ''

func interact(w) -> bool:
	var k = _focus(w)
	var s = story(k)
	if editor.mode: editor.point(w)
	elif _landing(k): w.say(housing.climb(w,k))
	elif k in data.reserved: _project(w,data.reserved[k])
	elif k in s.sites and _action(w,k,s.sites[k]).is_valid():
		var result = _action(w,k,s.sites[k]).call()
		if result is String: w.say(result)
	elif w.held in catalog and not k in _layer(w.held,k): w.say(place(w,k,w.held))
	else: menu(w)
	return true

func home_kit(w) -> String:
	if not _at_yard(w): return '请到北山试建场领取'
	if data.get('home_taken',false): return '本册已领取住宅套件'
	for id in Housing.KIT: w.give(id,Housing.KIT[id])
	data.home_taken = true
	return '双层住宅、家电、庭院和食材已放入背包 · 站在南侧入口可整栋试建'

func studio(w): editor.menu(w)

func menu(w):
	var k = active_key(w,w.target())
	var s = story(k)
	var options = {}
	if w.town.precinct.inside:
		w.menu('正殿　·　自由建造请移步户外',{'制作构件':w.forge.menu.bind(w)})
		return
	if editor.mode:
		options[editor.hint()] = editor.point.bind(w)
		options['结束绘制'] = editor.stop
	options['住宅设计 · 拖选 / 批量 / 图纸 / 撤销'] = studio.bind(w)
	var yard = _at_yard(w) and not upstairs(w)
	if yard:
		if not data.get('kit_taken',false): options['领取和风小屋构件 · 每册一次'] = _kit.bind(w)
		if not data.get('home_taken',false): options['领取双层住宅与九六家电 · 每册一次'] = home_kit.bind(w)
		options['试建双层住宅 · 5 × 5 含梯'] = editor.trial.bind(w)
		if DEMO in data.plans: options['试建小屋 · 交付构件 / 撤销'] = _project.bind(w,DEMO)
		elif not occupied(w,DEMO): options['场地中央标出和风小屋 · 朝南'] = _trial.bind(w)
		if w.flora.yard_growth(): options['清除场内树木和草丛（保留农田）'] = w.flora.clear_yard.bind(w)
	if k in data.reserved and not (yard and data.reserved[k]==DEMO):
		options['交付构件 / 撤销蓝图'] = _project.bind(w,data.reserved[k])
	for stair in [k,active_key(w,w.key(w.player))]:
		if _landing(stair) or s.sites.get(stair)=='室内梯': options['沿室内梯'+('下楼' if upstairs(w) else '上楼')] = housing.climb.bind(w,stair)
	for layer in [s.sites,s.roofs,s.floors]:
		if not k in layer: continue
		var id = layer[k]
		var action = _action(w,k,id)
		if action.is_valid(): options['使用　'+id] = action
		if id not in STAIRS: options['旋转　'+id+'　朝'+FACE[s.turns[k][_level(id)]]] = _rotate.bind(w,k,id)
		options['拆除并收回　'+id] = remove.bind(w,k,id)
	options['旋转待放物　·　正面朝'+FACE[data.rotation]] = _rotate.bind(w)
	for id in w.items:
		if id in catalog: options['放置　%s × %d' % [id,w.count(id)]] = place.bind(w,k,id)
	if not upstairs(w): options['蓝图　和风小屋　入口向内 3 × 3'] = _plan.bind(w,k,false)
	if not upstairs(w): options['蓝图　山间小社　入口向内 3 × 3'] = _plan.bind(w,k,true)
	options['制作构件与家具'] = w.forge.menu.bind(w)
	var title = '房屋试建场　5 × 5　·　%d，%d' if yard else '建造　%d，%d　·　先地板，再墙柱，后屋顶'
	w.menu(('二楼 · ' if upstairs(w) else '')+title % [k.x,k.z],options,menu.bind(w))

func _yard_tile(w,a,k: Vector3i):
	if k in w.water.data.tiles or k in w.water.data.levels or k in w.flora.data.cells or k in w.mines.data.pits: return
	var y = w.height(k)
	var x = k.x
	var z = k.z
	a.box(x,y+.011,z,.984,.02,.984,'c59d68' if (x+z)%2 else 'd2ae7a')
	if x in [YARD.position.x,YARD.end.x-1] and z in [YARD.position.y,YARD.end.y-1]:
		var u = x+signi(x-DEMO.x)*.45
		var v = z+signi(z-YARD.get_center().y)*.45
		a.box(u,y+.21,v,.12,.42,.12,'884632')
		a.box(u,y+.425,v,.16,.06,.16,'ffcd65')
	elif z==YARD.end.y-1 and x==DEMO.x:
		for j in 3: a.box(x,y+.028,z+j*.12,.14+j*.16,.01,.12,'fff0b8')

func draw(w,a,c: Vector2i):
	var ghost
	for z in range(c.y*16,c.y*16+16):
		for x in range(c.x*16,c.x*16+16):
			var k = Vector3i(x,int(w.other),z)
			if in_yard(k): _yard_tile(w,a,k)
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
			if not k in data.floors and k in sites and y-w.height(k)>.04:
				a.box(x,y-.08,z,.96,.16,.96,'847266')
			if k in data.floors or (k in sites and y-w.height(k)>.04):
				for dx in [-.36,.36]:
					for dz in [-.36,.36]:
						var h = y-w.terrain_height(Vector2(x+dx,z+dz))+.14
						if h>0: a.box(x+dx,y-h*.5,z+dz,.14,h,.14,'655044')
			_draw_story(w,a,k,data)
			if k not in housing.cut and k+UP in upper().floors: _draw_story(w,a,k+UP,upper())
	if ghost: ghost.finish()

func _draw_story(w,a,k,s):
	var y = s.heights[k]
	var turn = s.turns[k]
	if _landing(k): carpentry.draw(a,k,y,'梯口',turn[0])
	elif k in s.floors: carpentry.draw(a,k,y,s.floors[k],turn[0])
	if k in s.sites:
		var id = s.sites[k]
		if id in w.forge.PLACES:
			var start = a.transforms.size()
			w.forge.draw_station(a,k,y,id)
			carpentry.rotate(a,k,start,turn[1])
		elif k in housing.cut and id in Housing.WALLS and k+Vector3i.BACK not in housing.cut:
			if k not in s.open: carpentry.draw(a,k,y,'剖墙',turn[1])
		else: carpentry.draw(a,k,y,id,turn[1],k in s.open,k in s.off)
	if k in s.roofs and k not in housing.cut: carpentry.draw(a,k,y,s.roofs[k],turn[2])
