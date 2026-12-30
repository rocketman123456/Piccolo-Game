extends RefCounted

const BENCHES = ['简易工作台','木工工作台','匠人工作台','神匠工作台']
const PLACES = ['简易工作台','木工工作台','匠人工作台','神匠工作台','锯木台','切石台','熔炉','炭窑','陶窑','铁砧','织布机','造纸台','磨坊','料理台','燃气灶','电饭锅','烤炉','篝火','发酵缸','晒架','神具制作台']
const HEAT = ['熔炉','炭窑','陶窑','燃气灶','烤炉','篝火']
const CONSUMABLES = preload('res://data/inventory/wild.tres')
const TOOL_BOOK = preload('res://data/recipes/tools.tres')
const Mountain = preload('res://data/recipes/mountain.gd')
const CAPACITY = 6
const MACHINES = ['锯木台','切石台','磨坊','织布机','造纸台']
static var FUELS = CONSUMABLES.fuels
static var EFFECTS = CONSUMABLES.effects
static var FOOD := {}
static var CHARMS := {}
static var GRADE := []
static var HEAD := []
static var TOOL_STATIONS := []
static var TOOLS = TOOL_BOOK.kinds
static var RECIPES = Mountain.sections.forge
static var BONUS = Mountain.bonus
var data := {}
var recipes := []
var sources := {}
var tools := {}
var depot = preload('res://wild_logistics.gd').new()
const RICE = {'稻秧':'水稻种子','灵稻秧':'灵稻种子','水稻':'稻束','灵稻':'灵稻束','稻谷':'水稻','稻米':'稻谷','大米':'水稻'}

static func _static_init():
	for item in CONSUMABLES.entries:
		if item.charm:
			CHARMS[item.id] = [item.effect,item.minutes]
		else:
			var meal = [item.satiety,item.energy]
			if item.effect: meal.append_array([item.effect,item.minutes])
			FOOD[item.id] = meal
	for tier in TOOL_BOOK.entries:
		GRADE.append(tier.prefix)
		HEAD.append(tier.material)
		TOOL_STATIONS.append(tier.station)

func seed(_w):
	data.clear()
	recipes.clear()
	sources.clear()
	tools.clear()
	for section in Mountain.sections:
		for recipe in Mountain.sections[section]: _register(recipe)
	for grade in GRADE.size():
		var tier = TOOL_BOOK.entries[grade]
		for kind in TOOLS:
			var id = GRADE[grade]+kind
			tools[id] = grade
			var cost = TOOL_BOOK.base_cost.duplicate()
			cost[HEAD[grade]] = tier.amount
			cost.merge(tier.extra)
			if kind in TOOL_BOOK.corded: cost.merge(TOOL_BOOK.cord_cost)
			var station = '' if kind in tier.handcraft else TOOL_STATIONS[grade]
			_register([id,1,cost,station,0 if station.is_empty() else tier.minutes])

func _register(r):
	recipes.append(r)
	if not sources.has(r[0]): sources[r[0]] = []
	sources[r[0]].append(r)
	for id in BONUS.get(r[3]+r[0],{}):
		if not sources.has(id): sources[id] = []
		sources[id].append(r)

# One FIFO per physical workstation. Times are absolute so trips, loading and
# advancing several days all use the same completion path.
func busy(k:Vector3i) -> bool:
	return data.has(k)

func update(w):
	var rules = w.build.data.get('production')
	if not data and not rules: return
	# 有自动生产时按交货时刻推进，跨夜也可将上游成品接入下一台机器。
	if not rules:
		_finish(w,w.minutes)
		return
	while true:
		var next = INF
		for k in data: next = minf(next,data[k][0].end)
		if next>w.minutes: break
		_finish(w,next)
		_refill(w,rules,next)
		if next==w.minutes: return
	_refill(w,rules,w.minutes)

func _finish(w,until):
	var finished = null
	for k in data:
		var queue = data[k]
		while queue and queue[0].end<=until: _deliver(w,queue.pop_front())
		if not queue:
			if finished==null: finished = []
			finished.append(k)
			w.dirty(k if k.y<2 else null)
	if finished:
		for k in finished: data.erase(k)

func _deliver(w,job):
	var box = job.get('box')
	if box!=null and box not in w.build.store_map(box): box = null
	for id in job.goods:
		if id==job.product and job.has('grades'):
			for grade in 3:
				if job.grades[grade]: depot.give(w,box,id,job.grades[grade],grade)
		else: depot.give(w,box,id,job.goods[id],0)

func _refill(w,rules,now):
	for k in rules:
		if busy(k): continue
		var rule = rules[k]
		var r = rule.recipe
		var site = w.build.site_map(k).get(k,'')
		if site!=rule.site and not (rule.site=='磨坊' and w.water.running(k)):
			rule.status = '设施已移除或停水'
			continue
		var shop = _shop(w,k,rule.site,true)
		if shop.issue:
			rule.status = shop.issue
			continue
		if rule.target:
			var stock = w.build.store_map(shop.out)[shop.out].get(r[0],0)
			for p in data:
				for job in data[p]:
					if job.get('box')==shop.out: stock += job.goods.get(r[0],0)
			if stock>=rule.target:
				rule.status = '库存充足'
				continue
		var q = _quote(w,r,{k:shop},k,rule.fuel)
		rule.status = q.issue
		if not q.issue: _make(w,r,q,now)

# 水路变化只缩放未完成的工时。旧存档排在前面的作业仍按原时间交货。
func retime(w):
	if data.is_empty(): return
	update(w)
	for k in data:
		var queue = data[k]
		if not queue.back().has('powered'): continue
		var powered = w.water.powered(k)
		if powered==queue.back().powered: continue
		var start = w.minutes
		for job in queue:
			if not job.has('powered'):
				start = job.end
				continue
			job.end = start+(job.end-start)*(.5 if powered else 2.)
			job.powered = powered

func _destination(w,k) -> String:
	if k==null or k not in w.build.store_map(k): return '背包'
	return depot.label(w,k)

func _matches(id:String,need:String) -> bool:
	return id == need or (need in BENCHES and BENCHES.find(id) > BENCHES.find(need))

func _places(w) -> Dictionary:
	var found = {}
	if not w.town.precinct.active or w.town.mystery: return found
	var p = w.player
	var origin = w.key(p)
	if w.town.precinct.inside:
		if w.at('御厨房'): found[w.key(w.town.precinct.HALL['御厨房'])] = '御厨房'
		return found
	var camp = w.town.precinct.GROUNDS['松风坪']
	if not w.build.upstairs(w) and p.distance_to(camp) <= 2.8: found[w.key(camp)] = '篝火'
	for z in range(-3,4):
		for x in range(-3,4):
			var k = origin + Vector3i(x,0,z)
			if p.distance_squared_to(w.pos(k)) > 7.84: continue
			k = w.build.active_key(w,k)
			if w.water.running(k): found[k] = '磨坊'
			var id = w.build.site_map(k).get(k)
			if id in PLACES: found[k] = id
	return found

# 每页配方共用同一次工房调查，实际制作时按现状重新计算。
func _workshops(w) -> Dictionary:
	var shops = _places(w)
	for k in shops: shops[k] = _shop(w,k,shops[k])
	return shops

func _shop(w,k,id,automatic=false):
	var boxes = w.build.stores(k)
	var route = w.build.data.get('routes',{}).get(k,{})
	var output = route.get('output',boxes.front() if boxes else null)
	var issue = ''
	if output!=null and output not in boxes: issue = '收货箱已拆除，请重新指定'
	if 'input' in route:
		if route.input not in boxes:
			issue = '供料箱已拆除，请重新指定'
			boxes = []
		else: boxes = [route.input]
	if automatic and not issue and (not boxes or output==null): issue = '自动生产需要联通箱子'
	return {id=id,boxes=boxes,out=output,issue=issue,bag=not automatic and 'input' not in route,
		powered=id in MACHINES and w.water.powered(k),full=busy(k) and data[k].size()>=CAPACITY,
		distance=w.player.distance_squared_to(w.pos(k))}

func _stock(w,q,id) -> int:
	return w.build.stock(w,q.boxes,id)-(0 if q.bag else w.count(id))

func _cost(r,fuel:String) -> Dictionary:
	if not fuel: return r[2]
	var cost = r[2].duplicate()
	cost[fuel] = cost.get(fuel,0)+FUELS[fuel]
	return cost

func _quote(w,r,shops,preferred=null,fuel='',amount=1) -> Dictionary:
	var best = INF
	var result = {place=null,boxes=[],bag=true,out=null,powered=false,time=r[4],cost=r[2],issue='请靠近'+r[3]}
	if not r[3]:
		result.issue = _missing(w,result,amount)
		return result
	for k in shops:
		var shop = shops[k]
		if not _matches(shop.id,r[3]) or (preferred!=null and k!=preferred): continue
		var burn = ''
		if r[3] in HEAT:
			for id in FUELS:
				if fuel and id!=fuel: continue
				if _stock(w,shop,id)>=(FUELS[id]+r[2].get(id,0))*amount:
					burn = id
					break
		var q = {place=k,boxes=shop.boxes,bag=shop.bag,out=shop.out,powered=shop.powered,time=r[4]*.5 if shop.powered else r[4],cost=_cost(r,burn),issue=shop.issue}
		if not q.issue:
			if amount>CAPACITY or (busy(k) and data[k].size()+amount>CAPACITY): q.issue = '此处排程已满'
			elif r[3] in HEAT and not burn: q.issue = '缺燃料'
			else: q.issue = _missing(w,q,amount)
		var score = shop.distance+(100 if shop.full else (10 if q.issue else 0))
		if score>=best: continue
		best = score
		result = q
	return result

func _consume(w,q,r):
	var rice = '稻米' if r[0]=='大米' and r[3]=='料理台' else RICE.get(r[0])
	var bins = [0,0,0] if rice!=null else null
	for id in q.cost:
		var left = q.cost[id]
		for p in q.boxes:
			var n = mini(left,w.build.store_map(p)[p].get(id,0))
			if not n: continue
			var taken = w.build.box_take(p,id,n)
			if id==rice:
				for i in 3: bins[i] += taken[i]
			left -= n
			if not left: break
		if left:
			if id==rice:
				var taken = w.flora.grades(w,id,left)
				for i in 3: bins[i] += taken[i]
			w.take(id,left)
	if bins==null: return null
	# 混合品质按原料占比分配；奇数件余量归低档。
	var ratio = float(r[1])/q.cost[rice]
	var top = floori(bins[2]*ratio)
	var good = floori((bins[1]+bins[2])*ratio)-top
	return [r[1]-good-top,good,top]

func craft(w,r:Array,preferred=null,fuel:String='',amount:int=1) -> String:
	if amount<1: return '批次须为正数'
	if r[3] in HEAT and fuel and fuel not in FUELS: return '燃料不适用'
	var q = _quote(w,r,_workshops(w) if r[3] else {},preferred,fuel,amount)
	if q.issue: return q.issue
	var label = '%s × %d' % [r[0],r[1]*amount]
	if q.place==null and r[0] not in RICE:
		for id in q.cost: w.take(id,q.cost[id]*amount)
		if r[4]: w.advance(r[4]*amount)
		w.give(r[0],r[1]*amount)
		var extras = BONUS.get(r[3]+r[0])
		if extras:
			for id in extras: w.give(id,extras[id]*amount)
		return '制成 '+label
	for i in amount: _make(w,r,q,w.minutes)
	if q.place==null or not r[4]:
		if r[4]: w.advance(r[4]*amount)
		return '制成 '+label
	return '已安排 '+label+' · 约 %d 分钟后送至%s' % [ceili(data[q.place].back().end-w.minutes),_destination(w,q.out)]

func _make(w,r,q,now):
	var grades = _consume(w,q,r)
	var goods = {}
	var key = r[3]+r[0]
	if key in BONUS: goods.merge(BONUS[key])
	goods[r[0]] = r[1]
	var job = {product=r[0],goods=goods,station=r[3]}
	if grades!=null: job.grades = grades
	if q.out!=null: job.box = q.out
	var k = q.place
	if k==null or not r[4]:
		_deliver(w,job)
		return
	if not busy(k):
		data[k] = []
		w.dirty(k if k.y<2 else null)
	var queue = data[k]
	job.end = (now if not queue else queue.back().end)+q.time
	if r[3] in MACHINES: job.powered = q.powered
	queue.append(job)

func eat(w,id:String) -> String:
	if not FOOD.has(id) or not w.take(id): return '没有这份食物'
	var meal = FOOD[id]
	w.food = minf(100,w.food+meal[0])
	w.energy = minf(100,w.energy+meal[1])
	if meal.size()>2: w.effect(meal[2],meal[3])
	return '吃下'+id+' · '+_nutrition(id)

func _use(w,id) -> String:
	if not w.take(id): return '背包里没有'+id
	var power = CHARMS[id]
	w.effect(power[0],power[1])
	return id+' · '+EFFECTS[power[0]]+' %d 分钟'%power[1]

func _nutrition(id) -> String:
	var meal = FOOD[id]
	var label = '饱食 +%d　体力 +%d' % [meal[0],meal[1]]
	if meal.size()>2: label += '　%s %d 分' % [meal[2],meal[3]]
	return label

func repair(w,id:String) -> String:
	if not tools.has(id) or not w.count(id) or w.durability.get(id,60) >= 60: return '没有需要修补的'+id
	var grade = tools[id]
	if grade >= 2 and _places(w).find_key('铁砧')==null: return '请靠近铁砧'
	if not w.take(HEAD[grade]): return '缺少'+HEAD[grade]
	w.durability.erase(id)
	return id+' 已修复 · 耐久 60 / 60'

func _known(w,r) -> bool:
	if w.known.has(r[0]): return true
	for id in r[2]:
		if w.known.has(id): return true
	return false

func _missing(w,q,amount) -> String:
	var parts = PackedStringArray()
	for id in q.cost:
		var need = q.cost[id]*amount-_stock(w,q,id)
		if need>0: parts.append('%s×%d'%[id,need])
	return '缺 '+'、'.join(parts) if parts else ''

func _name(id:String) -> String:
	if id in BENCHES: return 'Lv.%d %s'%[BENCHES.find(id)+1,id]
	return id if id else '随身'

func logistics(w):
	depot.menu(w)

func automate(w,k,r,target=0,fuel='') -> String:
	var site = _places(w).get(k,'')
	if not r[3] or r[4]<=0 or not _matches(site,r[3]): return '请靠近对应设备'
	if w.build.site_map(k).get(k)!=site and not w.water.running(k): return '仅自建设备支持自动生产'
	var shop = _shop(w,k,site,true)
	if shop.issue: return shop.issue
	var rules = w.build.data.get_or_add('production',{})
	rules[k] = {site=site,recipe=r,target=target,fuel=fuel,status='等待空位'}
	update(w)
	return r[0]+' · '+('重复生产' if not target else '自动补至 %d 件'%target)+' · '+(rules[k].status if rules[k].status else '已开工')

func _batches(w,r,k,fuel=''):
	var shops = _workshops(w) if r[3] else {}
	var q = _quote(w,r,shops,k,fuel)
	var options = {}
	if q.issue: options[q.issue] = Callable()
	else:
		var limit = CAPACITY-data.get(k,[]).size() if k!=null else 2147483647
		for id in q.cost: limit = mini(limit,floori(float(_stock(w,q,id))/q.cost[id]))
		var sizes = range(1,limit+1) if k!=null else [1,2,5,10,20,50,limit]
		for n in sizes:
			if n>limit: continue
			options['%d 批 → %s × %d　·　%s 分钟'%[n,r[0],n*r[1],str(q.time*n)]] = craft.bind(w,r,k,fuel,n)
	w.menu('批量制作 · '+r[0]+(' · '+fuel if fuel else ''),options,_batches.bind(w,r,k,fuel))

func _automation(w,r,k,fuel=''):
	var options = {'供料与收货箱':depot.routes.bind(w,k)}
	if r[3] in HEAT and not fuel:
		for id in FUELS: options['固定燃料 · '+id] = _automation.bind(w,r,k,id)
	options['连续生产 · 缺料时等待'] = automate.bind(w,k,r,0,fuel)
	for n in [1,3,5,10,20]:
		options['自动补货 · 收货箱少于 %d 件时开工'%(n*r[1])] = automate.bind(w,k,r,n*r[1],fuel)
	if k in w.build.data.get('production',{}): options['停用自动生产 · 已开工批次继续'] = depot.stop.bind(w,k)
	w.menu(r[0]+' · 仅用箱内材料 · '+(fuel if fuel else '自动选料'),options,_automation.bind(w,r,k,fuel))

func menu(w):
	var options = {}
	var places = _places(w)
	for k in places:
		var label = '%s　(%d, %d)'%[_name(places[k]),k.x,k.z]
		if busy(k): label += '　加工 %d / %d'%[data[k].size(),CAPACITY]
		options[label] = station.bind(w,k,places[k])
	if w.held in FOOD: options['吃下 '+w.held+'　'+_nutrition(w.held)] = eat.bind(w,w.held)
	options['随身手作'] = station.bind(w,null,'')
	options['现在可做'] = _list.bind(w,'现在可做')
	options['配方簿　·　设施与等级'] = _directory.bind(w)
	options['工具制作与修理'] = _tools.bind(w)
	options['料理与食材'] = _list.bind(w,'料理与食材')
	options['进食与使用　·　饱食 %d　体力 %d'%[w.food,w.energy]] = _meals.bind(w)
	options['加工排程　·　%d 处'%data.size()] = _queues.bind(w)
	options['仓储物流与自动生产'] = logistics.bind(w)
	w.menu('山中工房　·　携带设施后按 B 摆放',options,menu.bind(w))

func _directory(w):
	var options = {}
	for id in PLACES+['御厨房']:
		var label = _name(id)
		if id in sources: options['制作 '+label] = _detail.bind(w,sources[id][0],null)
		options['　查看用途 · '+label] = station.bind(w,null,id)
	w.menu('设施志　·　高阶工作台兼容低阶配方',options,_directory.bind(w))

func _tools(w):
	var options = {}
	for id in tools:
		var grade = tools[id]
		if w.count(id) and w.durability.get(id,60)<60:
			options['修复 %s　%d/60　%s ×1　%s'%[id,w.durability[id],HEAD[grade],'铁砧' if grade>=2 else '随身']] = repair.bind(w,id)
	var shops = _workshops(w)
	for id in tools: _entry(w,options,sources[id][0],shops)
	w.menu('工具　·　耐久耗尽后可修复',options,_tools.bind(w))

func _meals(w):
	var options = {}
	for id in w.items:
		if id in FOOD: options['%s ×%d　%s'%[id,w.count(id),_nutrition(id)]] = eat.bind(w,id)
		if id in CHARMS: options['使用 '+id+'　'+EFFECTS[CHARMS[id][0]]] = _use.bind(w,id)
	for id in EFFECTS:
		if w.active(id): options['%s · %s　剩 %d 分'%[id,EFFECTS[id],ceili(w.effects[id]-w.minutes)]] = Callable()
	options['查看料理配方'] = _list.bind(w,'料理与食材')
	w.menu('饱食 %d / 100　体力 %d / 100'%[w.food,w.energy],options,_meals.bind(w))

func _queues(w):
	var options = {}
	for k in data:
		for i in data[k].size():
			var job = data[k][i]
			var label = '%s　%s #%d　%s · 余 %d 分'%[depot.location(k),job.station,i+1,job.product,ceili(job.end-w.minutes)]
			if job.get('powered',false): label += ' 水力'
			options[label+' → '+_destination(w,job.get('box'))] = _product.bind(w,job.product,null)
	w.menu('排程　·　离开后照常加工，收货箱拆除则入包',options,_queues.bind(w))

func station(w,k,id:String):
	var options = {}
	if k != null and busy(k): options['查看排程　·　%s 还需 %d 分钟'%[data[k][0].product,ceili(data[k][0].end-w.minutes)]] = _queues.bind(w)
	if id=='铁砧': options['修理工具'] = _tools.bind(w)
	var shops = _workshops(w) if id else {}
	var title = _name(id)
	if k in shops:
		if shops[k].powered: title += '　·　水力双速'
		options['指定供料与收货箱 · 自动生产状态'] = depot.routes.bind(w,k)
		if shops[k].issue: title += ' · '+shops[k].issue
		elif shops[k].boxes: title += ' · 送往'+_destination(w,shops[k].out)
		else: title += '　·　三格内放箱可供料收货'
	else: title += '　·　选配方查看材料来源'
	for r in recipes:
		if _matches(id,r[3]): _entry(w,options,r,shops,k)
	w.menu(title,options,station.bind(w,k,id))

func _list(w,category):
	var options = {}
	var shops = _workshops(w)
	for r in recipes:
		if category=='料理与食材' and r[0] not in FOOD and r[3] not in ['发酵缸','磨坊','晒架','料理台','御厨房','篝火','电饭锅','燃气灶','烤炉']: continue
		_entry(w,options,r,shops,null,category=='现在可做')
	w.menu(category+'　·　收集任一材料发现配方',options,_list.bind(w,category))

func _entry(w,options,r,shops,k=null,ready=false):
	var label: String
	if _known(w,r):
		var q = _quote(w,r,shops,k)
		if ready and q.issue: return
		label = '%s ×%d　%s　%s'%[r[0],r[1],_name(r[3]),q.issue if q.issue else '材料齐']
		k = q.place
	elif ready: return
	else: label = '◆ 未发现　·　先找 '+r[2].keys()[0]+'　'+_name(r[3])
	if label in options: label += '　#%d'%(options.size()+1)
	options[label] = _detail.bind(w,r,k)

func _product(w,id,k):
	if not id in sources:
		var hint = '林下采集或树上收获'
		if id in w.flora.CROPS or id.ends_with('种子') or id.ends_with('束'): hint = '采野谷穗留种 · 开田播种后收获'
		elif id in ['原木','竹材','树枝']: hint = '神社南拾枝木 · 用斧伐树、竹'
		elif id in ['清水','鱼','月露']: hint = '泉边取水或垂钓 · 灵鱼可得月露'
		elif id in ['牛奶','鸡蛋','羊奶','鸭蛋','生肉','皮革','羊毛','兔毛','粪肥','蜂蜜','百花蜜','羽毛']: hint = '饲养动物或养蜂取产物'
		elif id == '泥土': hint = '采掘手帐 · 在空地挖土'
		elif id in ['石材','铁矿','铜矿','金矿','煤炭','灵石','青石','花岗岩']: hint = '带镐前往西山旧矿洞或东山采石场'
		elif id in ['黏土','砂砾']: hint = '用铲挖掘泉池砂洲或采石场'
		elif id == '御厨房': hint = '正殿内先修社务所，再修御厨房'
		return id+' · '+hint
	var options = {}
	if id == '碎石': options['南参道 (4,11)　·　徒手拾取'] = w.mines.menu.bind(w)
	elif id == '细沙': options['泉池砂洲 (-4,14)　·　用铲挖取'] = w.mines.menu.bind(w)
	elif id == '蜂蜜': options['寻找野蜂巢或饲养蜜蜂'] = w.beasts.menu.bind(w)
	elif sources[id].size()==1: return _detail(w,sources[id][0],k)
	var shops = _workshops(w)
	for r in sources[id]: _entry(w,options,r,shops,k)
	w.menu(id+'　·　可选来源',options,_product.bind(w,id,k))

func _detail(w,r,k):
	var options = {}
	var known = _known(w,r)
	var q = _quote(w,r,_workshops(w) if r[3] else {},k)
	var place = q.place
	var title = ('%s ×%d'%[r[0],r[1]] if known else '◆ 未发现')+'　·　'+_name(r[3])+'　%s 分钟'%str(q.time)
	if q.powered: title += ' · 水力双速'
	if known:
		if not r[3] or place!=null:
			if q.issue: options[q.issue] = Callable()
			elif r[3] in HEAT:
				for fuel in FUELS:
					if _stock(w,q,fuel) >= FUELS[fuel]+r[2].get(fuel,0):
						options['制作　·　燃料 %s ×%d'%[fuel,FUELS[fuel]]] = craft.bind(w,r,place,fuel)
						options['批量制作 · '+fuel] = _batches.bind(w,r,place,fuel)
			else:
				options['开始制作　·　材料齐'] = craft.bind(w,r,place)
				options['批量制作'] = _batches.bind(w,r,place)
			if place!=null and r[4]>0:
				options['重复生产与库存补货'] = _automation.bind(w,r,place)
				options['指定供料与收货箱'] = depot.routes.bind(w,place)
			if q.issue=='缺燃料': options['树枝×2、木屑×3、木炭、煤炭或原木'] = _product.bind(w,'树枝',null)
			if q.boxes and q.out!=null: options[('优先用 %d 箱存料'%q.boxes.size() if q.bag else '仅用指定箱')+' · 送往'+_destination(w,q.out)] = depot.routes.bind(w,place)
		if r[0] in FOOD: options[_nutrition(r[0])] = _meals.bind(w)
		if r[0] in PLACES and w.count(r[0])>0: options['前往建造 · 安放'+r[0]] = w.build.menu.bind(w)
		if r[0] in CHARMS: options[EFFECTS[CHARMS[r[0]][0]]+'　%d 分'%CHARMS[r[0]][1]] = _meals.bind(w)
		for id in BONUS.get(r[3]+r[0],{}): options['副产物 '+id+' ×%d'%BONUS[r[3]+r[0]][id]] = Callable()
	if r[3] and place == null: options['需靠近 '+_name(r[3])+'　·　查看来源'] = _product.bind(w,r[3],null)
	for id in r[2]:
		var n = _stock(w,q,id)
		var stock = '　箱内 %d'%[n-(w.count(id) if q.bag else 0)] if q.boxes else ''
		options['%s %s　%d / %d%s　·　来源与取料'%['缺' if n<r[2][id] else '有',id,n,r[2][id],stock]] = depot.material.bind(w,id)
	w.menu(title,options,_detail.bind(w,r,k))

# Build applies rotation after batching around the cell centre.
func draw_station(a,k:Vector3i,y:float,id:String):
	var x = k.x
	var z = k.z
	var lit = busy(k)
	var iron = '@48515a'
	var wood = '945c39'
	var edge = 'e2b979'
	var warm = 'ffab43' if lit else '533e38'
	match id:
		'篝火':
			for i in 8:
				a.box(x+.37*cos(i*PI/4),y+.07,z+.37*sin(i*PI/4),.22,.14,.22,'77706b')
			for d in [-1,1]:
				a.box(x+.13*d,y+.09,z,.12,.13,.55,wood)
				a.box(x,y+.19,z+.13*d,.58,.12,.12,'71472f')
			if lit:
				a.box(x,y+.32,z,.28,.24,.25,'e85b27')
				a.box(x+.03,y+.5,z,.12,.24,.14,'ffcc57')
			return
		'炭窑','陶窑','熔炉','烤炉':
			var brick = {'炭窑':'64544c','陶窑':'ae6746','熔炉':'716f69','烤炉':'a95136'}[id]
			for i in 4:
				var side = .91-.05*i
				a.box(x,y+.115+i*.22,z,side,.21,side,brick)
			a.box(x,y+.32,z+.446,.48,.43,.05,iron)
			a.box(x,y+.31,z+.478,.36,.29,.035,warm)
			for j in [-1,1]: a.box(x+j*.095,y+.31,z+.501,.024,.3,.02,iron)
			a.box(x,y+.87,z,.78,.09,.78,iron)
			a.box(x-.16,y+1.08,z-.18,.24,.35,.24,brick)
			a.box(x-.16,y+1.28,z-.18,.3,.07,.3,iron)
		'发酵缸','磨坊','铁砧':
			a.box(x,y+.22,z,.68,.44,.64,wood)
			for h in [.08,.35]: a.box(x,y+h,z,.71,.06,.67,iron)
			if id == '铁砧':
				a.box(x,y+.59,z,.32,.3,.31,iron)
				a.box(x,y+.78,z,.71,.16,.43,'@606973')
				a.box(x+.38,y+.8,z,.15,.09,.22,iron)
			elif id == '磨坊':
				for h in [.5,.66]: a.box(x,y+h,z,.76,.145,.72,'85827a')
				a.box(x+.21,y+.87,z,.08,.28,.08,wood)
				a.box(x+.12,y+1,z,.29,.065,.07,edge)
			else:
				a.box(x,y+.57,z,.64,.32,.62,'934531')
				a.box(x,y+.75,z,.69,.07,.66,'fbefc4')
				a.box(x,y+.82,z,.58,.08,.57,edge)
				a.box(x,y+.94,z,.26,.16,.23,'777168')
		'晒架','织布机':
			for d in [-1,1]:
				a.box(x+d*.38,y+.64,z,.08,1.28,.09,wood)
				a.box(x+d*.38,y+.05,z,.14,.1,.76,wood)
			for h in [.38,1.19]: a.box(x,y+h,z,.94,.07,.08,edge)
			if id == '晒架':
				for j in 5:
					a.box(x-.26+j*.13,y+1.06,z,.018,.27,.02,'f1d69e')
					a.box(x-.26+j*.13,y+.84-j%2*.1,z,.09,.32,.08,'dc9442')
			else:
				for i in 13: a.box(x-.3+.05*i,y+.78,z,.025,.81,.03,'fceac8' if i%4 else '44758a')
				a.box(x,y+.36,z+.18,.63,.07,.45,'437893')
				a.box(x,y+.61,z+.09,.71,.06,.09,wood)
		_:
			var grade = BENCHES.find(id)
			if grade>=0: wood = ['986442','75462c','473435','94372b'][grade]
			for dx in [-.34,.34]:
				for dz in [-.26,.26]: a.box(x+dx,y+.34,z+dz,.11,.68,.11,wood)
			a.box(x,y+.22,z,.73,.065,.52,wood)
			a.box(x,y+.69,z,.96,.13,.77,edge if id!='切石台' else '878583')
			match id:
				'锯木台','切石台':
					a.box(x,y+.8,z,.06,.29,.47,iron)
					for j in 5: a.box(x,y+.965,z-.21+j*.1,.065,.06,.05,'@c8d0ce')
					a.box(x-.24,y+.855,z,.27,.19,.74,wood if id=='锯木台' else '686561')
				'神具制作台':
					a.box(x,y+.8,z,.91,.1,.73,'b53322')
					for d in [-1,1]:
						a.box(x+d*.32,y+1,z-.2,.09,.36,.09,'fff3cf')
						a.box(x+d*.32,y+1.21,z-.2,.06,.1,.06,'ffb239')
					a.box(x,y+.9,z,.32,.11,.38,'fff7d1')
				'燃气灶','电饭锅':
					a.box(x,y+.82,z,.76,.15,.61,'ded7bc')
					a.box(x,y+.925,z,.42,.08,.42,warm if id=='燃气灶' else iron)
					a.box(x,y+1.07,z,.54,.23,.5,iron if id=='燃气灶' else 'f5eed8')
					a.box(x,y+1.21,z,.58,.07,.54,'@939b99')
					a.box(x,y+1.28,z,.16,.08,.08,iron)
				'料理台','造纸台':
					a.box(x,y+.79,z,.69,.06,.51,'f9e4bb')
					if id == '料理台':
						a.box(x-.06,y+.85,z,.31,.04,.13,'@b9cace')
						a.box(x+.19,y+.85,z,.19,.055,.07,wood)
					else:
						for d in [-1,1]: a.box(x+.32*d,y+.85,z,.05,.075,.6,wood)
				_:
					a.box(x,y+.89,z-.29,.91,.28,.09,wood)
					for i in grade+1: a.box(x-.32+i*.21,y+.92,z-.23,.13,.075,.04,'ffda86')
					a.box(x,y+.81,z+.06,.47,.085,.08,wood)
					a.box(x-.2,y+.83,z+.06,.13,.14,.27,iron)
	if lit: a.box(x+.35,y+.64,z+.4,.08,.1,.08,'ffcd60')
