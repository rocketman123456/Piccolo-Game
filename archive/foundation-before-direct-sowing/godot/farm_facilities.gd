extends 'res://gameplay/life/farm_production.gd'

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
			'barrel': options['蓄水桶  ·  全田浇灌  %d/%d' % [water,FARM.barrel_capacity]] = _irrigate.bind(farm)
			'hive': options['蜂箱  ·  取蜜 %d/%d  ·  酿造%d/%d天' % [honey,FARM.hive_capacity,nectar,FARM.nectar_days]] = _collect_honey.bind(town.bag)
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


func _inputs(town,id: String) -> String:
	var options = {}
	if id == 'compost': options['残株×%d → 肥料×%d  ·  现有%d' % [FARM.compost_scraps,FARM.fertilizer_yield,scraps]] = _process_batch.bind(town.bag,id,-1)
	for fruit in Bag.CROPS:
		var label = Bag.NAMES[fruit]+'×1 → '
		if id == 'nursery': label += '优质种子×%d' % FARM.seed_yield
		elif id == 'rack': label += '干菜×1'
		else: label += '肥料×%d' % FARM.fertilizer_yield
		options[label+'  ·  可用%d' % town.bag.carried.available(fruit)] = _process_batch.bind(town.bag,id,fruit)
	town.menu(PLANS[id][0]+(' · 下个晴天取货' if id == 'rack' else ' · 次日取货'),options,_inputs.bind(town,id))
	return ''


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

