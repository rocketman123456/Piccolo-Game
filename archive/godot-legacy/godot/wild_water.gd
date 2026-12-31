extends RefCounted

const Art = preload('res://art.gd')
const Bank = preload('res://water_bank.gd')
const DIR = [Vector3i.LEFT,Vector3i.RIGHT,Vector3i.FORWARD,Vector3i.BACK]
const Mountain = preload('res://mountain.gd')
const RIVER = ['山泉','山涧','溪流','河流']
const SPRING_Z = -69
const OUTLET_Z = 74
const WATER_DEPTH = .36
const RIVER_SLOPE = -.22
const WORKS = ['竹制水渠','石制水渠','水闸','水井','蓄水池','水车','洒水器','田埂']
static var RECIPES = preload('res://data/recipes/mountain.gd').sections.water
const WILD = {
	'山泉':['岩鱼','山女鱼'], '山涧':['岩鱼','山女鱼'], '溪流':['香鱼','河虾'],
	'河流':['鲤鱼','鲫鱼','鳗鱼'], '神社泉池':['锦鲤','御神锦鲤'], '野塘':['锦鲤','泥鳅','鲫鱼'],
	'瀑见潭':['岩鱼','山女鱼','河虾']
}
const BASINS = ['池塘','水田','蓄水池']
# Active seasons, minimum rod, hours (wrapping through midnight), minimum depth, temperature, pigment.
const FISH = {
	'岩鱼':['春秋冬',1,5,19,1,0,19,'647068'], '山女鱼':['春夏秋',1,4,17,1,4,22,'c79984'],
	'香鱼':['春夏秋',0,5,19,1,8,28,'d1c680'], '河虾':['春夏秋冬',0,16,9,1,0,30,'d88f73'],
	'鲤鱼':['春夏秋',0,4,21,1,6,30,'9c8264'], '鲫鱼':['春夏秋冬',0,0,24,1,0,30,'89a8ad'],
	'鳗鱼':['夏秋',2,18,5,2,10,30,'464259'], '锦鲤':['春夏秋冬',1,0,24,1,0,30,'f56930'],
	'御神锦鲤':['春秋',2,5,18,2,6,24,'ffcc40'], '泥鳅':['春夏秋',0,15,9,0,5,30,'876338'],
	'小鱼':['春夏秋冬',0,0,24,0,0,30,'b7e1cf'], '田螺':['春夏秋',0,0,24,0,7,30,'665536'],
	'灵鱼':['春夏秋冬',3,0,24,1,0,30,'a5fcfc'], '月光鱼':['春夏秋冬',3,19,5,1,0,30,'fff5a8']
}
var data := {}
var swimmers := {}
var pond_art = preload('res://pond_art.gd').new()
var scales := {}
var currents := {}
var wheels := {}
var clock := 0.0
var last_cell := Vector3i.MAX

func seed(w):
	data = {tiles={},levels={},flow={},irrigated={},closed={},storage={},stock={},traps={},fed={},deep={},record={}}
	_waterways(w)

func _waterways(w):
	for side in 2:
		for z in range(SPRING_Z,OUTLET_Z+1):
			var center = Mountain.river_x(z)
			var kind = '山泉' if z == SPRING_Z else ('山涧' if z < -17 else ('溪流' if z < 19 else '河流'))
			for x in range(center-2,center+3):
				var k = Vector3i(x,side,z)
				if k not in data.tiles and k not in data.levels: _natural(k,kind)
		_basin(w,side,Rect2i(-8,11,5,3),'神社泉池')
		_basin(w,side,Rect2i(-11,29,7,3),'野塘')
		for j in Mountain.POOL.size():
			var span = Mountain.POOL[j]
			for x in range(span.x,span.y+1):
				var k = Vector3i(x,side,j-5)
				data.levels[k] = Mountain.WATERLINE-WATER_DEPTH
				_natural(k,'瀑见潭')
	_reflow(w)

func _basin(w,side: int,area: Rect2i,kind: String):
	# Set the whole pool below its lowest bank, including diagonal shore vertices.
	var bed := INF
	var cells: Array[Vector3i] = []
	for x in range(area.position.x-1,area.end.x+1):
		for z in range(area.position.y-1,area.end.y+1):
			var k = Vector3i(x,side,z)
			bed = minf(bed,w.height(k))
			if not area.has_point(Vector2i(x,z)) or not w.valid(k): continue
			if k in data.tiles or k in data.levels: continue
			cells.append(k)
	for k in cells:
		data.levels[k] = bed-WATER_DEPTH-.22
		_natural(k,kind)

func _natural(k: Vector3i,kind: String):
	data.tiles[k] = kind
	if k in data.stock: return
	var school = {}
	for id in _native(k): school[id] = 2+posmod(hash(k)+hash(id),3)
	data.stock[k] = school

func _native(k: Vector3i) -> Array:
	if k.y == 1 and not paddy(k): return ['灵鱼','月光鱼']
	return WILD.get(data.tiles[k],['小鱼','田螺','泥鳅'])

func pond(k: Vector3i) -> bool:
	return k in data.flow and (data.tiles[k] in WILD or data.tiles[k] in BASINS)

func paddy(k: Vector3i) -> bool:
	return data.tiles.get(k) == '水田'

func wet(k: Vector3i) -> bool:
	if paddy(k): return k in data.flow
	return k in data.irrigated

func occupied(_w,k: Vector3i) -> bool:
	return k in data.tiles and not paddy(k)

func blocks(w,p: Vector2,k=w.key(p)) -> bool:
	return data.tiles.get(k) in ['水井','水车','水闸','蓄水池']

func running(k: Vector3i) -> bool:
	return data.tiles.get(k)=='水车' and k in data.flow

func powered(k: Vector3i) -> bool:
	for z in range(-3,4):
		for x in range(-3,4):
			if x*x+z*z<=9 and running(k+Vector3i(x,0,z)): return true
	return false
func milling(w) -> bool:
	var origin: Vector3i = w.key(w.player)
	for z in range(-3,4):
		for x in range(-3,4):
			var k = origin+Vector3i(x,0,z)
			if running(k) and w.player.distance_squared_to(w.pos(k))<=7.84: return true
	return false

# Only sources reached on the first pass refill tanks. Stored water may feed a
# disconnected branch but never recharges itself through a flat channel loop.
func _reflow(w):
	data.flow.clear()
	data.irrigated.clear()
	var queue = []
	for k in data.tiles:
		if data.tiles[k] in WILD or data.tiles[k] == '水井': queue.append(k)
	_flood(w,queue)
	queue.clear()
	for k in data.storage:
		if k in data.flow: data.storage[k] = 4
		elif data.storage[k] > 0: queue.append(k)
	_flood(w,queue)
	for k in data.flow:
		var kind = data.tiles[k]
		var radius = 3 if kind == '洒水器' else (2 if kind == '石制水渠' else 1)
		var head = (surface(w,k) if kind in WILD else w.height(k))+(.75 if kind=='洒水器' else .25)
		for z in range(-radius,radius+1):
			for x in range(-radius,radius+1):
				var n = k+Vector3i(x,0,z)
				if n in data.irrigated or data.tiles.get(n)=='田埂': continue
				if n in data.flow or w.height(n)<=head: data.irrigated[n] = true
		if kind in BASINS and not k in data.stock:
			data.stock[k] = {'小鱼':2,'田螺':2,'泥鳅':2} if kind == '水田' else {}
	last_cell = Vector3i.MAX
	w.forge.retime(w)

func _flood(w,queue: Array):
	for k in queue: data.flow[k] = true
	var index = 0
	while index < queue.size():
		var k: Vector3i = queue[index]
		index += 1
		for d in DIR:
			var n = k+d
			if n in data.flow or n in data.closed or not n in data.tiles or data.tiles[n] == '田埂': continue
			var head = surface(w,k) if data.tiles[k] in WILD else w.height(k)
			if w.height(n) > head+.001: continue
			data.flow[n] = true
			queue.append(n)

func _depth(k: Vector3i) -> int:
	if paddy(k): return 0
	return 2 if data.tiles[k] in ['河流','神社泉池','蓄水池'] or k in data.deep else 1

func _temp(w,k: Vector3i) -> int:
	var t = {'春':15,'夏':26,'秋':17,'冬':4}[w.season]
	if data.tiles[k] in ['山泉','山涧']: t -= 7
	if w.weather == '雨': t -= 2
	return maxi(0,t)

func _size(k: Vector3i) -> int:
	var n = 0
	for id in data.stock[k]: n += data.stock[k][id]
	return n

func _capacity(k: Vector3i) -> int:
	return 6+4*_depth(k)

func _farm(k: Vector3i) -> Dictionary:
	if data.has('farms') and k in data.farms: return data.farms[k]
	var farm = {silt=0,plants=false,reserve=0,fry={},growth={}}
	data.get_or_add('farms',{})[k] = farm
	return farm

func _quality(k: Vector3i) -> int:
	if data.tiles[k] in WILD: return 3
	var clean = 2 if _size(k) < _capacity(k)-1 else 1
	var farm = _farm(k)
	for d in DIR:
		if k+d in data.flow and not data.tiles[k+d] in BASINS:
			clean += 1
			break
	return clampi(clean+int(farm.plants)-farm.silt,0,3)

func rice_fish(k: Vector3i) -> bool:
	return paddy(k) and pond(k) and k in data.stock and _size(k)>0 and _quality(k)>0

func _adults(k: Vector3i,id: String) -> int:
	var total = data.stock[k].get(id,0)
	return total if data.tiles[k] in WILD else total-_farm(k).fry.get(id,0)

func _fish_scale(k: Vector3i,id: String) -> float:
	if data.tiles[k] in WILD: return .024
	if not _adults(k,id): return .013
	return .022+_farm(k).growth.get(id,0)*.004

func _grade(k: Vector3i,id: String) -> int:
	if data.tiles[k] in WILD: return int(FISH[id][1]>=2)
	return mini(_farm(k).growth.get(id,0),maxi(0,_quality(k)-1))

func _breed(w,k: Vector3i,school):
	var farm = _farm(k)
	if not pond(k):
		school.clear(); farm.fry.clear(); farm.growth.clear()
		farm.silt = 0
		return
	var food = str(data.fed.get(k,''))
	if farm.reserve and not food and _size(k)>0 and _quality(k)>0:
		farm.reserve -= 1
		food = '鱼饵'
	if farm.plants or w.weather=='雨' or not food:
		farm.silt = maxi(0,farm.silt-1)
	for id in school:
		if school[id]<=0:
			farm.growth.erase(id)
			continue
		if not _suitable(w,k,id):
			farm.growth[id] = maxi(0,farm.growth.get(id,0)-1)
			continue
		farm.fry.erase(id)
		if not food: continue
		farm.growth[id] = mini(2,farm.growth.get(id,0)+(2 if food=='蚯蚓' else 1))
		if school[id]>=2 and _size(k)<_capacity(k):
			school[id] += 1
			farm.fry[id] = 1
	if food and not farm.plants and food!='蚯蚓': farm.silt = mini(3,farm.silt+1)
	if paddy(k) and not food:
		for id in _native(k):
			if _size(k)<_capacity(k) and school.get(id,0)<2 and _suitable(w,k,id): school[id] = school.get(id,0)+1

func _suitable(w,k: Vector3i,id: String) -> bool:
	var f = FISH[id]
	var t = _temp(w,k)
	return w.season in f[0] and _depth(k)>=f[4] and t>=f[5] and t<=f[6] and _quality(k)>=mini(f[1]+1,3)

func _biting(w,k: Vector3i,id: String,hour: int) -> bool:
	if id=='御神锦鲤' and w.town.shrine.stage<3: return false
	if not _suitable(w,k,id): return false
	var f = FISH[id]
	return (hour>=f[2] and hour<f[3]) if f[2]<f[3] else (hour>=f[2] or hour<f[3])

func day(w):
	for k in data.storage:
		data.storage[k] = 4 if w.weather == '雨' else maxi(0,data.storage[k]-1)
	if data.storage: _reflow(w)
	last_cell = Vector3i.MAX
	for k in data.stock:
		var school = data.stock[k]
		if data.tiles[k] in WILD:
			for id in _native(k):
				if school.get(id,0)<3 and _suitable(w,k,id): school[id] = school.get(id,0)+1
		else: _breed(w,k,school)
		if k in data.traps and data.traps[k] == '':
			for id in school:
				if _adults(k,id)>0 and FISH[id][1]<=1 and _suitable(w,k,id):
					data.get_or_add('trap_grades',{})[k] = _grade(k,id)
					_remove_fish(k,id)
					data.traps[k] = id
					break
	data.fed.clear()

func _place(w,k: Vector3i,kind: String) -> String:
	if not w.available(k) or k in data.tiles: return '请对准山道和建筑外的空地'
	if kind in ['水井','水车','水闸','蓄水池'] and w.key(w.player)==k: return '请站在空地旁铺设'
	if kind in WORKS:
		if not w.take(kind): return '先制作'+kind
		w.animate_tool('hammer',k)
	else:
		if not w.use_tool('铲',0,k): return '需要铲子'
		if kind == '整平':
			data.levels[k] = w.height(w.key(w.player))
			_reflow(w)
			w.dirty()
			return '已整平至脚下标高 %.2f 米' % data.levels[k]
		if kind == '水田':
			data.levels[k] = w.height(w.key(w.player))
		else: data.levels[k] = w.height(k)-.2
	data.tiles[k] = kind
	if kind == '蓄水池': data.storage[k] = 0
	_reflow(w)
	w.dirty()
	if kind == '田埂': return '田埂已筑好，隔开两侧水路'
	return kind+(' · 已通水' if k in data.flow else ' · 未通水，请由高向低引水')

func _remove(w,k: Vector3i) -> String:
	if w.build.has_at(k,'木桥'): return '请先拆除水面上的木桥'
	if k in data.traps: return '请先收回鱼篓'
	if paddy(k) and not w.available(k): return '请先清理作物与耕地'
	var kind = data.tiles[k]
	if kind == '水车' and w.forge.busy(k): return '磨坊还在加工'
	if not w.use_tool('铲',0,k): return '需要铲子'
	if kind in WORKS: w.give(kind)
	if kind in ['水田','池塘']: data.levels.erase(k)
	if data.has('farms') and k in data.farms:
		if data.farms[k].reserve: w.give('鱼饵',data.farms[k].reserve)
		data.farms.erase(k)
	for group in [data.tiles,data.closed,data.storage,data.stock,data.deep,data.fed]: group.erase(k)
	_reflow(w)
	w.dirty()
	return '已拆除'+kind

func _toggle(w,k: Vector3i) -> String:
	if not data.closed.erase(k): data.closed[k] = true
	_reflow(w)
	w.dirty()
	return '已截水' if k in data.closed else '已放水'

func _fill(w,k: Vector3i) -> String:
	if not w.take('清水',4): return '需要清水 ×4'
	w.animate_tool('pour',k)
	data.storage[k] = 4
	_reflow(w)
	w.dirty()
	return '已注满，可供水四天'

func _deepen(w,k: Vector3i) -> String:
	if w.build.has_at(k,'木桥'): return '请先拆除水面上的木桥'
	if not w.use_tool('铲',1,k): return '需要石铲或更好的铲子'
	data.deep[k] = true
	data.levels[k] -= .25
	_reflow(w)
	w.dirty()
	return '已挖成深池，可养深水鱼'

func _draw_water(w,k=w.target()) -> String:
	var n = 8 if w.count('水桶') or w.count('水壶') else 2
	var can = w.held=='水壶' or (w.held!='水桶' and not w.count('水桶') and w.count('水壶'))
	w.animate_tool('refill' if can else ('bucket' if n==8 else 'reach'),k)
	w.give('清水',n)
	return '汲取清水 ×%d' % n

func _remove_fish(k: Vector3i,id: String):
	data.stock[k][id] -= 1
	if data.tiles[k] in BASINS and not data.stock[k][id]: _farm(k).growth.erase(id)

func _land(w,id: String,live: bool,quality: int):
	if live: w.flora.award(w,'活鱼桶·'+id,1,quality)
	else:
		w.flora.award(w,'鱼',1,quality)
		if id in ['灵鱼','月光鱼']: w.give('月露')
	data.record[id] = data.record.get(id,0)+1
	last_cell = Vector3i.MAX

func _cast(w,k: Vector3i,method: String) -> String:
	var net = method == '渔网'
	var bait = method == '鱼饵'
	var grade = 1 if net else w.tool('钓竿')
	if net and not w.count('渔网'): return '需要渔网'
	if grade < 0: return '需要钓竿'
	if bait and not w.take('鱼饵'): return '需要鱼饵'
	if not net: w.use_tool('钓竿',0,k)
	else:
		w.animate_tool('net',k)
		w.energy = maxf(0,w.energy-3)
	var haul = PackedStringArray()
	var school = data.stock[k]
	var eligible = []
	for id in school:
		if _adults(k,id)>0 and grade>=FISH[id][1] and _biting(w,k,id,w.hour): eligible.append(id)
	var count = 3 if net else (2 if bait else 1)
	for i in count:
		if not eligible: break
		var id = eligible[posmod(hash(k)+int(w.minutes)+i,eligible.size())]
		var quality = _grade(k,id)
		_remove_fish(k,id)
		if not _adults(k,id): eligible.erase(id)
		haul.append(w.flora.QUALITY[quality]+id)
		_land(w,id,false,quality)
	w.advance(12 if net else (3 if bait else 8))
	return '没咬钩，看看鱼讯与竿级' if not haul else '渔获入袋 · '+'、'.join(haul)

func _bucket(w,k: Vector3i,id: String) -> String:
	if not pond(k) or not _adults(k,id): return '没有可捕捞的成鱼'
	if not _biting(w,k,id,w.hour): return '此刻不在浅滩，查看鱼讯'
	if FISH[id][1]>=2 and w.tool('钓竿')<FISH[id][1]: return '需要更好的钓竿诱鱼靠岸'
	if not w.take('水桶'): return '需要空水桶'
	w.animate_tool('bucket',k)
	_land(w,id,true,_grade(k,id))
	_remove_fish(k,id)
	return id+'已装桶，可在通水的池塘放养'

func _release(w,k: Vector3i,id: String) -> String:
	if _depth(k)<FISH[id][4]: return '水太浅，请挖深池塘'
	if not pond(k) or data.tiles[k] not in BASINS: return '请先给自家池塘或水田通水'
	if _size(k)>=_capacity(k): return '池中已满'
	var quality = w.flora.grade(w,'活鱼桶·'+id)
	if not w.exchange({'活鱼桶·'+id:1},{'水桶':1}): return '没有装桶的'+id
	w.animate_tool('pour',k)
	var farm = _farm(k)
	farm.growth[id] = mini(quality,farm.growth.get(id,0)) if data.stock[k].get(id,0) else quality
	data.stock[k][id] = data.stock[k].get(id,0)+1
	last_cell = Vector3i.MAX
	return '已放养'+id+'，两尾以上可投饵繁育'

func _feed(w,k: Vector3i,food='鱼饵') -> String:
	if not pond(k) or data.tiles[k] not in BASINS or not _size(k): return '请先通水放养'
	if k in data.fed: return '今天已投喂'
	if not _quality(k): return '水质过差，先换水'
	if not w.take(food): return '需要'+food
	data.fed[k] = food
	w.dirty(k)
	return '已投喂，适温且水质达标的成对鱼儿次日繁殖，鱼苗再养一天可捕'

func _care(w,k: Vector3i,action: String) -> String:
	var farm = _farm(k)
	match action:
		'植草':
			if farm.plants: return '池中已有水草'
			if not w.take('杂草',3): return '需要杂草×3'
			farm.plants = true
		'换水':
			if not farm.silt: return '没有积污'
			if not w.take('清水',2): return '需要清水×2'
			w.animate_tool('pour',k)
			farm.silt = 0
		'备饵':
			if farm.reserve>6: return '存饵上限九份'
			if not w.take('鱼饵',3): return '需要鱼饵×3'
			farm.reserve += 3
	w.dirty(k)
	return action+'完成，水质 %d/3，余饵 %d'%[_quality(k),farm.reserve]

func _trap(w,k: Vector3i) -> String:
	if k in data.traps:
		var id = data.traps[k]
		data.traps.erase(k)
		w.give('鱼篓')
		if id:
			var saved = data.get_or_add('trap_grades',{})
			_land(w,id,false,saved.get(k,0))
			saved.erase(k)
		w.dirty()
		return '鱼篓已收回 · '+(id if id else '空篓')
	if not w.pay({'鱼篓':1,'鱼饵':1}): return '需要鱼篓与鱼饵各一'
	data.traps[k] = ''
	w.dirty()
	return '已下篓，明天来收'

func _focus(w):
	if w.target() in data.tiles: return w.target()
	return w.near(data.tiles,1.65)

func quick_action(w,k,c) -> String:
	var kind = data.tiles.get(k)
	if w.held in ['水壶','水桶'] and (kind in WILD or kind=='水井'):
		c.quick = _draw_water.bind(w,k)
		return '汲取清水 · '+kind
	if pond(k):
		var method = '钓竿' if w.held.ends_with('钓竿') else w.held
		if method in ['钓竿','鱼饵','渔网']:
			c.quick = _cast.bind(w,k,method)
			return {'钓竿':'垂钓 · 8 分钟','鱼饵':'挂饵钓 · 3 分钟','渔网':'撒网 · 12 分钟'}[method]
	return ''

func prompt(w) -> String:
	if w.held in WORKS: return '铺设'+w.held
	var k = _focus(w)
	if k == null or (paddy(k) and w.flora.occupied(w,k)): return ''
	return data.tiles[k]+(' · 取水与垂钓' if pond(k) else ' · 水利')

func interact(w) -> bool:
	if not prompt(w): return false
	if w.held in WORKS: w.say(_place(w,w.target(),w.held))
	else: menu(w)
	return true

func _works_menu(w):
	var k = w.target()
	var options = {}
	for id in ['整平','水田','池塘']:
		options[{'整平':'整平至脚下标高','水田':'开梯田 · 平整并围埂','池塘':'开挖一格池塘'}[id]+'　·　铲'] = _place.bind(w,k,id)
	for id in WORKS: options['铺设'+id+'　×%d' % w.count(id)] = _place.bind(w,k,id)
	w.menu('水利　前方 %.2f 米　脚下 %.2f 米' % [w.height(k),w.height(w.key(w.player))],options,_works_menu.bind(w))

func _fish_menu(w,k: Vector3i):
	var options = {}
	for id in data.stock[k]:
		var f = FISH[id]
		var n = data.stock[k][id]
		var label = '%s ×%d　%s %02d–%02d 时　%s竿　%d–%d℃' % [id,n,f[0],f[2],f[3],w.GRADES[f[1]],f[5],f[6]]
		if not n: continue
		var adults = _adults(k,id)
		if n>adults: label+=' · 含鱼苗 %d'%(n-adults)
		if adults:
			label+=' · '+w.flora.QUALITY[_grade(k,id)]
			if data.tiles[k] in BASINS: label+=['小型','中型','大型'][_farm(k).growth.get(id,0)]
		options[label+(' · 可装桶' if adults and _biting(w,k,id,w.hour) else ' · 潜藏')] = _bucket.bind(w,k,id)
	var title = '选鱼装桶 · %s水 %d℃ 水质 %d/3' % [['浅','中','深'][_depth(k)],_temp(w,k),_quality(k)]
	if data.tiles[k] in BASINS:
		var farm = _farm(k)
		title+=' · %d/%d尾 · 积污%d'%[_size(k),_capacity(k),farm.silt]
		for id in FISH:
			if w.count('活鱼桶·'+id): options['放养 '+id] = _release.bind(w,k,id)
		if not k in data.fed:
			options['投喂鱼饵 · 成对繁殖，积污＋1'] = _feed.bind(w,k)
			options['投喂蚯蚓 · 快速育肥，不积污'] = _feed.bind(w,k,'蚯蚓')
		else: title+=' · 已投喂'
		options['自动投喂 · 存鱼饵×3 · 余%d/9'%farm.reserve] = _care.bind(w,k,'备饵')
		if not farm.plants: options['种水草 · 杂草×3 · 净水防积污'] = _care.bind(w,k,'植草')
		if farm.silt: options['换水 · 清水×2 · 清除积污'] = _care.bind(w,k,'换水')
	w.menu(title,options,_fish_menu.bind(w,k))

func _guide(w):
	var options = {}
	for id in FISH:
		var f = FISH[id]
		var habitat = '水田'
		for kind in WILD:
			if id in WILD[kind]: habitat = kind
		if f[1] == 3: habitat = '里世界'
		options['%s　%s　%s %02d–%02d 时　%s竿　已捕 %d' % [id,habitat,f[0],f[2],f[3],w.GRADES[f[1]],data.record.get(id,0)]] = _details.bind(id)
	w.menu('山川鱼谱　·　选择查看习性',options,_guide.bind(w))

func _details(id: String) -> String:
	if id=='御神锦鲤': return '供奉板三次修复后现身　6–24℃　深水　水质 3'
	var f = FISH[id]
	return '%s　%d–%d℃　至少%s水　水质 ≥ %d' % [id,f[5],f[6],['浅','中','深'][f[4]],mini(3,f[1]+1)]

func menu(w):
	var k = _focus(w)
	var options = {}
	var title = '水利与渔事　·　神社泉池在西南（-5, 11）'
	if w.player.distance_to(Vector2(-8,7))<=2.5: options['手水舍 · 汲取清水'] = _draw_water.bind(w)
	if k != null:
		var kind = data.tiles[k]
		title = '%s（%d, %d）　%.2f 米　%s' % [kind,k.x,k.z,w.height(k),'通水' if k in data.flow else '无水']
		if kind in WILD or kind == '水井': options['汲取清水　·　水桶或水壶可多取'] = _draw_water.bind(w,k)
		if k in data.stock and not pond(k) and _size(k)>0: title += ' · 断水过夜鱼会死亡'
		if k in data.traps: options['收回鱼篓　'+data.traps[k]] = _trap.bind(w,k)
		if pond(k):
			options['垂钓　·　8 分钟'] = _cast.bind(w,k,'钓竿')
			options['挂饵钓双尾　·　3 分钟'] = _cast.bind(w,k,'鱼饵')
			options['鱼讯 / 水桶捕捉 / 放养与投喂　·　现有 %d 尾' % _size(k)] = _fish_menu.bind(w,k)
			options['撒渔网　·　12 分钟'] = _cast.bind(w,k,'渔网')
			if not k in data.traps: options['放鱼篓　·　需鱼饵'] = _trap.bind(w,k)
		if kind in ['水闸','水田']: options['开闸引水' if k in data.closed else '关闭进水口并排水'] = _toggle.bind(w,k)
		if kind == '蓄水池': options['注水　·　清水 ×4　余 %d/4 天' % data.storage[k]] = _fill.bind(w,k)
		if kind == '池塘' and not k in data.deep: options['加深池底　·　石铲'] = _deepen.bind(w,k)
		if kind == '水车':
			if running(k): options['水力磨坊　·　双倍速度'] = w.forge.station.bind(w,k,'磨坊')
			elif w.forge.busy(k): options['已排作业转为常速　·　查看排程'] = w.forge._queues.bind(w)
			options['水力范围　·　三格内的锯木、切石、磨坊、织布和造纸'] = _instructions
		if not kind in WILD: options['拆除或填平　·　池中鱼将流失'] = _remove.bind(w,k)
	options['面前地块 · 整平 / 挖塘 / 梯田 / 铺水路'] = _works_menu.bind(w)
	options['山川鱼谱'] = _guide.bind(w)
	options['引水须知'] = _instructions
	w.menu(title,options,menu.bind(w))

func _instructions() -> String:
	return '泉井沿相邻水路向平地或低处供水。竹渠润田一格，石渠两格，洒水器三格；水田须直接接水。通水水车让三格内机械加倍运转。'

func surface(w,k: Vector3i) -> float:
	return w.height(k)+(WATER_DEPTH if data.tiles.get(k) in WILD else .065)

func _conduit(w,a,k: Vector3i,h: float,wet_tile: bool):
	var bamboo = data.tiles[k]=='竹制水渠'
	var material = '86954c' if bamboo else '838887'
	var x = k.x
	var z = k.z
	a.box(x,h+.067,z,.54,.136,.54,material)
	if wet_tile: a.box(x,h+.14,z,.37,.035,.37,'=5db4bf')
	for d in DIR:
		if not k+d in data.tiles or data.tiles[k+d]=='田埂': continue
		var step = clampf(w.height(k+d)-h,-2.5,2.5)
		for s in range(1,4):
			var t = .105+s*.115
			var y = h+t*step
			var u = x+t*d.x
			var v = z+t*d.z
			var dy = .14+absf(step)*.12
			a.box(u,y+.055,v,.13 if d.x else .5,dy,.13 if d.z else .5,material)
			a.box(u,y+.09,v,.134 if d.x else .32,dy,.134 if d.z else .32,'=58abbb' if wet_tile else '645040')
		for side in [-1,1]:
			a.box(x+d.x*.3+side*.21*d.z,h+.175+step*.3,z+d.z*.3+side*.21*d.x,.17 if d.x else .08,.08,.17 if d.z else .08,'bdc36e' if bamboo else 'a2a499')

func draw(w,a,c: Vector2i):
	var bank = Bank.new(w.other)
	for z in range(c.y*16,c.y*16+16):
		for x in range(c.x*16,c.x*16+16):
			var k = Vector3i(x,int(w.other),z)
			if not k in data.tiles: continue
			var kind = data.tiles[k]
			var h = w.height(k)
			var flowing = k in data.flow
			if kind in WILD or kind in BASINS:
				var bridge = w.build.has_at(k,'木桥')
				if kind in WILD: bank.natural(w,k,surface(w,k),kind in RIVER,bridge)
				else: bank.basin(w,k,kind,flowing,_depth(k)==2,bridge)
				if kind=='山泉' and not bridge:
					var n = absi(x-Mountain.river_x(z))
					bank.rock(Vector3(x,h+.38,z-.63),Vector2(.79,.53),.91-.22*n,x*.33,n,true)
					if n==0:
						for i in range(-3,4):
							var fall = .51+.08*cos(i*2.6)
							a.box(x+i*.072,h+.36+fall*.5,z-.09+.02*sin(i),.073,fall,.11,'=99e1e3' if i%2 else '=68b9c9')
							a.box(x+i*.087,h+.402,z+.025*cos(i),.105,.083,.155,'d2f6ed')
				elif kind in WILD and kind not in RIVER and not bridge:
					for d in DIR:
						if k+d in data.tiles: continue
						var pick = posmod(hash(k+d*17),113)
						if pick%4==0:
							var pad = Vector3(x,surface(w,k),z)-Vector3(d)*.19
							for j in 3:
								var angle = j*2.1+pick
								var u = pad.x+.155*cos(angle)
								var v = pad.z+.155*sin(angle)
								a.box(u,pad.y+.014,v,.18,.024,.165,'589375' if k.y else '64904e')
								if j==1: a.box(u,pad.y+.061,v,.095,.078,.096,'eebbc3' if not k.y else '91ddfa')
						break
				if flowing and not bridge and data.has('farms') and k in data.farms and data.farms[k].plants:
					for j in 3: a.box(x+.31,surface(w,k)+.016,z+.16*j-.24,.16,.03,.14,'72a15c')
				if k in data.traps:
					h = surface(w,k)-.065
					for i in 5: a.box(x-.25+i*.06,h+.16,z,.036,.2,.34,'c59656')
					a.box(x-.125,h+.21,z,.33,.034,.35,'6b4e35')
				continue
			if kind=='田埂':
				a.box(x,h+.095,z,1,.21,1,'886c4a')
				a.box(x,h+.24,z,.97,.09,.96,'99a259')
				continue
			if kind=='水井':
				for d in DIR:
					a.box(x+d.x*.43,h+.23,z+d.z*.43,.14 if d.x else 1.,.46,.14 if d.z else 1.,'8a8e87')
				a.box(x,h+.26,z,.74,.08,.74,'=30738c')
				for i in [-1,1]: a.box(x+i*.4,h+.86,z,.1,1.12,.11,'865b3d')
				a.box(x,h+1.41,z,1.15,.1,.84,'523d35')
				a.box(x,h+1.51,z,1.13,.11,.5,'995438')
				a.box(x,h+.93,z,.034,.89,.034,'c89965')
				continue
			_conduit(w,a,k,h,flowing)
			match kind:
				'水闸':
					for i in [-1,1]: a.box(x+i*.32,h+.55,z,.12,1.1,.16,'644535')
					a.box(x,h+(.38 if k in data.closed else .84),z,.57,.48,.09,'ab7346')
					a.box(x,h+1.13,z,.95,.085,.16,'daae68')
				'水车':
					for i in [-1,1]: a.box(x,h+.35,z+i*.31,.16,.71,.16,'7a5636')
					a.box(x,h+.68,z,.18,.18,1.02,'ad8d60')
				'洒水器':
					a.box(x,h+.42,z,.09,.58,.09,'@a65e34')
					a.box(x,h+.72,z,.42,.085,.12,'@d49656')
					if flowing:
						for i in 8:
							var p = Vector2.from_angle(i*PI*.25)
							for j in 3: a.box(x+p.x*(.4+j*.4),h+.87-j*.17,z+p.y*(.4+j*.4),.046,.061,.046,'abe4ff77')

	bank.finish(a)

func reset(_w):
	for set_of_nodes in [swimmers,wheels,currents]:
		for node in set_of_nodes.values():
			if is_instance_valid(node): node.queue_free()
		set_of_nodes.clear()
	last_cell = Vector3i.MAX

func _actor(w):
	var a = Art.new()
	a.sight = w.town.world.sight
	a.cube = w.town.world.cube
	w.layer.add_child(a)
	return a

func _wheel(w,k: Vector3i):
	var a = _actor(w)
	a.position = Vector3(k.x,w.height(k)+.68,k.z)
	for i in 12:
		var angle = TAU*i/12
		var rim = Vector3(cos(angle),sin(angle),0)*.5
		a.box(rim.x,rim.y,0,.12,.28,.44,'b58250')
		a.transforms[-1] = Transform3D(Basis(Vector3.BACK,angle)*a.transforms[-1].basis,rim)
		if i%2: continue
		a.box(0,0,0,1,.06,.09,'805334')
		a.transforms[-1] = a.transforms[-1].rotated(Vector3.BACK,angle*.5)
	a.finish()
	wheels[k] = a

func swimmer_height(w,k: Vector3i,p: Vector2) -> float:
	if data.tiles[k] in RIVER: return surface(w,k)+RIVER_SLOPE*(p.y-k.z)
	if data.tiles[k] in WILD: return surface(w,k)
	return w.terrain_height(p)+.065

func _fish(w,k: Vector3i,id: String):
	var a = Sprite3D.new()
	a.texture = pond_art.sheet(id,FISH[id][7])
	a.hframes = 8
	a.texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST
	a.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	if not scales.has(id):
		var material := StandardMaterial3D.new()
		material.texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST
		material.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		material.albedo_texture = a.texture
		material.albedo_color = Color(.86,.96,1.,.9)
		material.roughness = .32
		material.metallic_specular = .36
		if FISH[id][1] == 3:
			material.albedo_color = Color(.48,.48,.48,.75)
			material.emission_enabled = true
			material.emission_texture = a.texture
			material.emission_energy_multiplier = .87
		scales[id] = material
	a.material_override = scales[id]
	a.pixel_size = _fish_scale(k,id)
	w.layer.add_child(a)
	a.set_meta('fish',id)
	swimmers[k] = a

func _current(w,k: Vector3i):
	var a = _actor(w)
	var foam = '9ad5d5' if not k.y else 'a2bcff88'
	a.box(0,0,0,.26,.012,.054,foam)
	a.box(.17,RIVER_SLOPE*.1,.1,.095,.012,.04,foam)
	a.finish()
	currents[k] = a

func _visible(w,origin: Vector3i):
	for nodes in [swimmers,wheels,currents]:
		var wheel = is_same(nodes,wheels)
		for k in nodes.keys():
			if k.y==origin.y and absi(k.x-origin.x)<=10 and absi(k.z-origin.z)<=10:
				if wheel and data.tiles.get(k)=='水车': continue
				if is_same(nodes,currents) and data.tiles.get(k) in RIVER: continue
				if is_same(nodes,swimmers) and pond(k):
					var fish = nodes[k].get_meta('fish')
					if data.stock[k].get(fish,0)>0:
						nodes[k].pixel_size = _fish_scale(k,fish)
						continue
			nodes[k].queue_free()
			nodes.erase(k)
	for z in range(-10,11):
		for x in range(-10,11):
			var k = origin+Vector3i(x,0,z)
			if data.tiles.get(k)=='水车' and not k in wheels: _wheel(w,k)
			if data.tiles.get(k) in RIVER and k not in currents and posmod(hash(k),5)==0: _current(w,k)
			if not pond(k) or k in swimmers: continue
			if data.tiles[k] in WILD and posmod(hash(k),4)!=0: continue
			var species = []
			for id in data.stock[k]:
				if data.stock[k][id]: species.append(id)
			if species: _fish(w,k,species[posmod(hash(k)+w.days,species.size())])

func tick(w,delta: float):
	clock += delta
	var cell = w.key(w.player)
	if cell != last_cell:
		_visible(w,cell)
		last_cell = cell
	for k in wheels:
		if k in data.flow: wheels[k].rotate_z(delta*1.45)
	for k in currents:
		var phase = fposmod(clock*.72+posmod(hash(k),101)*.01,1.)
		var dz = phase-.5
		currents[k].position = Vector3(k.x,surface(w,k)+.012+RIVER_SLOPE*dz,k.z+dz)
		currents[k].scale.x = maxf(.01,sin(PI*phase))
	for k in swimmers:
		var a: Sprite3D = swimmers[k]
		var id = a.get_meta('fish')
		var snail = id=='田螺'
		var t = clock*(.13 if snail else 1.15)+posmod(hash(k),56)
		if id=='河虾': t += .12*sin(5*t)
		var p = w.pos(k)+Vector2.from_angle(t)*(.14 if snail else .247)
		if not snail: a.frame = int(t*13)%8
		a.position = Vector3(p.x,swimmer_height(w,k,p)+.019,p.y)
		var yaw = -t-PI*.5+(.025 if snail else .095)*sin(6*t)
		var pose = Basis(Vector3.UP,yaw)*Basis(Vector3.RIGHT,-PI/2)
		if data.tiles[k] in RIVER: pose = Basis(Vector3.RIGHT,-atan(RIVER_SLOPE))*pose
		a.basis = pose
