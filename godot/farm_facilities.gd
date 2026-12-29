extends RefCounted

const Bag = preload('res://bag.gd')
const PLANS = {
	'extension': ['开垦北田',Vector3i(14,10,0),'北侧新增六格'],
	'trellis': ['攀藤支架',Vector3i(6,0,0),'可种黄瓜'],
	'well': ['水井',Vector3i(5,9,0),'免费补满水壶'],
	'barrel': ['蓄水桶',Vector3i(7,2,0),'雨天蓄水，整田浇灌'],
	'sprinkler': ['田间喷灌',Vector3i(12,16,4),'每日全田自动浇水'],
	'compost': ['堆肥箱',Vector3i(6,2,0),'残株或蔬菜制肥'],
	'greenhouse': ['温室',Vector3i(30,12,16),'全年全田适种'],
	'scarecrow': ['稻草人',Vector3i(4,1,0),'防鸟啄损伤品质'],
	'nursery': ['育苗箱',Vector3i(8,1,2),'作物培育优质种子'],
	'shed': ['农具棚',Vector3i(16,6,0),'修理与升级农具'],
	'granary': ['粮仓',Vector3i(24,12,0),'种子、作物及饲料储藏'],
	'rack': ['晒架',Vector3i(8,0,0),'晴天晒制干菜'],
	'hive': ['蜂箱',Vector3i(12,3,1),'每三日产蜜，授粉提升多茬品质'],
	'ferment': ['发酵缸',Vector3i(10,8,2),'干菜制饲料 / 蜜渍腌菜 / 牧场便当'],
	'feeder': ['自动饲槽',Vector3i(14,8,3),'每天清晨取粮仓饲料喂鸡、牛'],
	'recycler': ['自动堆肥器',Vector3i(16,10,4),'清晨空箱自动投入两份残株'],
	'fence': ['农田围栏',Vector3i(10,0,0),'划出南田边界'],
}
# Visual anchors along the two field edges. Upgrades share their host's frame.
const FIELD_EDGE = {
	'well': Vector2(2.15,-2.24), 'barrel': Vector2(2.95,-2.24),
	'compost': Vector2(3.62,-2.24), 'nursery': Vector2(5.46,-2.24),
	'hive': Vector2(1.46,3.18), 'granary': Vector2(2.55,3.18),
	'rack': Vector2(5.73,3.18), 'shed': Vector2(6.65,3.18),
}
const STAGES = {
	'sprinkler': [2,'well'],
	'feeder': [4,'granary'],
	'recycler': [7,'compost'],
}
static var RECIPES = preload('res://data/recipes/town_ferment.tres').fermentation()
var built := {}
var scraps := 0
var water := 0
var honey := 0
var nectar := 0
var batches := {}

func snapshot() -> Dictionary:
	return {built=built.duplicate(),scraps=scraps,water=water,honey=honey,nectar=nectar,batches=batches.duplicate(true)}

func restore(data: Dictionary):
	built = data.built.duplicate()
	scraps = data.scraps
	water = data.water
	honey = data.honey
	nectar = data.nectar
	batches = data.batches.duplicate(true)

func dawn(sky: String):
	if 'barrel' in built and sky == '雨': water = mini(3,water+1)
	if 'hive' in built and honey < 5:
		nectar += 1
		if nectar == 3:
			nectar = 0
			honey += 1
	for id in batches:
		if id == 'rack' and sky != '晴': continue
		var b = batches[id]
		if b.ready: continue
		if b.get('days',1) > 1: b.days -= 1
		else: b.ready = true
	if 'recycler' in built and 'compost' not in batches and scraps >= 2:
		scraps -= 2
		_start_compost()

func ready_count(include_ferment = true) -> int:
	var count := honey
	for id in batches:
		if id == 'ferment' and not include_ferment: continue
		if batches[id].ready: count += batches[id].count
	return count

func _wait_label(id: String) -> String:
	if id == 'rack': return '下个晴天完成'
	var days: int = batches[id].get('days',1)
	return '明日完成' if days == 1 else '还需%d天' % days

func menu(town,i: int):
	var farm = town.farm
	var options = {'建造 / 扩田  ·  储物箱材料也可用':_plans.bind(town),'作物图鉴 / 选种':_guide.bind(town)}
	var ready := ready_count(town.life.kitchen.near_ferment(town))
	if ready: options['一键领取设施成品  ·  共%d件' % ready] = collect_all.bind(town)
	if i >= 0 and i < farm.plots.size():
		var s = farm.plots[i]
		options['田地%d  ·  ' % (i+1)+farm._detail(i)] = farm._detail.bind(i)
		if s.tilled and s.vine < 0:
			options['施肥  ·  肥料×1，肥力+35'] = farm.fertilize.bind(i)
			if s.crop: options['拔除植株…'] = _confirm_pull.bind(town,i)
	for id in built:
		match id:
			'granary': options['粮仓  ·  打开储藏'] = town.open_chest.bind(town.bag.granary)
			'well': options['水井  ·  补满水壶'] = town.bag.repair.bind(Bag.CAN)
			'barrel': options['蓄水桶  ·  全田浇灌  %d/3' % water] = _irrigate.bind(farm)
			'hive': options['蜂箱  ·  取蜜 %d/5  ·  酿造%d/3天' % [honey,nectar]] = _collect_honey.bind(town.bag)
			'shed': options['农具棚  ·  修理 / 升级'] = _shed.bind(town)
			'compost','rack','nursery','ferment':
				var label: String = PLANS[id][0]+'  ·  '
				if id == 'ferment': label += '田地南侧 · '
				if id in batches:
					var b = batches[id]
					label += ('领取' if b.ready else _wait_label(id)+' · ')+Bag.NAMES[b.item]+'×%d' % b.count
				else: label += PLANS[id][2]
				if id == 'ferment': options[label] = town.life.kitchen.ferment.bind(town)
				elif id in batches: options[label] = _collect.bind(town.bag,id)
				else: options[label] = _inputs.bind(town,id)
	town.menu('农场  ·  %d格  ·  %s季  ·  %s' % [farm.plots.size(),farm.season,farm.weather],options,menu.bind(town,i),false)

func _guide(town) -> String:
	var options = {}
	for seed in town.farm.SPECIES:
		var spec = town.farm.SPECIES[seed]
		var label = '%s · %s %d天 · ¥%d' % [Bag.NAMES[spec.fruit],spec.seasons,spec.days,Bag.PRICES[spec.fruit]]
		if spec.repeat: label += ' · 每%d天共%d收' % [spec.repeat,spec.picks]
		if seed == Bag.CUCUMBER_SEED: label += ' · 支架'
		if seed == Bag.PUMPKIN_SEED: label += ' · 双格'
		if seed == Bag.POTATO_SEED: label += ' · 可双收'
		options[label+'  ×%d' % town.bag.items[seed]] = _equip.bind(town.bag,seed)
	town.menu('选种  ·  湿土过夜生长，换季休眠',options)
	return ''

func _equip(bag,seed: int) -> String:
	var slot = bag.find_slot(seed)
	if slot < 0: return '没有随身携带'+Bag.NAMES[seed]
	return bag.equip(slot)

func _confirm_pull(town,i: int) -> String:
	town.menu('提前拔除无法收获',{'拔除并收集残株':_pull.bind(town.farm,i)})
	return ''

func _pull(farm,i: int) -> String:
	farm.clear_crop(i)
	return '已拔除 · 残株 +1'

func _plans(town) -> String:
	var options = {}
	for id in PLANS:
		var plan = PLANS[id]
		var cost: Vector3i = plan[1]
		var label = plan[0]+' · '+plan[2]
		if id in built: label = '已建 · '+label
		else:
			var lock := _lock(town.farm,id)
			label += ' · '+lock if lock else ' · 木%d 石%d 玻%d' % [cost.x,cost.y,cost.z]
		options[label] = build.bind(town.farm,id)
	var stock: Vector3i = town.bag.available_stock()
	town.menu('农场设施 · 木%d 石%d 玻%d' % [stock.x,stock.y,stock.z],options,_plans.bind(town))
	return ''

func _lock(farm,id: String) -> String:
	if id not in STAGES: return ''
	var stage = STAGES[id]
	if farm.day+1 < stage[0]: return '第%d天起 · 需%s' % [stage[0],PLANS[stage[1]][0]]
	if stage[1] not in built: return '需要先建造'+PLANS[stage[1]][0]
	return ''

func build(farm,id: String) -> String:
	if id in built: return '已建成 · '+PLANS[id][2]
	var lock := _lock(farm,id)
	if lock: return lock
	if not farm.bag.change_stock(-PLANS[id][1]): return '未锁定建材不足，请检查背包和储物箱'
	built[id] = true
	farm.structure_changed()
	return PLANS[id][0]+'已建成 · '+PLANS[id][2]

func _irrigate(farm) -> String:
	if water == 0: return '桶里没有水，雨天自动蓄水'
	var watered := 0
	for i in farm.plots.size():
		var soil = farm.plots[i]
		if soil.watered == farm.day or not soil.tilled: continue
		soil.watered = farm.day
		farm._mark(i)
		watered += 1
	if not watered: return '没有需要浇水的耕地'
	water -= 1
	return '已浇水%d格' % watered

func _collect_honey(bag) -> String:
	if not honey: return '蜂蜜尚在酿造中'
	if not bag.give(Bag.HONEY,honey): return '背包空间不足'
	var result := '取得蜂蜜 ×%d' % honey
	honey = 0
	return result

func _inputs(town,id: String) -> String:
	var options = {}
	if id == 'compost': options['残株×2 → 肥料×2  ·  现有%d' % scraps] = _process_batch.bind(town.bag,id,-1)
	for fruit in Bag.CROPS:
		var label = Bag.NAMES[fruit]+'×1 → '
		if id == 'nursery': label += '优质种子×2'
		elif id == 'rack': label += '干菜×1'
		else: label += '肥料×2'
		options[label+'  ·  可用%d' % town.bag.carried.available(fruit)] = _process_batch.bind(town.bag,id,fruit)
	town.menu(PLANS[id][0]+(' · 下个晴天取货' if id == 'rack' else ' · 次日取货'),options,_inputs.bind(town,id))
	return ''

func _ferment(bag,recipe: Array) -> String:
	if 'ferment' in batches: return '请先取出成品'
	for item in recipe[0]:
		if bag.carried.available(item) < recipe[0][item]: return '随身未锁定的'+Bag.NAMES[item]+'不足'
	for item in recipe[0]: bag.take(item,recipe[0][item])
	batches.ferment = {item=recipe[1],count=recipe[2],quality=recipe[3],days=recipe[4],ready=false}
	return '发酵中 · %d天后领取%s' % [recipe[4],Bag.NAMES[recipe[1]]]

func _start_compost():
	batches.compost = {item=Bag.FERTILIZER,count=2,quality=0,ready=false}

func _process_batch(bag,id: String,fruit: int) -> String:
	if id in batches: return '请先取出成品'
	var quality := 0
	if fruit < 0:
		if scraps < 2: return '采收或拔除作物可获得残株'
		scraps -= 2
	else:
		quality = bag.take_one(fruit)
		if quality < 0: return '随身没有可用的作物'
	match id:
		'compost': _start_compost()
		'rack': batches[id] = {item=Bag.DRIED,count=1,quality=quality,ready=false}
		'nursery': batches[id] = {item=Bag.SEEDS[Bag.CROPS.find(fruit)],count=2,quality=1,ready=false}
	return PLANS[id][0]+' · 已开始加工'

func _collect(bag,id: String) -> String:
	var b = batches[id]
	if not b.ready: return _wait_label(id)
	if not bag.give(b.item,b.count,b.quality): return '背包空间不足，成品已保留'
	batches.erase(id)
	return '取得%s ×%d' % [Bag.NAMES[b.item],b.count]

func collect_all(town) -> String:
	var near: bool = town.life.kitchen.near_ferment(town)
	var total := ready_count(near)
	if not total: return '暂无可领取的成品'
	if honey: _collect_honey(town.bag)
	for id in batches.keys():
		if id == 'ferment' and not near: continue
		if batches[id].ready: _collect(town.bag,id)
	var left := ready_count(near)
	return '已领取%d件' % (total-left)+(' · 空间不足，保留%d件' % left if left else '')

func _shed(town) -> String:
	var options = {}
	for id in Bag.TOOLS:
		options['修理'+Bag.NAMES[id]+' · 木材×1'] = _repair.bind(town.bag,id)
	options['升级农具 · 打开经营菜单'] = town.life.menu.bind(town)
	town.menu('农具棚  ·  升级自动跳过不适用地块',options,_shed.bind(town))
	return ''

func _repair(bag,id: int) -> String:
	if bag.find_slot(id) < 0: return '请先取回工具'
	if bag.items[id] == Bag.USES: return '工具耐久已满'
	if not bag.change_stock(Vector3i(-1,0,0)): return '缺少木材'
	return bag.repair(id)

