extends RefCounted

const Joinery = preload('res://wild_joinery.gd')
const Art = preload('res://art.gd')
const DIR = [Vector3i.BACK,Vector3i.RIGHT,Vector3i.FORWARD,Vector3i.LEFT]
const FACE = ['南','东','北','西']
const Housing = preload('res://wild_housing.gd')
const UP = Housing.UP
const Facilities = preload('res://data/buildings/facilities.gd')
const Site = preload('res://data/buildings/site.gd')
const Stock = preload('res://core/simulation/stock.gd')
static var FLOORS = Facilities.group('floor')
static var STAIRS = Facilities.group('stairs')
static var ROOFS = Facilities.group('roof')
static var POSTS = Facilities.group('support')
static var DOORS = Facilities.group('door')
static var LIGHTS = Facilities.group('light')
static var CHESTS = Facilities.group('storage')
const LINK = 3
const SITE_METADATA = ['box_quality','box_instances','box_names','box_groups','production','routes']
const YARD = Rect2i(-19,6,5,5)
const HAMMER = '建造锤'
const ENTRY = Vector2(-17,11)
const DEMO = Vector3i(-17,0,9)
static var ROOMS = Facilities.group('indoor_floor')
static var OPEN = Facilities.group('open')
static var PLACES = Facilities.group('build')
static var RECIPES = preload('res://data/recipes/mountain.gd').sections.build

const MountainLot = preload('res://mountain_lot.gd')
var _lots := {}
var _objects := {}
var data := {sites={},floors={},roofs={},heights={},turns={},open={},off={},boxes={},plans={},reserved={},rotation=0,lots={}}:
	set(value):
		data = value
		_lots.clear()
		reset(null)
var sites: Dictionary:
	get: return data.sites
var catalog := {}
var piece_tab := {}
var carpentry = Joinery.new()

var housing = Housing.new()
var editor = preload('res://wild_blueprints.gd').new()

func upper() -> Dictionary:
	if not data.has('upper'): data.upper = {sites={},floors={},roofs={},heights={},turns={},open={},off={},boxes={}}
	return data.upper

func story(k) -> Dictionary: return upper() if k.y>=2 else data
func site_map(k) -> Dictionary: return story(k).sites
func store_map(k) -> Dictionary: return story(k).boxes

func site_at(k: Vector3i) -> Site:
	var s = story(k)
	var id = s.sites.get(k)
	if not id: return null
	var site = _objects.get(k)
	if site and site.definition.id==id: return site
	var entry = Facilities.definition(id)
	if not entry: return null
	site = Site.new(k,entry,s,data)
	_objects[k] = site
	return site

func storage_at(k: Vector3i) -> Site:
	var site = site_at(k)
	return site if site and site.definition.action=='storage' and k in store_map(k) else null

func upstairs(w) -> bool: return data.get('upper_side',-1)==int(w.other)
func active_key(w,k) -> Vector3i: return k+UP if k.y<2 and upstairs(w) else k

func leave_upper(w):
	data.erase('upper_side')
	housing.last_cell = null
	housing.update_cut(w)

func reset(_w):
	_objects.clear()
	editor.reset()
	housing.last_cell = null
	housing.cut.clear()

func tick(w,_delta):
	housing.update_cut(w)

func seed(w):
	reset(w)
	_lots.clear()
	for field in ['upper','upper_side','home_taken','prints','box_quality','box_instances']: data.erase(field)
	for key in data:
		if data[key] is Dictionary: data[key].clear()
	data.rotation = 0
	data.kit_taken = false
	catalog.clear()
	piece_tab.clear()
	for id in Facilities.group('placeable'):
		catalog[id] = true
		piece_tab[id] = _category(w,id)

func lot(w,side: int = int(w.other)) -> MountainLot:
	if not _lots.has(side):
		_lots[side] = MountainLot.new(w,side,data.lots.get(side,{}))
	return _lots[side]

func save_lots():
	for side in _lots: data.lots[side] = _lots[side].snapshot()

func _built(w,k: Vector3i) -> bool:
	return (k.y in _lots or k.y in data.lots) and lot(w,k.y).footprint.has(k)

func occupied(w,k: Vector3i) -> bool:
	return k in story(k).heights or k in data.reserved or _built(w,k)

func has_at(k: Vector3i,id: String) -> bool:
	return _layer(id,k).get(k)==id

func near(k: Vector3i,id: String,radius: float = 3.) -> bool:
	var r = floori(radius)
	for x in range(-r,r+1):
		for z in range(-r,r+1):
			if x*x+z*z<=radius*radius and has_at(k+Vector3i(x,0,z),id): return true
	return false

func ground(p: Vector2,other: bool,allow_upper=true) -> float:
	var k = Vector3i(roundi(p.x),int(other),roundi(p.y))
	if int(other) in _lots:
		var deck: float = _lots[int(other)].walking_height(p,allow_upper)
		if deck != -INF: return deck
	if allow_upper and data.get('upper_side',-1)==int(other) and k+UP in upper().heights: return upper().heights[k+UP]
	if not k in data.floors: return -INF
	var y: float = data.heights[k]
	if data.floors[k] in STAIRS:
		var d = DIR[data.turns[k][0]]
		var t = (p.x-k.x)*d.x+(p.y-k.z)*d.z
		y += .2*clampi(floori((.5-t)*5),0,4)
	return y

func blocks(w,p: Vector2) -> bool:
	var k = w.key(p)
	if lot(w).blocked(p): return true
	if upstairs(w) and p.distance_squared_to(w.player)<1.:
		k += UP
		if k not in upper().floors: return true
		var standing = active_key(w,w.key(w.player))
		if absf(upper().heights[k]-upper().heights[standing])>.35: return true
	return _site_blocks(w,p,k)

func ground_blocks(w,p: Vector2,k: Vector3i) -> bool:
	return lot(w,k.y).blocked(p,true) or _site_blocks(w,p,k)

func _site_blocks(w,p,k) -> bool:
	var site = site_at(k)
	return site!=null and site.blocks((p-w.pos(k)).abs())

func _layer(id,k):
	var s = story(k)
	match _level(id):
		0: return s.floors
		2: return s.roofs
	return s.sites

func _level(id) -> int:
	var entry = Facilities.definition(id)
	return entry.slot() if entry else 1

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

func _check(w,k,id,ground_limits=null) -> String:
	if not id in catalog: return '这不是可放置的物件'
	if k.y>=4: return '双层图纸请从一楼开始施工'
	if k.y%2!=int(w.other) or w.town.precinct.inside or not w.valid(k-UP if k.y>=2 else k): return '请避开参道、正殿与地标'
	if k in data.reserved: return '此处已有蓝图'
	if _built(w,k-UP if k.y>=2 else k): return '这里已有住宅构件'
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
		elif has_action(base,'climb'): return '请留出楼梯口'
		elif Facilities.definition(id).ground_only: return '请在地面层放置'
		return ''
	if id in Facilities.group('climb') and (data.floors.get(k) not in ROOMS or k+UP in upper().sites or k in data.roofs): return '请在有地板、上下畅通的位置安装楼梯'
	if id in ROOFS and (k+UP in upper().floors or has_action(k,'climb')): return '二楼楼板和梯口不能覆盖屋顶'
	if w.water.paddy(k): return '请避开水田'
	if id=='木桥' and w.water.pond(k):
		if w.water.blocks(w,w.pos(k)): return '水工设施挡住了桥面'
		if w.space.occupied(w,k,w.water): return '桥位已有物件'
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
		var limits = _limits(w,k) if ground_limits==null else ground_limits
		if limits.y-limits.x>(3. if id=='木桥' else .96): return '坡度太大，请先用铲整平或铺设楼梯'
	return ''

func _install(w,k,id,turn,y):
	var s = story(k)
	housing.last_cell = null
	_layer(id,k)[k] = id
	s.turns.get_or_add(k,[0,0,0])[_level(id)] = turn
	story(k).heights[k] = y
	var entry = Facilities.definition(id)
	if entry.action=='storage': s.boxes[k] = {}
	if entry.livestock: w.beasts.placed(k,id)

func place(w,k: Vector3i,id: String) -> String:
	var reason = _check(w,k,id)
	if reason: return reason
	if upstairs(w) and id not in OPEN and id not in FLOORS and id not in ROOFS:
		if not w.count(id): return '请先制作'+id
		return editor.apply(w,[[k,id,data.rotation,null]])
	if k.y>=2 and not upstairs(w): return editor.apply(w,[[k,id,data.rotation,null]])
	if not w.pay({id:1}): return '请先制作'+id
	var y = story(k).heights[k] if k in story(k).heights else _base(w,k,id)
	_install(w,k,id,data.rotation,y)
	if not Facilities.definition(id).livestock: editor.record([[k,id,data.rotation,y]],false)
	else: editor.redo_stack.clear()
	w.dirty()
	w.animate_tool('hammer',k)
	return '放置了'+id

func remove(w,k: Vector3i,id: String='') -> String:
	var s = story(k)
	if not id: id = s.sites.get(k,s.roofs.get(k,s.floors.get(k,'')))
	if not id or not has_at(k,id): return '没有可拆物件'
	if not Facilities.definition(id).livestock: return editor.apply(w,[editor.cell(w,k,id)],true)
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
	editor.redo_stack.clear()
	w.dirty()
	w.animate_tool('hammer',k)
	return '已收回'+refund if refund else '拆散草堆，剩余牧草已收回'

func erase(k,id):
	var s = story(k)
	housing.last_cell = null
	_layer(id,k).erase(k)
	if _level(id)==1:
		_objects.erase(k)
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
	w.animate_tool('hammer',k)
	return id+'朝'+FACE[turns[layer]]

func _toggle(w,k,id) -> String:
	if id in DOORS and k in story(k).open and active_key(w,w.key(w.player))==k: return '请先离开门口'
	var site = site_at(k)
	if not site or site.definition.id!=id: return '原构件已经改变'
	var enabled = site.toggle()
	w.dirty()
	return id+('已开启' if enabled else '已关闭')

# 由近至远，同距按坐标排序，不依赖存档分页顺序。
func stores(k: Vector3i) -> Array:
	var boxes = []
	var stores_here = store_map(k)
	if not stores_here: return boxes
	for z in range(-LINK,LINK+1):
		for x in range(-LINK,LINK+1):
			var p = k+Vector3i(x,0,z)
			if x*x+z*z>LINK*LINK or p not in stores_here or not storage_at(p): continue
			var i = boxes.size()
			while i and k.distance_squared_to(boxes[i-1])>x*x+z*z: i -= 1
			boxes.insert(i,p)
	return boxes

func stock(w,boxes,id,bag=true) -> int:
	var n = w.count(id) if bag else 0
	for p in boxes: n += storage_at(p).items().get(id,0)
	return n

func box_grades(k,id) -> Array:
	var site = storage_at(k)
	if not site: return [0,0,0]
	return Stock.grades(site.items(),site.quality(),id)

func box_give(k,id,n,quality=0):
	if n<=0 or quality<0 or quality>2: return
	var site = storage_at(k)
	Stock.give(site.items(),site.quality(quality>0),id,n,quality)
	if id in Stock.DURABLE: Stock.create(site.instances(true),id,n,quality)

func box_take(k,id,n) -> Array:
	var site = storage_at(k)
	if not site or n<=0 or n>site.items().get(id,0): return [0,0,0]
	if id in Stock.DURABLE: return Stock.remove(site.items(),site.quality(),site.instances(),id,n)
	return Stock.take(site.items(),site.quality(),id,n)

func _transfer(w,k,id,n: int,slot=-1) -> String:
	var site = storage_at(k)
	if not site: return '收纳设施已拆除'
	if id in Stock.DURABLE:
		if not w.move_units(null if n>0 else site,site if n>0 else null,id,absi(n),slot): return '物品数量不足'
	elif n>0:
		var grades = w.flora.grades(w,id,n)
		if not w.take(id,n): return '携带数量不足'
		for q in 3:
			if grades[q]: box_give(k,id,grades[q],q)
	else:
		if site.items().get(id,0)<-n: return '收纳数量不足'
		var grades = box_take(k,id,-n)
		for q in 3:
			if grades[q]: w.flora.award(w,id,grades[q],q)
	return '%s%s × %d' % ['存入' if n>0 else '取回',id,absi(n)]

func _storage(w,k):
	var site = storage_at(k)
	var options = {}
	for direction in [-1,1]:
		var group = w.items if direction>0 else site.items()
		var verb = '存入' if direction>0 else '取回'
		for id in group:
			if id in Stock.DURABLE: w.unit_options(options,verb,null if direction>0 else site,id,_transfer,[w,k,id,direction])
			else: options[verb+id+' × 1'] = _transfer.bind(w,k,id,direction)
			if group[id]>1: options['%s%s × %d' % [verb,id,group[id]]] = _transfer.bind(w,k,id,direction*group[id])
	var title = '%s　·　%d 格内工房优先取料，成品送最近箱'%[site.label(),LINK]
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
	return '已领取住宅构件，平面图施工时优先使用'

func _survey(w,k,shrine: bool,turn: int) -> Dictionary:
	var design = _design(k,shrine,turn)
	var error = ''
	var top = -INF
	var low = INF
	var cost = {}
	for p in design:
		if not error and (not w.available(p) or w.water.paddy(p)):
			error = '请清空入口向内的三乘三地块（%d，%d）' % [p.x,p.z]
		var limits = _limits(w,p)
		top = maxf(top,limits.y)
		low = minf(low,limits.x)
		for layer in 3:
			var id = design[p][layer]
			if id: cost[id] = cost.get(id,0)+1
	if not error and top-low>1.15: error = '地基落差超过 1.15 米，请先用铲整平'
	return {name='山间小社' if shrine else '和风小屋',cells=design,cost=cost,paid={},turn=turn,y=top+.15,error=error}

func _plan(w,k,shrine: bool,turn=data.rotation) -> String:
	if w.town.precinct.inside: return '请在户外施工'
	var plan = _survey(w,k,shrine,turn)
	if plan.error: return plan.error
	return mark_plan(w,k,plan)

func mark_plan(w,k,plan) -> String:
	plan.erase('error')
	data.plans[k] = plan
	for p in plan.cells: data.reserved[p] = k
	w.dirty()
	w.animate_tool('hammer',k)
	return '已标出蓝图，靠近按调查分批交付构件'

func _clear_plan(w,k):
	for p in data.plans[k].cells: data.reserved.erase(p)
	data.plans.erase(k)
	w.dirty()

func _cancel(w,k) -> String:
	w.exchange({},data.plans[k].paid)
	_clear_plan(w,k)
	return '蓝图撤销，已返还全部构件'

func _supply(w,k,only='') -> String:
	var plan = data.plans[k]
	var count = 0
	var delivery = {}
	var left = 0
	for id in plan.cost:
		var need = plan.cost[id]-plan.paid.get(id,0)
		if not only or only==id:
			var n = mini(need,w.count(id))
			if n:
				delivery[id] = n
				count += n
				need -= n
		left += need
	if count:
		if not w.pay(delivery): return '请先制作所需构件'
		for id in delivery: plan.paid[id] = plan.paid.get(id,0)+delivery[id]
		w.dirty()
		w.animate_tool('hammer',k)
	if left: return '已交付 %d 件，还需 %d 件' % [count,left] if count else '请先制作所需构件'
	var player = w.key(w.player)
	if player in plan.cells and plan.cells[player][1]: return '材料齐备，请离开墙柱和入口再竣工'
	for p in plan.cells:
		var cell = plan.cells[p]
		for layer in 3:
			if cell[layer]: _install(w,p,cell[layer],cell[3] if layer==1 else plan.turn,plan.y)
	_clear_plan(w,k)
	editor.redo_stack.clear()
	if not count: w.animate_tool('hammer',k)
	return plan.name+'竣工'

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
	var site = site_at(k)
	if not site or site.definition.id!=id: return Callable()
	match site.definition.action:
		'bath': return _bath.bind(w,k)
		'door','light': return _toggle.bind(w,k,id)
		'storage': return _storage.bind(w,k)
		'workshop': return w.forge.station.bind(w,k,id)
		'animals': return w.beasts.menu.bind(w)
		'sleep': return _bed.bind(w,k)
		'wash': return _wash.bind(w)
		'pray': return _pray.bind(w)
	return housing.action(w,k,id)

func has_action(k: Vector3i,action: String) -> bool:
	var site = site_at(k)
	return site!=null and site.definition.action==action

func _room(k: Vector3i) -> bool:
	return has_action(k,'sleep') and story(k).floors.get(k) in ROOMS and housing.covered(self,k) and _support(k,story(k).heights[k])

func sheltered(w) -> bool:
	var precinct = w.town.precinct
	if not precinct.active or precinct.inside or w.town.mystery: return false
	var target = active_key(w,w.target())
	if has_action(target,'sleep'): return _room(target)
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
	if (_landing(p) or has_action(p,'climb')) and target not in s.sites and w.held not in catalog: return p
	if has_action(p,'sleep') and target not in data.reserved and w.held not in catalog:
		if target not in s.sites or not _action(w,target,s.sites[target]).is_valid(): return p
	return target

func _landing(k) -> bool:
	return k.y>=2 and k in upper().floors and has_action(k-UP,'climb')

func residential(id: String) -> bool:
	return id==HAMMER or (id in ROOMS or id in POSTS or id in ROOFS or id in Facilities.group('climb')) and MountainLot.part_kind(id)>=0

func prompt(w) -> String:
	var k = _focus(w)
	var s = story(k)
	if _landing(k): return '室内梯 · 下楼'
	if k in data.reserved: return '交付 · '+data.plans[data.reserved[k]].name
	if has_action(k,'sleep'): return s.sites[k]+(' · 屋内安睡' if _room(k) else ' · 露宿')
	if k in s.sites and _action(w,k,s.sites[k]).is_valid(): return '使用 · '+s.sites[k]
	if residential(w.held): return '住宅平面图'
	if w.held in catalog and not k in _layer(w.held,k): return '放置 · '+w.held
	if occupied(w,k): return '建造与设施'
	if _at_yard(w): return '房屋试建场'
	return ''

func interact(w) -> bool:
	var k = _focus(w)
	var s = story(k)
	if _landing(k): w.say(housing.climb(w,k))
	elif k in data.reserved: _project(w,data.reserved[k])
	elif k in s.sites and _action(w,k,s.sites[k]).is_valid():
		var result = _action(w,k,s.sites[k]).call()
		if result is String: w.say(result)
	elif residential(w.held): w.town.open_floor_plan()
	elif w.held in catalog and not k in _layer(w.held,k): w.say(place(w,k,w.held))
	else: menu(w)
	return true

func home_kit(w) -> String:
	if not _at_yard(w): return '请到北山试建场领取'
	if data.get('home_taken',false): return '本册已领取住宅套件'
	for id in Housing.KIT: w.give(id,Housing.KIT[id])
	data.home_taken = true
	return '建材、家电、庭院用品和食材已放入背包'

func _board(w,title,sections,refresh):
	var options = {}
	for group in sections.values(): options.merge(group)
	w.town.commands.sections = sections
	w.menu(title,options,refresh)

func _category(_w,id) -> String:
	return Facilities.definition(id).category

func _yard_options(w) -> Dictionary:
	var rows = {}
	if not data.get('kit_taken',false): rows['领取住宅构件'] = _kit.bind(w)
	if not data.get('home_taken',false): rows['领取建材、家电与庭院用品'] = home_kit.bind(w)
	if DEMO in data.plans: rows[data.plans[DEMO].name+' · 交付或撤销'] = _project.bind(w,DEMO)
	elif not occupied(w,DEMO): rows['场地中央标出山间小社'] = _plan.bind(w,DEMO,true,0)
	if w.flora.yard_growth(): rows['清除树草 · 保留农田'] = w.flora.clear_yard.bind(w)
	return rows

func _target_options(w,k,yard) -> Dictionary:
	var rows = {}
	var s = story(k)
	if k in data.reserved and not (yard and data.reserved[k]==DEMO):
		rows['交付构件 / 撤销蓝图'] = _project.bind(w,data.reserved[k])
	for stair in [k,active_key(w,w.key(w.player))]:
		if _landing(stair) or has_action(stair,'climb'):
			rows['沿室内梯'+('下楼' if upstairs(w) else '上楼')] = housing.climb.bind(w,stair)
			break
	for layer in [s.sites,s.roofs,s.floors]:
		if not k in layer: continue
		var id = layer[k]
		if id not in Facilities.group('climb'):
			var action = _action(w,k,id)
			if action.is_valid(): rows['使用　'+id] = action
		if id not in STAIRS and not residential(id): rows['旋转　'+id+'　朝'+FACE[s.turns[k][_level(id)]]] = _rotate.bind(w,k,id)
		rows['拆除并收回　'+id] = remove.bind(w,k,id)
	return rows

func menu(w):
	if w.town.precinct.inside:
		w.menu('正殿　·　自由建造请移步户外',{'制作构件':w.forge.menu.bind(w)})
		return
	var k = active_key(w,w.target())
	var yard = _at_yard(w) and not upstairs(w)
	var sections = {}
	sections['住宅'] = {'住宅平面图':w.town.open_floor_plan,'建材清单与修理工具':w.town.build_supplies}
	var target = _target_options(w,k,yard)
	if target: sections['面前与脚下'] = target
	var field = {'旋转待放物 · 朝'+FACE[data.rotation]:_rotate.bind(w),'制作构件与家具':w.forge.menu.bind(w)}
	if editor.undo_stack: field['撤销上一步'] = editor.history.bind(w)
	if editor.redo_stack: field['重做上一步'] = editor.history.bind(w,true)
	sections['设施与家具'] = field
	if yard:
		var options = _yard_options(w)
		if options: sections['房屋试建场'] = options
	var place_name = '房屋试建场' if yard else '建造'
	_board(w,'%s · %s（%d，%d）'%[place_name,'二楼' if upstairs(w) else '一楼',k.x,k.z],sections,menu.bind(w))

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

func draw_plan_cell(ghost,plan,k,tint=''):
	var cell = plan.cells[k]
	for layer in 3:
		var id = cell[layer]
		if not id: continue
		var color = tint
		if not color: color = '84efaa' if plan.paid.get(id,0)==plan.cost[id] else '71d7fa'
		carpentry.draw(ghost,k,plan.y,id,cell[3] if layer==1 else plan.turn,false,false,color)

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
				draw_plan_cell(ghost,data.plans[data.reserved[k]],k)
			if not k in data.heights: continue
			var y = data.heights[k]
			var raised_site = k not in data.floors and k in sites and y-w.height(k)>.04
			if raised_site: a.box(x,y-.08,z,.96,.16,.96,'847266')
			if k in data.floors or raised_site:
				# Seat the cap inside even the thinnest deck, not on its walking face.
				var cap = y-.06
				for dx in [-.36,.36]:
					for dz in [-.36,.36]:
						var h = cap-w.terrain_height(Vector2(x+dx,z+dz))+.14
						if h>0: a.box(x+dx,cap-h*.5,z+dz,.14,h,.14,'655044')
			_draw_story(w,a,k,data)
			if k not in housing.cut and k+UP in upper().floors: _draw_story(w,a,k+UP,upper())
	if ghost: ghost.finish()

func _draw_story(w,a,k,s):
	var y = s.heights[k]
	var turn = s.turns[k]
	if _landing(k): carpentry.draw(a,k,y,'梯口',turn[0])
	elif k in s.floors: carpentry.draw(a,k,y,s.floors[k],turn[0])
	if k in s.sites:
		var site = site_at(k)
		var id = s.sites[k]
		if site and site.definition.action=='workshop':
			var start = a.transforms.size()
			w.forge.draw_station(a,k,y,id)
			carpentry.rotate(a,k,start,turn[1])
		elif k in housing.cut and site and site.definition.wall and k+Vector3i.BACK not in housing.cut:
			if k not in s.open: carpentry.draw(a,k,y,'剖墙',turn[1])
		else: carpentry.draw(a,k,y,id,turn[1],k in s.open,k in s.off)
	if k in s.roofs and k not in housing.cut: carpentry.draw(a,k,y,s.roofs[k],turn[2])
