extends RefCounted

const Bindings = preload('res://core/input/bindings.gd')

# The approach stays outside each working plot. Signs mark the ground, not a second collision map.
const ENTRIES = {'农田与果园':Vector2(14,11),'稻田与鱼塘':Vector2(-13,11),'牧场与蜂园':Vector2(-14,14),'工坊与仓库':Vector2(19,14),'神社直卖所':Vector2(14,14),'营造会所':Vector2(30,11)}
const PLOTS = {'农田与果园':Rect2i(12,6,5,5),'稻田与鱼塘':Rect2i(-14,6,3,5),'牧场与蜂园':Rect2i(-16,12,5,3),'工坊与仓库':Rect2i(17,12,5,3),'神社直卖所':Rect2i(12,12,5,3),'营造会所':Rect2i(29,6,3,5)}
const COLORS = {'农田与果园':'87ad57','稻田与鱼塘':'4699ab','牧场与蜂园':'d2ab48','工坊与仓库':'ad7053','神社直卖所':'bd5452','营造会所':'846fa2'}
const STEPS = {
	'农田与果园':'朝空地开畦、浇水施肥、轮种留种；果树周围留两格',
	'稻田与鱼塘':'井两侧分别挖水田与池塘；田里开畦插秧，池里放养两尾鱼',
	'牧场与蜂园':'安家、划牧区并补给食水；在开花作物旁放蜂箱',
	'工坊与仓库':'把原木存进箱子，在锯木台加工木板，指定出料箱',
	'神社直卖所':'备货、定价与设定营业时间；次日查收支和订单',
	'营造会所':'回应居民需求、交付工程材料，查看次日人口和旅客'}
const KITS = {
	'农田与果园':{'铁锄':1,'铁镰刀':1,'石铲':1,'剪毛剪':1,'苹果树种子':2,'大豆种子':6,'胡萝卜种子':6,'小麦种子':6,'肥料':8,'清水':16,'水壶':1,'蜂箱':1},
	'稻田与鱼塘':{'木锄':1,'石铲':1,'铁镰刀':1,'水稻种子':6,'稻秧':3,'清水':12,'水井':1,'水闸':1,'竹制水渠':4,'水桶':2,'活鱼桶·鲫鱼':2,'鱼饵':6,'渔网':1,'晒架':1,'磨坊':1,'杂草':3},
	'牧场与蜂园':{'奶桶':1,'饲料':12,'清水':12,'小麦':8,'牧草':12,'鸡舍':1,'牛棚':1,'饲料槽':1,'饮水槽':1,'鸡窝':1,'孵化箱':1,'蜂箱':1,'木栅栏':8},
	'工坊与仓库':{'木箱':2,'锯木台':1,'木工工作台':1,'熔炉':1,'炭窑':1,'料理台':1,'铁镐':1,'石铲':1,'原木':20,'树枝':12,'铁矿':8,'煤炭':8},
	'神社直卖所':{'鸡蛋':6,'牛奶':6,'苹果':12,'蜂蜜':5,'小麦':10},
	'营造会所':{'木板':48,'石材':36,'石砖':16,'玻璃':12,'和纸':8,'铁钉':8,'铁锭':6,'小麦':12,'胡萝卜':10,'蜂蜜':6,'清水':12}}
const FITTINGS = {'工坊与仓库':{Vector3i(18,0,12):'木箱',Vector3i(19,0,12):'锯木台',Vector3i(20,0,12):'木箱'},
	'牧场与蜂园':{Vector3i(-16,0,12):'鸡舍',Vector3i(-12,0,12):'牛棚',Vector3i(-15,0,12):'饲料槽',Vector3i(-13,0,12):'饮水槽'}}

func reserved(k: Vector3i) -> bool:
	if k.y or k.z<5 or k.z>15: return false
	var x = absi(k.x)
	return (x>=11 and x<=21) or (x>=29 and x<=31 and k.z<=11)

func outdoors(w) -> bool:
	return w.town.precinct.active and not w.other and not w.town.precinct.inside and not w.build.upstairs(w)

func at(w) -> String:
	if not outdoors(w) or w.build._at_yard(w): return ''
	var cell = Vector2i(w.player.round())
	for label in PLOTS:
		if PLOTS[label].has_point(cell) or w.player.distance_squared_to(ENTRIES[label])<=.81: return label
	return ''

func directory(w):
	var options = {'直卖所、订单与账本':w.market.business.bind(w),'居民、建设与祭典':w.village.menu.bind(w)}
	if w.town.precinct.active and not w.town.precinct.inside:
		options['工坊排程与仓储物流'] = w.forge.logistics.bind(w)
		if not w.build.upstairs(w): options['田间巡查与设备状态'] = survey.bind(w)
	if outdoors(w):
		var map = w.town.minimap
		var nearby = at(w)
		if nearby: options['现场操作 · '+nearby] = menu.bind(w)
		options['步行 · 房屋试建场'] = map.guide.bind('房屋试建场',w.build.ENTRY)
		for label in ENTRIES: options['步行 · '+label] = map.guide.bind(label,ENTRIES[label])
		for label in w.mines.STOPS: options['采集 · '+label] = map.guide.bind(label,w.mines.STOPS[label])
		options['神社修缮 · 供奉板'] = map.guide.bind('供奉板',map.points['供奉板'])
	w.menu('经营与神社实习场 · 北山表界到场按 '+Bindings.label(&'build',w.town.pad.active),options,directory.bind(w))

func menu(w):
	var label = at(w)
	if not label:
		w.build.menu(w)
		return
	var options = {}
	if label not in w.build.data.get('trials',{}):
		var note = '并布置设施' if label in FITTINGS or label=='神社直卖所' else ''
		options['领取试用物资'+note] = claim.bind(w,label)
	match label:
		'农田与果园','稻田与鱼塘':
			if label in w.build.data.get('trials',{}):
				if label=='农田与果园': options['用背包物资示范 · 栽种'] = _orchard.bind(w)
				else: options['用背包物资示范 · 稻鱼'] = _pools.bind(w)
			options['开畦、播种与果树'] = w.flora.menu.bind(w)
			options['水井、水田与养鱼'] = w.water.menu.bind(w)
		'牧场与蜂园': options['照料动物与蜂箱'] = w.beasts.menu.bind(w)
		'工坊与仓库':
			options['加工与配方'] = w.forge.menu.bind(w)
			options['仓储物流'] = w.forge.logistics.bind(w)
		'神社直卖所': options['开店与出货'] = w.market.business.bind(w)
		'营造会所': options['居民与公共项目'] = w.village.menu.bind(w)
	var build = {'住宅平面图':w.town.open_floor_plan,'设施与材料':w.build.menu.bind(w)}
	var routes = {'田间巡查与设备状态':survey.bind(w),'经营与其他场地':directory.bind(w)}
	w.build._board(w,label+' · '+STEPS[label],{'现场操作 · 每册一套物资':options,'场地建造':build,'巡查与经营':routes},menu.bind(w))

func _space(w,keys) -> String:
	for k in keys:
		if not w.available(k) or k in w.water.data.tiles or w.key(w.player)==k:
			return '请先腾空 (%d,%d)，不会清除已有设施或作物' % [k.x,k.z]
	return ''

func _orchard(w) -> String:
	var tree = Vector3i(13,0,8)
	var bed = Vector3i(15,0,9)
	var reason = _space(w,[tree,bed])
	if reason: return reason
	if not w.season in w.flora.CROPS['小麦'][0]: return '小麦适合春、秋、冬播种，夏季请手动种植当季作物'
	var cost = {'苹果树种子':1,'小麦种子':1,'清水':1,'肥料':1}
	if not w.has(cost) or w.tool('锄')<0: return '需锄头 · '+w.text(cost)
	var result = w.flora._plant(w,tree,'苹果树种子')
	if tree not in w.flora.data.cells: return result
	w.flora._hoe(w,bed)
	w.flora._sow(w,bed,'小麦')
	w.flora._water(w,bed)
	w.flora._feed(w,bed)
	return '苹果树 (13,8) · 小麦 (15,9) 已浇水施肥，面向它们按 F 照料'

func _pools(w) -> String:
	var well = Vector3i(-13,0,8)
	var rice = well+Vector3i.LEFT
	var pond = well+Vector3i.RIGHT
	var reason = _space(w,[well,rice,pond])
	if reason: return reason
	if w.season not in w.flora.CROPS['水稻'][0]: return '冬季不宜插秧，可手动挖池养鱼'
	var cost = {'水井':1,'稻秧':1,'活鱼桶·鲫鱼':2,'鱼饵':1}
	var spade = w.tool('铲')
	if spade<0 or w.tool('锄')<0 or not w.has(cost): return '需铲、锄 · '+w.text(cost)
	var shovel = w.GRADES[spade]+'铲'
	if w.uses(shovel,w.usable_slot(shovel))<2: return '请先修理铲子，需连续挖两格'
	if w.height(w.key(w.player))>w.height(well)+.001 or w.height(pond)-.2>w.height(well): return '水位不足，请先整平至井口高度'
	w.water._place(w,well,'水井')
	w.water._place(w,rice,'水田')
	w.water._place(w,pond,'池塘')
	w.flora._hoe(w,rice)
	w.flora._sow(w,rice,'水稻')
	for i in 2: w.water._release(w,pond,'鲫鱼')
	w.water._feed(w,pond)
	return '水井 (-13,8) · 西侧水田已插秧，东侧池塘已放养投饵'

func claim(w,label: String) -> String:
	if at(w)!=label: return '请前往'+label
	var taken = w.build.data.get_or_add('trials',{})
	if label in taken: return '本册已领取'
	var fittings = FITTINGS.get(label,{})
	var conflict = _space(w,fittings)
	if conflict: return conflict
	for k in fittings:
		var reason = w.build._check(w,k,fittings[k])
		if reason: return '未领取 · (%d,%d) %s' % [k.x,k.z,reason]
	if label=='神社直卖所':
		var center = Vector3i(14,0,12)
		for dx in range(-1,2):
			var k = center+Vector3i.RIGHT*dx
			if not w.available(k) or w.water.paddy(k) or w.key(w.player)==k: return '未领取 · 请腾空摊位 (%d,12)' % k.x
		if not w.market.install(w,center): return '未领取 · 请检查直卖所位置与营业状态'
	if label=='牧场与蜂园' and not w.beasts.stock_trial(w,Vector3i(-14,0,13)): return '未领取 · 牧场附近没有两块可站立的空地'
	for id in KITS[label]: w.give(id,KITS[label][id])
	for k in fittings: w.build.place(w,k,fittings[k])
	taken[label] = true
	w.dirty()
	return label+' · 本册已领取，试用物资存入背包'

func survey(w):
	var options = {}
	for k in w.flora.data.cells:
		var r = w.flora.data.cells[k]
		if k.y!=int(w.other) or r.type!='田': continue
		var water = '湿' if r.water or w.water.wet(k) else '干'
		var info = '田 (%d,%d) · %s · %s · 肥力%d' % [k.x,k.z,w.flora._name(r),water,r.fert]
		options[info] = w.town.minimap.guide.bind(info,w.pos(k))
	for k in w.build.sites:
		var id = w.build.sites[k]
		if k.y!=int(w.other) or id not in w.forge.PLACES: continue
		var jobs = w.forge.data.get(k,[])
		var status = '空闲' if not jobs else '%s · 余%d分' % [jobs[0].product,ceili(jobs[0].end-w.minutes)]
		var info = '%s (%d,%d) · %s' % [id,k.x,k.z,status]
		options[info] = w.town.minimap.guide.bind(info,w.pos(k))
	options['查看加工队列'] = w.forge._queues.bind(w)
	w.menu('本界巡查 · 选择地块或设备步行前往',options,survey.bind(w))

func draw(w,a,c: Vector2i):
	if w.other: return
	for label in PLOTS:
		var rect = PLOTS[label]
		var color = COLORS[label]
		var p = ENTRIES[label]
		var entry = w.key(p)
		if w.chunk(entry)==c and not w.build.occupied(w,entry) and not w.water.pond(entry):
			var y = w.height(entry)
			a.box(p.x+.76,y+.56,p.y,.09,1.12,.09,'6e472f')
			a.box(p.x+.76,y+1.08,p.y,1.64,.48,.09,'573828')
			a.box(p.x+.76,y+1.36,p.y,1.78,.1,.21,color)
			a.sign_text(label,Vector3(p.x+.76,y+1.08,p.y+.055),.23)
		var part = rect.intersection(Rect2i(c*16,Vector2i(16,16)))
		for x in range(part.position.x,part.end.x):
			for z in range(part.position.y,part.end.y):
				var k = Vector3i(x,0,z)
				if k in w.water.data.tiles or w.build.occupied(w,k): continue
				var y = w.height(k)+.025
				if x==rect.position.x or x==rect.end.x-1: a.box(x+(.44 if x>rect.position.x else -.44),y,z,.07,.05,.75,color)
				if z==rect.position.y or z==rect.end.y-1: a.box(x,y,z+(.44 if z>rect.position.y else -.44),.75,.05,.07,color)
