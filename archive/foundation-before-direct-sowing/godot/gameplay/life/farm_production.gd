extends RefCounted

const Bag = preload('res://bag.gd')
const Transaction = preload('res://core/simulation/transaction.gd')
const FARM = preload('res://data/buildings/town_farm.tres')
static var PLANS := {}
static var FIELD_EDGE := {}
static var STAGES := {}
static var RECIPES = preload('res://data/recipes/town_ferment.tres').fermentation()

static func _static_init():
	for plan in FARM.entries:
		assert(plan.id not in PLANS)
		PLANS[plan.id] = [plan.label,plan.cost,plan.description]
		if plan.anchor != Vector2.ZERO: FIELD_EDGE[plan.id] = plan.anchor
		if plan.requires: STAGES[plan.id] = [plan.day,plan.requires]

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
	if 'barrel' in built and sky == '雨': water = mini(FARM.barrel_capacity,water+1)
	if 'hive' in built and honey < FARM.hive_capacity:
		nectar += 1
		if nectar == FARM.nectar_days:
			nectar = 0
			honey += 1
	for id in batches:
		if id == 'rack' and sky != '晴': continue
		var b = batches[id]
		if b.ready: continue
		if b.get('days',1) > 1: b.days -= 1
		else: b.ready = true
	if 'recycler' in built and 'compost' not in batches:
		_compost_scraps()

func ready_count(include_ferment = true) -> int:
	var count := honey
	for id in batches:
		if id == 'ferment' and not include_ferment: continue
		if batches[id].ready: count += batches[id].count
	return count

func _compost_scraps() -> bool:
	return Transaction.exchange({'scraps':FARM.compost_scraps},{'compost':1},_scrap_count,_use_scraps,_queue_compost)

func _queue_compost(_id,_amount):
	_start_compost()

func _scrap_count(_id) -> int:
	return scraps

func _use_scraps(_id,n: int):
	scraps -= n

func _ferment(bag,recipe: Array) -> String:
	if 'ferment' in batches: return '请先取出成品'
	if not bag.trade(recipe[0],{}):
		for item in recipe[0]:
			if bag.carried.available(item) < recipe[0][item]: return '随身未锁定的'+Bag.NAMES[item]+'不足'
		return '原料数量无效'
	batches.ferment = {item=recipe[1],count=recipe[2],quality=recipe[3],days=recipe[4],ready=false}
	return '发酵中 · %d天后领取%s' % [recipe[4],Bag.NAMES[recipe[1]]]

func _start_compost():
	batches.compost = {item=Bag.FERTILIZER,count=FARM.fertilizer_yield,quality=0,ready=false}

func _process_batch(bag,id: String,fruit: int) -> String:
	if id in batches: return '请先取出成品'
	if fruit < 0:
		if not _compost_scraps(): return '采收或拔除作物可获得残株'
		return PLANS[id][0]+' · 已开始加工'
	var quality: int = bag.take_one(fruit)
	if quality < 0: return '随身没有可用的作物'
	match id:
		'compost': _start_compost()
		'rack': batches[id] = {item=Bag.DRIED,count=1,quality=quality,ready=false}
		'nursery': batches[id] = {item=Bag.SEEDS[Bag.CROPS.find(fruit)],count=FARM.seed_yield,quality=1,ready=false}
	return PLANS[id][0]+' · 已开始加工'

func _collect(bag,id: String) -> String:
	var b = batches[id]
	if not b.ready: return _wait_label(id)
	if not _transfer(bag,id,b.item,b.count,b.quality): return '背包空间不足，成品已保留'
	return '取得%s ×%d' % [Bag.NAMES[b.item],b.count]

func _available(id: String) -> int:
	if id == 'hive': return honey
	return batches[id].count if batches[id].ready else 0

func _withdraw(id: String,n: int):
	if id == 'hive': honey -= n
	else: batches.erase(id)

func _transfer(bag,id: String,item: int,n: int,quality: int) -> bool:
	if n <= 0 or bag.carried.room(item,quality) < n: return false
	if not Transaction.exchange({id:n},{item:n},_available,_withdraw,bag.carried.credit.bind(quality)): return false
	bag.sync()
	return true

func _wait_label(id: String) -> String:
	if id == 'rack': return '下个晴天完成'
	var days: int = batches[id].get('days',1)
	return '明日完成' if days == 1 else '还需%d天' % days

func _collect_honey(bag) -> String:
	if not honey: return '蜂蜜尚在酿造中'
	var amount := honey
	if not _transfer(bag,'hive',Bag.HONEY,amount,0): return '背包空间不足'
	return '取得蜂蜜 ×%d' % amount
