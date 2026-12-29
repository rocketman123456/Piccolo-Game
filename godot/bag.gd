extends RefCounted

# Save IDs are append-only. Plans never enter a physical container.
enum { HOE, CAN, RADISH_SEED, CARROT_SEED, AXE, PICK, HAMMER, BASKET, WOOD, STONE, GLASS, RADISH, CARROT, BOARD, WALL, WINDOW, DOOR, TABLE, BED, ROOF, STAIRS, CHAIR, CABINET,
	BOOKCASE, SOFA, TV, DESK, STOVE, SINK, FRIDGE, PLANT, LAMP, SCREEN, BENCH, PLANTER, FENCE, LANTERN,
	POTATO_SEED, CABBAGE_SEED, STRAWBERRY_SEED, TOMATO_SEED, CUCUMBER_SEED, PUMPKIN_SEED,
	POTATO, CABBAGE, STRAWBERRY, TOMATO, CUCUMBER, PUMPKIN, EGG, MILK, FERTILIZER, MEAL, PICKLES, FEED, COAT, HONEY, DRIED,
	PLANK, BLOCK, WOOD_PANEL, STONE_PANEL, SOUP, OMELET, STEW, OFFERING }
const Catalog = preload('res://data/inventory/index.gd')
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

	func find_slot(id: int) -> int:
		if active and active.id == id:
			for i in stacks.size():
				if is_same(stacks[i],active): return i
		return slots.find(id)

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
		return true

	func remove(id: int,n: int,minimum = 0) -> int:
		if n <= 0 or available(id,minimum) < n: return -1
		var result = consume(id,n,true,minimum)
		reindex()
		return result.x

	# Planting needs the first quality; a refund preview needs the number of
	# slots freed by exactly the same active-first, then low-quality order.
	func consume(id: int,n: int,apply: bool,minimum = 0) -> Vector2i:
		var quality = -1
		var freed = 0
		# Premium orders consume the lowest qualifying grade, even if a better stack is held.
		var held_first = not minimum and active and active.id == id and not active.locked
		if held_first:
			quality = active.quality
			if n >= active.count: freed += 1
			n -= deduct(find_slot(id),n) if apply else mini(n,active.count)
		for q in range(minimum,QUALITY.size()):
			if not n: break
			for i in stacks.size():
				var s = stacks[i]
				if not s or s.id != id or s.locked or s.quality != q or (held_first and is_same(s,active)): continue
				if quality < 0: quality = s.quality
				if n >= s.count: freed += 1
				n -= deduct(i,n) if apply else mini(n,s.count)
				if not n: return Vector2i(quality,freed)
		return Vector2i(quality,freed)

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
	if not carried.add(id,n,quality): return false
	sync()
	return true

func take_one(id: int) -> int:
	var quality = carried.remove(id,1)
	if quality >= 0: sync()
	return quality

func take(id: int,n: int) -> bool:
	if carried.remove(id,n) < 0: return false
	sync()
	return true

func wear(id: int,n = 1) -> bool:
	if id not in TOOLS or n < 0 or items[id] < n: return false
	var i = carried.find_slot(id)
	if i < 0: return false
	carried.stacks[i].durability -= n
	items[id] -= n
	return true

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

func trade(costs: Dictionary,outputs: Dictionary) -> bool:
	for id in costs:
		if costs[id] < 0 or carried.available(id) < costs[id]: return false
	var before = carried.snapshot()
	for id in costs:
		if costs[id]: carried.remove(id,costs[id])
	for id in outputs:
		if outputs[id] and not carried.add(id,outputs[id]):
			carried.restore(before)
			return false
	sync()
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

func can_change_stock(delta: Vector3i,panels := Vector2i.ZERO) -> bool:
	return _stock_fits(delta,panels,[carried,storage])

# Pay first, then fill matching stacks before using whole slots. A refund
# cannot match a material paid in the same net change.
func _stock_fits(raw: Vector3i,panels: Vector2i,boxes: Array) -> bool:
	var delta = [raw.x,raw.y,raw.z,panels.x,panels.y]
	for box in boxes:
		var free = box.stacks.count(null)
		for i in MATERIALS.size():
			if delta[i] >= 0: continue
			var id = MATERIALS[i]
			var n = mini(-delta[i],box.available(id))
			if n:
				free += box.consume(id,n,false).y
				delta[i] += n
		for i in MATERIALS.size():
			if delta[i] <= 0: continue
			var id = MATERIALS[i]
			var cap = Chest.limit(id)
			for s in box.stacks:
				if s and s.id == id and not s.locked and not s.quality:
					delta[i] -= mini(delta[i],cap-s.count)
					if not delta[i]: break
			var n = mini(delta[i],free*cap)
			free -= (n+cap-1)/cap
			delta[i] -= n
		if delta.count(0) == MATERIALS.size(): return true
	return false

func change_stock(delta: Vector3i,panels := Vector2i.ZERO) -> bool:
	return _apply_stock(delta,true,panels)

func _apply_stock(delta: Vector3i,include_storage: bool,panels := Vector2i.ZERO) -> bool:
	var boxes = [carried,storage] if include_storage else [carried]
	if not _stock_fits(delta,panels,boxes): return false
	for refund in [false,true]:
		for i in MATERIALS.size():
			var id = MATERIALS[i]
			var amount = delta[i] if i < 3 else panels[i-3]
			if amount == 0 or (amount > 0) != refund: continue
			var left = absi(amount)
			for box in boxes:
				var n = mini(left,box.room(id,0) if refund else box.available(id))
				if n:
					if refund: box.add(id,n)
					else: box.remove(id,n)
					left -= n
				if not left: break
	sync()
	return true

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
	if not dest.add(id,n,s.quality,slot,s.durability): return '目标格不能容纳这组物品' if slot >= 0 else dest.title+'空间不足，请拆分或整理'
	source.deduct(source_slot,n)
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
	for i in shipping.stacks.size():
		var s = shipping.stacks[i]
		if s and not s.locked and s.id in PRICES: shipping.stacks[i] = null
	shipping.reindex()
	earn(income,'卖货箱')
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
	if not give(id,n): return '背包空间不足，请先整理'
	wear(selected)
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
