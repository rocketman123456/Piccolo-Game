extends RefCounted

# Save IDs are append-only. Plans never enter a physical container.
enum { HOE, CAN, RADISH_SEED, CARROT_SEED, AXE, PICK, HAMMER, BASKET, WOOD, STONE, GLASS, RADISH, CARROT, BOARD, WALL, WINDOW, DOOR, TABLE, BED, ROOF, STAIRS, CHAIR, CABINET,
	BOOKCASE, SOFA, TV, DESK, STOVE, SINK, FRIDGE, PLANT, LAMP, SCREEN, BENCH, PLANTER, FENCE, LANTERN,
	POTATO_SEED, CABBAGE_SEED, STRAWBERRY_SEED, TOMATO_SEED, CUCUMBER_SEED, PUMPKIN_SEED,
	POTATO, CABBAGE, STRAWBERRY, TOMATO, CUCUMBER, PUMPKIN, EGG, MILK, FERTILIZER, MEAL, PICKLES, FEED, COAT, HONEY, DRIED,
	PLANK, BLOCK, WOOD_PANEL, STONE_PANEL, SOUP, OMELET, STEW, OFFERING }
const Catalog = preload('res://data/inventory/index.gd')
const Transaction = preload('res://core/simulation/transaction.gd')
# Transaction keys only; never stored in stacks or saves.
const MONEY = -2
const WEAR = -3
static var NAMES = Catalog.names
static var TOOLS = Catalog.tools
const BUILD_TOOLS = [HAMMER,AXE,PICK,BASKET]

static func build_tool(mode: int) -> int:
	match mode:
		KEY_DELETE: return AXE
		KEY_K: return PICK
		KEY_M,KEY_HOME: return BASKET
		KEY_C: return -1 # Sampling only reads a piece.
		_: return HAMMER
const PANELS = [WOOD_PANEL,STONE_PANEL]
const MATERIALS = [WOOD,STONE,GLASS,WOOD_PANEL,STONE_PANEL]
static var SEEDS = Catalog.seeds
static var CROPS = Catalog.fruits
static var PRICES = Catalog.prices
const USES = 40
const YIELD = Vector3i(12,8,4)
const TYPES = ['全部','工具','种子','建材','作物','食品','农资','服饰']
const QUALITY = ['普通','优质','特级']
const GATHER_TOOLS = [AXE,PICK,BASKET,BASKET]
const REQUIRED = {'hoe':HOE,'water':CAN,'harvest':BASKET}

# Each dictionary is a distinct stack. Null slots are empty; the two integer
# arrays are read indexes for world actions, not another source of inventory.
class Chest:
	var title: String
	var stacks = []
	var slots = []
	var counts = []
	var active = null

	static func category(id: int) -> int:
		return Catalog.items[id].category

	static func limit(id: int) -> int:
		return Catalog.items[id].stack_limit

	static func price(id: int,quality: int) -> int:
		return Catalog.prices.get(id,0)*(4+quality)/4

	func _init(label = '储物箱',capacity = 24):
		title = label
		stacks.resize(capacity)
		counts.resize(Catalog.names.size())
		reindex()

	func reindex():
		slots.resize(stacks.size())
		counts.fill(0)
		var has_active = false
		for i in stacks.size():
			var s = stacks[i]
			slots[i] = s.id if s else -1
			if not s: continue
			counts[s.id] += s.count
			if is_same(active,s): has_active = true
		if not has_active: active = null

	func index_of(stack) -> int:
		for i in stacks.size():
			if is_same(stacks[i],stack): return i
		return -1

	func find_slot(id: int) -> int:
		return index_of(active) if active and active.id == id else slots.find(id)

	func accepts(id: int) -> bool:
		if id < 0 or id >= Catalog.names.size() or (id >= BOARD and id <= LANTERN): return false
		match title:
			'冰箱': return id in Catalog.prices
			'衣柜': return id == COAT
			'粮仓': return id in Catalog.fruits or id in Catalog.seeds or id == FEED
		return true

	func available(id: int,minimum = 0) -> int:
		var n = 0
		for s in stacks:
			if s and s.id == id and not s.locked and s.quality >= minimum: n += s.count
		return n

	func room(id: int,q: int,slot = -1) -> int:
		if not accepts(id) or slot >= stacks.size(): return 0
		var cap = limit(id)
		var n = 0
		for i in range(0 if slot < 0 else slot,stacks.size() if slot < 0 else slot+1):
			var s = stacks[i]
			if not s: n += cap
			elif s.id == id and s.quality == q and not s.locked: n += cap-s.count
		return n

	func add(id: int,n: int,q = 0,slot = -1,durability = USES) -> bool:
		if n <= 0 or q < 0 or q >= QUALITY.size() or room(id,q,slot) < n: return false
		credit(id,n,q,slot,durability)
		return true

	func credit(id: int,n: int,q = 0,slot = -1,durability = USES):
		var cap = limit(id)
		if cap > 1:
			for i in stacks.size():
				if slot >= 0 and i != slot: continue
				var s = stacks[i]
				if not s or s.locked or s.id != id or s.quality != q: continue
				var moved = mini(cap-s.count,n)
				s.count += moved
				n -= moved
				if not n: break
		while n > 0:
			var i = stacks.find(null) if slot < 0 else slot
			var moved = mini(cap,n)
			stacks[i] = {'id':id,'count':moved,'quality':q,'durability':durability if id in Catalog.tools else 0,'locked':false}
			n -= moved
		reindex()

	func remove(id: int,n: int,minimum = 0) -> int:
		if n <= 0: return -1
		var quality := consume(id,1,false,minimum).x
		if quality < 0: return -1
		if not Transaction.exchange({id:n},{},available.bind(minimum),debit.bind(minimum),credit): return -1
		return quality

	func debit(id: int,n: int,minimum = 0):
		_consume(id,n,true,minimum)
		reindex()

	# Planting needs the first quality; a refund preview needs the number of
	# slots freed by exactly the same active-first, then low-quality order.
	func consume(id: int,n: int,apply: bool,minimum = 0) -> Vector2i:
		var result := _consume(id,n,apply,minimum)
		return Vector2i(result.x,result.y)

	# z is the change in spare room in surviving ordinary stacks, excluding
	# freed slots. A recipe may return the same item it consumed.
	func _consume(id: int,n: int,apply: bool,minimum = 0) -> Vector3i:
		var quality = -1
		var freed = 0
		var space := 0
		# Premium orders consume the lowest qualifying grade, even if a better stack is held.
		var held_first = not minimum and active and active.id == id and not active.locked
		if held_first:
			quality = active.quality
			if n >= active.count: freed += 1
			if not apply and not quality: space += n if n < active.count else active.count-limit(id)
			n -= deduct(find_slot(id),n) if apply else mini(n,active.count)
		for q in range(minimum,QUALITY.size()):
			if not n: break
			for i in stacks.size():
				var s = stacks[i]
				if not s or s.id != id or s.locked or s.quality != q or (held_first and is_same(s,active)): continue
				if quality < 0: quality = s.quality
				if n >= s.count: freed += 1
				if not apply and not q: space += n if n < s.count else s.count-limit(id)
				n -= deduct(i,n) if apply else mini(n,s.count)
				if not n: return Vector3i(quality,freed,space)
		return Vector3i(quality,freed,space)

	func deduct(i: int,n: int) -> int:
		if stacks[i].locked: return 0
		var moved = mini(n,stacks[i].count)
		stacks[i].count -= moved
		if not stacks[i].count: stacks[i] = null
		return moved

	func split(i: int,n: int) -> String:
		var s = stacks[i]
		if not s or s.locked or n <= 0 or n >= s.count: return '请选择未锁定的一组物品，拆出数量须小于总数'
		var j = stacks.find(null)
		if j < 0: return title+'已满，需要一个空格'
		stacks[j] = s.duplicate()
		stacks[j].count = n
		s.count -= n
		reindex()
		return '已拆出 %d 件到第 %d 格' % [n,j+1]

	func swap(a: int,b: int) -> String:
		if a == b: return ''
		var s = stacks[a]
		var t = stacks[b]
		if (s and s.locked) or (t and t.locked): return '请先解锁'
		if s and t and s.id == t.id and s.quality == t.quality and t.count < limit(t.id):
			t.count += deduct(a,limit(t.id)-t.count)
			if is_same(active,s) and not stacks[a]: active = t
			reindex()
			return '已合并同品质物品'
		stacks[a] = t
		stacks[b] = s
		reindex()
		return '已换位'

	func sort_slots(mode = 0):
		var loose = []
		for s in stacks:
			if s and not s.locked: loose.append(s)
		loose.sort_custom(func(a,b):
			match mode:
				0:
					if category(a.id) != category(b.id): return category(a.id) < category(b.id)
				1: return Catalog.names[a.id] < Catalog.names[b.id]
				2:
					if a.quality != b.quality: return a.quality > b.quality
				3:
					var diff = price(a.id,a.quality)-price(b.id,b.quality)
					if diff: return diff > 0
			return a.id < b.id)
		var j = 0
		for i in stacks.size():
			if stacks[i] and stacks[i].locked: continue
			stacks[i] = loose[j] if j < loose.size() else null
			j += 1
		reindex()

	func snapshot() -> Dictionary:
		return {'stacks':stacks.duplicate(true),'active':find_slot(active.id) if active else -1}

	func restore(data: Dictionary):
		stacks = data.stacks.duplicate(true)
		active = stacks[data.active] if data.active >= 0 else null
		reindex()

var carried = Chest.new('背包')
var storage = Chest.new('储物箱',48)
var shipping = Chest.new('卖货箱')
var fridge = Chest.new('冰箱')
var wardrobe = Chest.new('衣柜')
var granary = Chest.new('粮仓',96)
var backpack: Array:
	get: return carried.slots
var items = []
var plans = range(BOARD,LANTERN+1)
var building = false
var slots: Array:
	get: return plans if building else backpack
var coins = 0
var ledger = []
var flow = Vector2i.ZERO
var tool_level = {}
var unlocked = []
var held = RADISH_SEED
var seed_choice = RADISH_SEED
var blueprint = BOARD
var selected: int:
	get: return blueprint if building else held
var stock: Vector3i:
	get: return Vector3i(items[WOOD],items[STONE],items[GLASS])
	set(value):
		_apply_stock(value-stock,false)

func _init():
	for id in TOOLS:
		tool_level[id] = 0
		carried.add(id,1,0,id)
	tool_level[RADISH_SEED] = 0
	carried.add(RADISH_SEED,8,0,RADISH_SEED)
	carried.add(CARROT_SEED,6,0,CARROT_SEED)
	carried.add(WOOD,99)
	carried.add(STONE,60)
	carried.add(GLASS,12)
	carried.add(WOOD,21)
	wardrobe.add(COAT,1)
	equip(RADISH_SEED)

func sync():
	items.assign(carried.counts)
	for id in TOOLS:
		var i = carried.find_slot(id)
		items[id] = carried.stacks[i].durability if i >= 0 else 0

func find_slot(id: int) -> int:
	return plans.find(id) if building and id >= BOARD and id <= LANTERN else carried.find_slot(id)

func equip(index: int) -> String:
	if index < 0 or index >= slots.size() or slots[index] < 0: return '空格'
	if building: blueprint = plans[index]
	else:
		held = backpack[index]
		carried.active = carried.stacks[index]
		if held in SEEDS: seed_choice = held
		sync()
	return '手持  ·  '+NAMES[selected]

func sort_slots(mode = 0):
	if building: plans.sort()
	else:
		carried.sort_slots(mode)
		sync()

func expand() -> bool:
	if backpack.size() >= 48: return false
	carried.stacks.resize(backpack.size()+8)
	carried.reindex()
	return true

func give(id: int,n: int,quality = 0) -> bool:
	if n <= 0 or quality < 0 or quality >= QUALITY.size() or carried.room(id,quality) < n: return false
	if not Transaction.exchange({},{id:n},carried.available,carried.debit,carried.credit.bind(quality)): return false
	sync()
	return true

func take_one(id: int) -> int:
	var quality = carried.remove(id,1)
	if quality >= 0: sync()
	return quality

func take(id: int,n: int) -> bool:
	return n > 0 and trade({id:n},{})

func wear(id: int,n = 1) -> bool:
	if id not in TOOLS or carried.find_slot(id) < 0: return false
	return Transaction.exchange({id:n},{},_durability,_wear,carried.credit)

func _durability(id: int) -> int:
	var i = carried.find_slot(id)
	return carried.stacks[i].durability if i >= 0 else 0

func _wear(id: int,n: int):
	var stack = carried.stacks[carried.find_slot(id)]
	stack.durability -= n
	items[id] = stack.durability

func worn_tools() -> Array:
	var worn = []
	for stack in carried.stacks:
		if stack and stack.id in TOOLS and stack.durability < USES: worn.append(stack)
	return worn

func repair_tools(worn: Array):
	for stack in worn: stack.durability = USES
	sync()

func repair(id: int,slot = -1) -> String:
	if slot < 0: slot = carried.find_slot(id)
	if slot < 0 or id not in TOOLS or backpack[slot] != id: return '请选择随身工具'
	carried.stacks[slot].durability = USES
	sync()
	return NAMES[id]+'已修好'

func _item_ids(amounts: Dictionary) -> bool:
	for id in amounts:
		if not id is int or id < 0 or id >= NAMES.size(): return false
	return true

func trade(costs: Dictionary,outputs: Dictionary,extra: Chest = null) -> bool:
	return _item_ids(costs) and _item_ids(outputs) and _exchange(costs,outputs,extra)

func purchase(price: int,label: String,outputs := {},materials := {}) -> bool:
	if not _item_ids(materials) or not _item_ids(outputs): return false
	var costs := {MONEY:price}
	costs.merge(materials)
	return _exchange(costs,outputs,storage if materials else null,label)

func deliver(id: int,n: int,reward: int,label: String,minimum := 0) -> bool:
	if id < 0 or id >= NAMES.size() or n <= 0: return false
	return _exchange({id:n},{MONEY:reward},null,label,minimum)

func _count(id: int,extra: Chest,minimum: int,tool: int) -> int:
	if id == MONEY: return coins
	if id == WEAR: return _durability(tool)
	var amount: int = carried.available(id,minimum)
	if extra and (extra != storage or Chest.category(id) == 3): amount += extra.available(id,minimum)
	return amount

func _debit(id: int,n: int,extra: Chest,label: String,minimum: int,tool: int):
	if id == MONEY: earn(-n,label)
	elif id == WEAR: _wear(tool,n)
	else:
		var local := mini(n,carried.available(id,minimum)) if extra else n
		if local: carried.debit(id,local,minimum)
		if local < n: extra.debit(id,n-local,minimum)

func _credit(id: int,n: int,label: String,refund: bool):
	if id == MONEY:
		earn(n,label)
		return
	var local := mini(n,carried.room(id,0)) if refund else n
	if local: carried.credit(id,local)
	if local < n: storage.credit(id,n-local)

func _exchange(costs: Dictionary,outputs: Dictionary,extra: Chest = null,label := '',minimum := 0,tool := -1,refund := false) -> bool:
	if outputs.size() > int(outputs.has(MONEY)) and not _fits(costs,outputs,refund): return false
	if not Transaction.exchange(costs,outputs,_count.bind(extra,minimum,tool),_debit.bind(extra,label,minimum,tool),_credit.bind(label,refund)): return false
	if not costs.has(MONEY) or costs.size() > 1 or outputs: sync()
	return true

func available_stock() -> Vector3i:
	var total = Vector3i.ZERO
	for i in 3: total[i] = carried.available(MATERIALS[i])+storage.available(MATERIALS[i])
	return total

func stock_snapshot() -> Dictionary:
	var data = {}
	for box in [carried,storage]:
		var records = {}
		for i in box.slots.size():
			if box.slots[i] in MATERIALS or box.slots[i] in BUILD_TOOLS: records[i] = box.stacks[i].duplicate()
		data['carried' if box == carried else 'storage'] = records
	data.active = carried.find_slot(held) if carried.active else -1
	return data

func restore_stock(data: Dictionary):
	for box in [carried,storage]:
		var records = data.carried if box == carried else data.storage
		for i in box.slots.size():
			if box.slots[i] in MATERIALS or box.slots[i] in BUILD_TOOLS: box.stacks[i] = null
		for i in records: box.stacks[i] = records[i].duplicate()
		box.reindex()
	carried.active = carried.stacks[data.active] if data.active >= 0 else null
	sync()

func available_panel(i: int) -> int:
	return carried.available(PANELS[i])+storage.available(PANELS[i])

# Preview the same active-first debits as the commit. Each empty slot can
# only be claimed once, including slots freed by spending the inputs.
func _fits(costs: Dictionary,outputs: Dictionary,refund: bool) -> bool:
	if not Transaction.valid(costs) or not Transaction.valid(outputs): return false
	var remaining = outputs.duplicate() if refund else outputs
	for box in ([carried,storage] if refund else [carried]):
		var free: int = box.stacks.count(null)
		var changes := {}
		for id in costs:
			if id == MONEY or id == WEAR or not costs[id]: continue
			var n: int = costs[id]
			if box == storage: n -= mini(n,carried.available(id))
			if not n: continue
			var preview: Vector3i = box._consume(id,n,false)
			free += preview.y
			if id in outputs: changes[id] = preview.z
		var fits := true
		for id in remaining:
			if id == MONEY or not remaining[id]: continue
			if not box.accepts(id): return false
			var cap := Chest.limit(id)
			var needed: int = remaining[id]-changes.get(id,0)
			for s in box.stacks:
				if s and s.id == id and not s.quality and not s.locked: needed -= cap-s.count
			needed = maxi(0,needed)
			var used := mini(free,(needed+cap-1)/cap)
			free -= used
			var left := maxi(0,needed-used*cap)
			if refund: remaining[id] = left
			if left: fits = false
		if fits: return true
	return false

func can_change_stock(delta: Vector3i,panels := Vector2i.ZERO) -> bool:
	return _apply_stock(delta,true,panels,-1,true)

func change_stock(delta: Vector3i,panels := Vector2i.ZERO,tool := -1) -> bool:
	return _apply_stock(delta,true,panels,tool)

func _apply_stock(delta: Vector3i,include_storage: bool,panels := Vector2i.ZERO,tool := -1,preview := false) -> bool:
	var costs := {}
	var outputs := {}
	for i in MATERIALS.size():
		var amount = delta[i] if i < 3 else panels[i-3]
		if amount < 0: costs[MATERIALS[i]] = -amount
		elif amount > 0: outputs[MATERIALS[i]] = amount
	if tool >= 0: costs[WEAR] = 1
	var extra: Chest = storage if include_storage else null
	if preview: return Transaction.can_pay(costs,_count.bind(extra,0,tool)) and _fits(costs,outputs,include_storage)
	return _exchange(costs,outputs,extra,'',0,tool,include_storage)

func move_items(chest: Chest,id: int,withdraw: bool,quantity: int,slot = -1,source_slot = -1) -> String:
	if building: return '施工期间不能转移物品'
	if id < 0: return '空格'
	var source = chest if withdraw else carried
	var dest = carried if withdraw else chest
	if source_slot < 0: source_slot = source.find_slot(id)
	if source_slot < 0 or source.slots[source_slot] != id: return '没有可转移的物品'
	var s = source.stacks[source_slot]
	if s.locked: return '请先解锁'
	if slot >= 0 and slot < dest.stacks.size() and dest.stacks[slot] and dest.stacks[slot].locked: return '请先解锁目标格'
	if not dest.accepts(id): return dest.title+'不能存放'+NAMES[id]
	var n = s.count if quantity == -1 else mini(quantity,s.count)
	if n <= 0: return '请选择转移数量'
	if dest.room(id,s.quality,slot) < n: return '目标格不能容纳这组物品' if slot >= 0 else dest.title+'空间不足，请拆分或整理'
	var available = func(_id): return s.count
	var debit = func(_id,amount): source.deduct(source_slot,amount)
	if not Transaction.exchange({id:n},{id:n},available,debit,dest.credit.bind(s.quality,slot,s.durability)): return '没有可转移的物品'
	source.reindex()
	sync()
	return ('取回' if withdraw else '放入')+NAMES[id]+' × '+str(n)

func deposit(chest: Chest,mode: int) -> String:
	if building: return '施工期间不能转移物品'
	var total = 0
	var left = 0
	for i in backpack.size():
		var s = carried.stacks[i]
		if not s or s.locked: continue
		if mode == KEY_G and not chest.counts[s.id]: continue
		if mode == KEY_B and Chest.category(s.id) != 3: continue
		if mode == KEY_H and s.id not in CROPS: continue
		var n = mini(chest.room(s.id,s.quality),s.count)
		left += s.count-n
		if n:
			move_items(chest,s.id,false,n,-1,i)
			total += n
	return '存入 %d 件' % total+('，%d 件无法放入' % left if left else '（跳过锁定物品）')

func earn(amount: int,label: String):
	coins += amount
	if amount > 0: flow.x += amount
	else: flow.y -= amount
	ledger.append('%s  %s¥%d  ·  余额 ¥%d' % [label,'+' if amount >= 0 else '-',absi(amount),coins])

func sale_total() -> int:
	var total = 0
	for s in shipping.stacks:
		if s and not s.locked: total += Chest.price(s.id,s.quality)*s.count
	return total

func sell() -> String:
	var income = sale_total()
	if not income: return '卖货箱里没有可售的未锁定物品'
	var costs := {}
	for s in shipping.stacks:
		if s and not s.locked and s.id in PRICES: costs[s.id] = costs.get(s.id,0)+s.count
	if not Transaction.exchange(costs,{MONEY:income},shipping.available,shipping.debit,_credit.bind('卖货箱',false)): return '卖货箱里没有可售的未锁定物品'
	return '已售出  +¥ %d' % income

func requirement(job: String,resource = -1,candidate = -1) -> String:
	var item = selected if candidate < 0 else candidate
	if job == 'sow':
		if item not in SEEDS: return '请先选择种子'
		if not carried.available(item): return '随身种袋空了或已锁定，请解锁、取回或购种'
	elif job == 'gather' or job in REQUIRED:
		var tool = GATHER_TOOLS[resource] if job == 'gather' else REQUIRED[job]
		if carried.find_slot(tool) < 0: return '请先取回'+NAMES[tool]
		if item != tool: return '请先选择'+NAMES[tool]
		if items[tool] == 0:
			return '水壶已空，去水井或洗菜池补水' if tool == CAN else '工具损坏，用农具棚修理或吃便当'
	return ''

func gather(index: int) -> String:
	var reason = requirement('gather',index)
	if reason: return reason
	var id = FEED if index == 3 else MATERIALS[index]
	var base = 1 if index == 3 else YIELD[index]
	var n = base + ((base + 1) / 2) * tool_level[GATHER_TOOLS[index]]
	if not _exchange({WEAR:1},{id:n},null,'',0,selected): return '背包空间不足，请先整理'
	return NAMES[id]+' +'+str(n)

func snapshot() -> Dictionary:
	return {'carried':carried.snapshot(),'storage':storage.snapshot(),'shipping':shipping.snapshot(),
		'fridge':fridge.snapshot(),'wardrobe':wardrobe.snapshot(),'granary':granary.snapshot(),'plans':plans.duplicate(),
		'coins':coins,'flow':flow,'ledger':ledger.duplicate(),'tool_level':tool_level.duplicate(),'unlocked':unlocked.duplicate(),
		'building':building,'held':held,'seed_choice':seed_choice,'blueprint':blueprint}

func restore(data: Dictionary):
	carried.restore(data.carried)
	storage.restore(data.storage)
	shipping.restore(data.shipping)
	fridge.restore(data.fridge)
	wardrobe.restore(data.wardrobe)
	granary.restore(data.granary)
	plans.assign(data.plans)
	coins = data.coins
	flow = data.get('flow',Vector2i.ZERO)
	ledger.assign(data.ledger)
	tool_level = data.tool_level.duplicate()
	unlocked.assign(data.unlocked)
	building = data.building
	held = data.held
	seed_choice = data.seed_choice
	blueprint = data.blueprint
	sync()
