extends RefCounted

const Schema = preload('res://core/save/schema.gd')
const House = preload('res://foundation/house.gd')

# A slot holds one stack. Only the first row is addressable by the tool switch.
const WIDTH = 6
const SIZE = WIDTH * 5
const LIMIT = 99
const TOOLS = ['hoe','can','axe','pick','hammer']
const NAMES = {
	'tree_seed':'树种', 'twig':'树枝', 'stone':'石头', 'bench':'初级加工台', 'stove':'简易灶台',
	'hoe':'石锄', 'can':'洒水壶', 'axe':'石斧', 'pick':'石镐', 'hammer':'木锤',
	'board':'木地板', 'wall':'木墙', 'door':'推门', 'window':'格窗', 'stairs':'木楼梯',
	'roof':'瓦顶', 'table':'木桌', 'chair':'木椅', 'turnip_seed':'白萝卜种',
	'carrot_seed':'胡萝卜种', 'turnip':'白萝卜', 'carrot':'胡萝卜', 'soup':'双色萝卜汤'
}

var slots: Array[String] = []
var amounts := PackedInt32Array()
var current := 0
var revision := 0

func _init():
	slots.resize(SIZE)
	amounts.resize(SIZE)

func held() -> String:
	return slots[current]

func cycle(direction: int):
	for offset in WIDTH:
		current = posmod(current+direction,WIDTH)
		if held(): break

func count(id: String) -> int:
	var n := 0
	for i in SIZE:
		if slots[i] == id: n += amounts[i]
	return n

func swap(a: int,b: int):
	if a == b: return
	var id := slots[a]
	var n := amounts[a]
	slots[a] = slots[b]
	amounts[a] = amounts[b]
	slots[b] = id
	amounts[b] = n
	revision += 1

# Plan only touched slots. A failed craft, harvest or refund never partially settles.
func exchange(cost: Dictionary,output: Dictionary,preview := false) -> String:
	var changes := {}
	for id in cost:
		var need: int = cost[id]
		if not NAMES.has(id) or need <= 0: return '无效材料'
		# Keep the selected stack available for consecutive placements.
		for offset in SIZE:
			var i := (current+1+offset)%SIZE
			if slots[i] != id: continue
			var used := mini(need,amounts[i])
			changes[i] = [id if amounts[i] > used else '',amounts[i]-used]
			need -= used
			if need == 0: break
		if need: return '还缺%s × %d' % [NAMES[id],need]
	for id in output:
		var left: int = output[id]
		if not NAMES.has(id) or left <= 0: return '无效物品'
		var tool: bool = id in TOOLS
		# Fill partial stacks first, then empty slots (including consumed stacks).
		for pass_index in 2:
			var first := 0 if tool or pass_index == 0 else WIDTH
			for i in range(first,SIZE):
				var item: String = changes[i][0] if changes.has(i) else slots[i]
				if item != (id if pass_index == 0 else ''): continue
				var before: int = changes[i][1] if changes.has(i) else amounts[i]
				var put := mini(LIMIT-before,left)
				if not put: continue
				changes[i] = [id,before+put]
				left -= put
				if not left: break
			if not left: break
		if left: return '背包空间不足'
	if not preview:
		for i in changes:
			slots[i] = changes[i][0]
			amounts[i] = changes[i][1]
		revision += 1
	return ''

func snapshot() -> Dictionary:
	return {'slots':slots,'amounts':amounts,'current':current}

func restore(data: Dictionary) -> bool:
	if not Schema.sequence(data.get('slots'),TYPE_STRING,SIZE) or not Schema.index(data.get('current'),WIDTH): return false
	if not data.get('amounts') is PackedInt32Array or data.amounts.size() != SIZE: return false
	for i in SIZE:
		var id: String = data.slots[i]
		var n: int = data.amounts[i]
		if id == '' and n == 0: continue
		if not NAMES.has(id) or n < 1 or n > LIMIT: return false
	slots.assign(data.slots)
	amounts = data.amounts
	current = data.current
	revision += 1
	return true
