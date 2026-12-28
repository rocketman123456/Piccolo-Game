extends RefCounted

enum { HOE, CAN, RADISH_SEED, CARROT_SEED, AXE, PICK, HAMMER, BASKET, WOOD, STONE, GLASS, RADISH, CARROT, BOARD, WALL, WINDOW, DOOR, TABLE, BED, ROOF, STAIRS, CHAIR, CABINET,
	BOOKCASE, SOFA, TV, DESK, STOVE, SINK, FRIDGE, PLANT, LAMP, SCREEN, BENCH, PLANTER, FENCE, LANTERN }
const NAMES = ['锄头','水壶','白萝卜种','胡萝卜种','手斧','铁镐','木槌','采收篮','木材','石材','玻璃','白萝卜','胡萝卜','地板','木墙','格窗','推门','矮桌','床铺','瓦顶','直梯','木椅','衣柜',
	'书架','双人沙发','显像管电视','写字台','燃气灶','洗菜池','双门冰箱','盆栽','落地灯','竹屏风','长凳','花箱','木栅栏','石灯笼']
const TOOLS = [HOE,CAN,AXE,PICK,HAMMER,BASKET]
const USES = 40
const YIELD = Vector3i(12,8,4)
# Item ids own the stack. The belt is the first row of the same layout.
var items = [40,40,8,6,40,40,40,40,120,60,12,0,0]
const PRICES = {RADISH:36,CARROT:58}
class Chest:
	var slots = []
	var counts = []
	func _init():
		slots.resize(24)
		slots.fill(-1)
		counts.resize(BOARD)
		counts.fill(0)
	func sort_slots():
		slots.fill(-1)
		var index = 0
		for id in BOARD:
			if counts[id]:
				slots[index] = id
				index += 1

var storage = Chest.new()
var shipping = Chest.new()
var backpack = []
var plans = []
var building = false
var slots: Array:
	get: return plans if building else backpack
var coins = 0
var unlimited = false
var held = RADISH_SEED
var seed_choice = RADISH_SEED
var blueprint = BOARD
var selected: int:
	get: return blueprint if building else held
var stock: Vector3i:
	get: return Vector3i(items[WOOD],items[STONE],items[GLASS])
	set(value):
		items[WOOD] = value.x
		items[STONE] = value.y
		items[GLASS] = value.z

func _init():
	reset_layout(backpack,range(BOARD))
	reset_layout(plans,range(BOARD,NAMES.size()))

func reset_layout(page: Array, order: Array):
	page.assign(order)
	while page.size() < 24: page.append(-1)

func sort_slots():
	if building:
		reset_layout(plans,range(BOARD,NAMES.size()))
		return
	var order = TOOLS.duplicate()
	for id in BOARD:
		if id not in TOOLS and items[id] > 0: order.append(id)
	for id in BOARD:
		if id not in order: order.append(id)
	reset_layout(backpack,order)

func equip(index: int) -> String:
	if slots[index] < 0: return '空格'
	if building: blueprint = slots[index]
	else:
		held = slots[index]
		if held in [RADISH_SEED,CARROT_SEED]: seed_choice = held
	return '手持  ·  '+NAMES[selected]

func move_items(chest: Chest,id: int,withdraw: bool,quantity: int,slot = -1) -> String:
	if building or id >= BOARD: return '施工期间不能转移物品'
	if id < 0: return '空格'
	if id in TOOLS: return '随身工具不可寄存'
	var source = chest.counts if withdraw else items
	var dest = items if withdraw else chest.counts
	var n = source[id] if quantity == -1 else clampi(quantity,0,source[id])
	if n == 0: return '没有可转移的物品'
	var layout = backpack if withdraw else chest.slots
	var current = layout.find(id)
	if slot >= 0 and layout[slot] not in [-1,id]: return '目标格已有其他物品'
	if current < 0:
		if slot < 0: slot = layout.find(-1)
		if slot < 0: return '没有空格'
		layout[slot] = id
	elif slot >= 0 and current != slot:
		layout[current] = -1
		layout[slot] = id
	source[id] -= n
	dest[id] += n
	if withdraw and source[id] == 0: chest.slots[chest.slots.find(id)] = -1
	return ('取回' if withdraw else '放入') + NAMES[id] + ' × '+str(n)

func sale_total() -> int:
	var total = 0
	for id in PRICES: total += shipping.counts[id]*PRICES[id]
	return total

func sell() -> String:
	var income = sale_total()
	if not income: return '卖货箱里没有可售作物'
	for id in PRICES:
		if shipping.counts[id]:
			shipping.slots[shipping.slots.find(id)] = -1
			shipping.counts[id] = 0
	coins += income
	return '作物已售出  +¥ %d' % income

func refill_seeds() -> String:
	var added = 0
	for id in [RADISH_SEED,CARROT_SEED]:
		var missing = maxi(0,(8 if id == RADISH_SEED else 6)-items[id]-storage.counts[id]-shipping.counts[id])
		items[id] += missing
		added += missing
	return '已补种子 × %d' % added if added else '种子已满（含两只箱子）'

func repair(id: int) -> String:
	if id not in TOOLS: return '请选择工具'
	items[id] = USES
	return NAMES[id]+'已修好'

const GATHER_TOOLS = [AXE,PICK,BASKET]
const REQUIRED = {'hoe':HOE,'water':CAN,'harvest':BASKET}

# Both the prompt and the commit use the same equipment and stock rules.
func requirement(job: String, resource = -1, candidate = -1) -> String:
	var item = selected if candidate < 0 else candidate
	if job == 'sow':
		if item not in [RADISH_SEED,CARROT_SEED]: return '请先选择白萝卜种或胡萝卜种'
		if items[item] == 0: return '随身种袋空了，从储物箱取回或去北侧卖货箱补种'
	elif job == 'gather' or job in REQUIRED:
		var tool = GATHER_TOOLS[resource] if job == 'gather' else REQUIRED[job]
		if item != tool: return '请先选择'+NAMES[tool]
		if items[tool] == 0: return '工具损坏，打开背包修理'
	return ''

func gather(index: int) -> String:
	var reason = requirement('gather',index)
	if reason: return reason
	items[selected] -= 1
	items[WOOD+index] += YIELD[index]
	return NAMES[WOOD+index]+' +'+str(YIELD[index])
