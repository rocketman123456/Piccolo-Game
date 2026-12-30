extends RefCounted

const Bag = preload('res://bag.gd')
const Shrine = preload('res://shrine.gd')
const SPAWN = Vector2(0,67)
const ARRIVAL = Vector2(16,4)
const VILLAGES = {'瀑见茶屋':ARRIVAL,'银杏井':Vector2(13,-31),'松烟里':Vector2(-3,40)}
const GROUNDS_BOUNDS = Rect2(-75,-75,150,150)
const GROUNDS = {
	'正殿':Vector2.ZERO,'北山山道':Vector2(0,69),'御神镜':Vector2(0,-69),
	'手水舍':Vector2(-8,7),'绘马架':Vector2(8,7),
	'松风坪':Vector2(-53,49),'月见台':Vector2(49,-49),
	'西风铃':Vector2(-56,28),'东月井':Vector2(56,-28),'北祭坛':Vector2(-24,-59),'南石灯':Vector2(39,56)}
const Plan = preload('res://shrine_plan.gd')
const HALL = Plan.HALL
const ROOMS = ['社务所','御厨房','藏书阁','神乐殿']
const DIRECTIONS = ['西南','东南','西北','东北']
const SERVICES = ['每日整修随身工具','按食谱烹饪','查阅种谱、以果换种','四印神乐、每日赐福']
const COSTS = [
	{Bag.WOOD:12,Bag.STONE:6},{Bag.WOOD:16,Bag.STONE:10,Bag.GLASS:2},
	{Bag.WOOD:22,Bag.GLASS:4},{Bag.WOOD:30,Bag.STONE:18,Bag.GLASS:6}]
const TRAILS = {
	'西风铃':['铃舌不动，林子里却传来沙沙声。','风','雨','霜'],
	'东月井':['手伸进井里，一轮圆光碎成了银片。','月','灯','雪'],
	'北祭坛':['没有香客，石案上却多了一碗热饭。','供','雨','铃'],
	'南石灯':['暮色里，石龛中的一点火照亮归路。','灯','月','风']}

const BLESSINGS = {'西风铃':'果树采收多一枚','东月井':'农田多保湿一天','北祭坛':'家畜每日少耗五点饱食','南石灯':'夜间工具省四分之一体力'}

var active := false
var other := false
var inside := false
var lodging_floor := 0
var pos := SPAWN
var stage := 0
var seals := []
var last_repair := -1
var last_dance := -1
var building: Plan
var _saved := {}
var _sites := GROUNDS.duplicate()

func _init():
	_sites['供奉板'] = Shrine.COURT
	_sites.merge(VILLAGES)

func lot(town) -> Plan:
	if not building:
		building = Plan.new()
		building.assemble(town.bag,ROOMS,stage,town.shrine.stage,_saved)
		_saved = {}
		if building.blocked(pos): pos = GROUNDS['正殿']
	return building

func snapshot() -> Dictionary:
	return {active=active,other=other,inside=inside,pos=pos,lodging_floor=lodging_floor,stage=stage,seals=seals.duplicate(),
		last_repair=last_repair,last_dance=last_dance,layout=building.layout_snapshot() if building else _saved}

func restore(data: Dictionary):
	active = data.get('active',false)
	other = data.get('other',false)
	inside = data.get('inside',false)
	lodging_floor = data.get('lodging_floor',0)
	pos = data.get('pos',SPAWN)
	building = null
	_saved = data.get('layout',{})
	stage = data.get('stage',0)
	seals = data.get('seals',[]).duplicate()
	last_repair = data.get('last_repair',-1)
	last_dance = data.get('last_dance',-1)

func bounds() -> Rect2:
	return GROUNDS_BOUNDS

func points() -> Dictionary:
	return HALL if inside else _sites

func closest_site() -> Vector2:
	var closest = GROUNDS['正殿']
	for point in _sites.values():
		if pos.distance_squared_to(point) < pos.distance_squared_to(closest): closest = point
	return closest

func nearby() -> String:
	var sites = points()
	if building and (building.storey or building.ramp): return ''
	for site in sites:
		if pos.distance_squared_to(sites[site]) <= 1.8*1.8: return site
	return ''

func _refresh(town):
	town.autosave_due = true
	town.refresh_precinct()

func interact(town):
	var site = nearby()
	match site:
		'正殿','正门':
			town.minimap.guide(site,GROUNDS['正殿'] if inside else HALL['正门'])
		'御神镜':
			if town.wild: town.wild.build.leave_upper(town.wild)
			other = not other
			pos = GROUNDS['御神镜']
			_refresh(town)
			town.tell('里世界 · 下山寻四方印，再登顶照镜归来' if other else '表世界 · 沿参道返回正殿')
		'北山山道':
			if town.wild:
				if other: town.tell('南麓山门 · 沿参道向北返回正殿')
				else: travel(town)
				return
			if other:
				town.tell('山道消失在雾中 · 请回山顶照御神镜')
				return
			active = false
			pos = SPAWN
			_refresh(town)
		'手水舍':
			town.tell('镜中倒影：西风、东月、北供、南灯 · 照御神镜归去' if other else '净手后，水面浮现四字：西风、东月、北供、南灯')
		'松风坪':
			if town.wild: town.wild.forge.menu(town.wild)
			else: town.life.kitchen.menu(town)
		'月见台':
			var views = {}
			for name in TRAILS:
				var status = '已得印' if name in seals else '线索「'+TRAILS[name][1]+'」'
				views[name+'　·　'+status+'　·　步行前往'] = town.minimap.guide.bind(name,GROUNDS[name])
			town.menu('月见台眺望　·　四方印 %d / 4' % seals.size(),views)
		'瀑见茶屋','银杏井','松烟里': town.atlas.open()
		'绘马架': _board(town)
		'供奉板': town.shrine.menu(town)
		'': town.tell('请走近神社的路标或陈设')
		_:
			if site in TRAILS: _trail(town,site)
			else: _room(town,site)

func travel(town):
	if inside:
		var destinations = {}
		if town.wild and not other: destinations['全局大地图　·　切换地区'] = town.travel.open
		for room in HALL: destinations['步行　·　'+room] = town.minimap.guide.bind(room,HALL[room])
		town.menu('殿内路引',destinations)
		return
	var options = {'御神道大地图　·　步行导航':town.atlas.open,'山腰　·　正殿前':_walk.bind(town,'正殿'),
		'山顶　·　御神镜':_walk.bind(town,'御神镜'),'山脚　·　北山山道':_walk.bind(town,'北山山道')}
	if town.wild and not other:
		options['全局大地图　·　切换地区'] = town.travel.open
		options['下山　·　商店街　/　交易、委托与异闻'] = town.travel.go.bind(1)
		options['下山　·　住宅区　/　邻里与跑腿'] = town.travel.go.bind(2)
		options['下山　·　鸣坂本町　/　站前与河岸'] = town.travel.go.bind(3)
	if town.wild and nearby()=='御神镜':
		options['山顶奥社　·　'+('祈愿' if town.wild.sanctuary else '修缮')] = town.wild.ui.summit.bind(town.wild)
	options['殿前　·　'+town.shrine.hint()] = _walk.bind(town,'供奉板')
	options['庭院　·　绘马架'] = _walk.bind(town,'绘马架')
	options['松风坪　·　野餐料理'] = _walk.bind(town,'松风坪')
	options['月见台　·　眺望四方'] = _walk.bind(town,'月见台')
	for site in TRAILS:
		var label = '%s　·　直线 %d 米' % [site,roundi(pos.distance_to(GROUNDS[site]))]
		if other: label += '　·　已得印' if site in seals else '　·　寻印'
		if town.wild: label += '　·　'+('已生效' if site in seals else '表界')+'：'+BLESSINGS[site]
		options[label] = _walk.bind(town,site)
	town.menu(('里世界' if other else '表世界')+'　·　步行地图 / 快速抵达',options)

func _walk(town,site: String):
	if town.wild: town.wild.build.leave_upper(town.wild)
	town.commands.dismiss()
	pos = _sites[site]
	_refresh(town)
	if site == '供奉板': town.shrine.menu(town)
	else: town.tell('抵达 · '+site)

func _board(town):
	var options = {'前往　·　'+town.shrine.hint():_walk.bind(town,'供奉板')}
	for i in ROOMS.size():
		var state = '已修' if i < stage else ('下一间' if i == stage else '待修')
		options[state+'　·　'+ROOMS[i]+'　·　'+SERVICES[i]] = _directions.bind(town,i)
	options['四方印　·　%d / 4　·　查看山径' % seals.size()] = travel.bind(town)
	if town.wild: options['街区委托与祭典'] = town.wild.market.board.bind(town.wild)
	town.menu('绘马架　·　请到各侧室内修缮',options)

func _directions(town,i: int):
	town.tell('正殿'+DIRECTIONS[i]+'侧 · '+ROOMS[i])

func _trail(town,site: String):
	var clue = TRAILS[site]
	if not other or site in seals:
		town.tell(clue[0]+(' 已收「'+clue[1]+'」印。' if other else ' 镜中另有回音。'))
		return
	var options = {}
	for i in 3:
		var answer = clue[1+(i+posmod(site.hash(),3))%3]
		options['描下「'+answer+'」字'] = _trace.bind(town,site,answer)
	town.menu(site+'　·　'+clue[0],options)

func _trace(town,site: String,answer: String):
	if answer != TRAILS[site][1]:
		town.tell('墨迹散了 · 手水舍的水面曾映出答案')
		return
	seals.append(site)
	_refresh(town)
	var message = '四印已齐 · 回正殿东北神乐殿献舞' if seals.size() == TRAILS.size() else '收得「%s」印 · %d / 4' % [answer,seals.size()]
	if town.wild: message += '　·　表界'+BLESSINGS[site]
	town.tell(message)

func _room(town,site: String):
	if town.wild:
		town.wild.ui.room(town.wild,site)
		return
	var i = ROOMS.find(site)
	if i > stage:
		town.tell('请先修缮'+DIRECTIONS[stage]+'侧的'+ROOMS[stage])
		return
	if i == stage:
		var label = '修缮'
		for id in COSTS[i]:
			label += '　%s %d/%d' % [Bag.NAMES[id],town.bag.carried.available(id),COSTS[i][id]]
		town.menu(site+'　·　修好后可'+SERVICES[i]+'　·　随身未锁定 / 所需',{label:_restore_room.bind(town)})
		return
	match site:
		'社务所':
			if last_repair == town.today(): town.tell('今日已整修过工具，明天再来')
			else: town.menu(site,{'整修全部随身工具　·　每日一次':_repair.bind(town)})
		'御厨房': town.life.kitchen.shrine(town)
		'藏书阁':
			var options = {}
			for j in Bag.CROPS.size():
				var crop = Bag.CROPS[j]
				var seed = Bag.SEEDS[j]
				options[Bag.NAMES[crop]+' × 1　换　'+Bag.NAMES[seed]+' × 2'] = _exchange.bind(town,{crop:1},seed,2)
			town.menu('藏书阁　·　依种谱留种',options)
		'神乐殿':
			if seals.size() < TRAILS.size(): town.tell('山顶御神镜通往里世界 · 四方寻印 %d / 4' % seals.size())
			elif last_dance == town.today(): town.tell('今日已献舞，明日再来')
			else: town.menu(site,{'四印神乐　·　每日领取特级蜂蜜 × 1':_dance.bind(town)})

func _restore_room(town):
	var error = building.restore_service(stage,COSTS[stage])
	if error:
		town.tell(error)
		return
	stage += 1
	town.autosave_due = true
	town.refresh_house()
	town.minimap.queue_redraw()
	town.tell(ROOMS[stage-1]+'修缮完成 · '+SERVICES[stage-1])

func _repair(town):
	var worn = town.bag.worn_tools()
	if not worn:
		town.tell('随身工具都完好，无需整修')
		return
	town.bag.repair_tools(worn)
	last_repair = town.today()
	town.autosave_due = true
	town.tell('已整修 %d 件工具' % worn.size())

func _exchange(town,cost: Dictionary,item: int,count: int):
	if not town.bag.trade(cost,{item:count}):
		town.tell('请检查未锁定的原料和背包空间')
		return
	town.autosave_due = true
	town.tell('获得%s × %d' % [Bag.NAMES[item],count])

func _dance(town):
	if not town.bag.give(Bag.HONEY,1,2):
		town.tell('背包装不下，腾出空间再来')
		return
	last_dance = town.today()
	town.autosave_due = true
	town.tell('风铃应和，月光照亮四印 · 获得特级蜂蜜 × 1')
