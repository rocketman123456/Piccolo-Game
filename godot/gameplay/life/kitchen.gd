extends RefCounted

const Bag = preload('res://bag.gd')
const Cabin = preload('res://cabin.gd')
const FERMENT = Vector2(3.28,3.18)
enum Station { HAND, STOVE, SHRINE }
static var HAND = preload('res://data/recipes/town_hand.tres').meals()
static var STOVE = preload('res://data/recipes/town_stove.tres').meals()
static var SHRINE = [HAND[0]] + preload('res://data/recipes/town_shrine.tres').meals()
const STOVE_HINT = '请在宅地铺地板、安放燃气灶，走到灶前再料理'
const SHRINE_HINT = '请先修缮社务所和御厨房，再到正殿东南侧的御厨房'
const FERMENT_HINT = '请在农场设施建造发酵缸，再走到田地南侧的缸前'

func _at_stove(town) -> bool:
	if town.mystery or town.precinct.active or town.cabin.editing: return false
	var item = town.cabin.nearby(town.player)
	return item != null and item.kind == Cabin.STOVE

func _at_shrine(town) -> bool:
	var p = town.precinct
	return p.active and p.inside and p.stage > p.ROOMS.find('御厨房') and p.nearby() == '御厨房'

func near_ferment(town) -> bool:
	return not town.mystery and not town.precinct.active and not town.cabin.editing and 'ferment' in town.farm.facilities.built and town.player.distance_squared_to(FERMENT) <= Cabin.REACH*Cabin.REACH

func menu(town):
	if _at_shrine(town): _recipes(town,Station.SHRINE)
	elif near_ferment(town): ferment(town)
	elif _at_stove(town): _recipes(town,Station.STOVE)
	else: _recipes(town,Station.HAND)

func shrine(town):
	if not _at_shrine(town):
		town.tell(SHRINE_HINT)
		return
	_recipes(town,Station.SHRINE)

func _recipes(town,station: Station):
	var options = {}
	var title = '随身料理 · 仅使用背包食材'
	if station == Station.SHRINE:
		title = '御厨房 · 随身未锁定食材'
		_rows(town,options,SHRINE,station)
		options['随身料理 / 腌渍'] = _recipes.bind(town,Station.HAND)
	else:
		if station == Station.STOVE:
			title = '燃气灶 · 随身 + 冰箱'
			_rows(town,options,STOVE,station)
		_rows(town,options,HAND,station)
		if station == Station.HAND: options['燃气灶 · 山菜汤 / 厚蛋烧 / 奶油炖菜'] = _hint.bind(STOVE_HINT)
		options['御厨房 · 参拜便当 / 神馔'] = _hint.bind(SHRINE_HINT)
		options['发酵缸 · 蜜渍腌菜 / 牧场便当'] = _hint.bind(FERMENT_HINT)
	town.menu(title,options,_recipes.bind(town,station))

func _hint(text: String) -> String:
	return text

func _rows(town,options: Dictionary,recipes: Array,station: Station):
	for recipe in recipes:
		var label = town.life._list(recipe[0])+' → '+town.life._list(recipe[1])
		if station == Station.SHRINE and recipe[1].has(Bag.MEAL): label = '参拜便当 · '+label
		options[label] = _cook.bind(town,recipe,station)

func _cook(town,recipe: Array,station: Station) -> String:
	var stove = station == Station.STOVE
	if stove and not _at_stove(town): return STOVE_HINT
	if station == Station.SHRINE and not _at_shrine(town): return SHRINE_HINT
	var bag = town.bag
	var inputs: Dictionary = recipe[0]
	var outputs: Dictionary = recipe[1]
	var costs = {}
	for id in inputs:
		var n: int = inputs[id]
		costs[id] = mini(bag.carried.available(id),n)
		var missing: int = n-costs[id]
		if stove and missing: missing -= bag.fridge.available(id)
		if missing > 0:
			var total: int = bag.items[id]+(bag.fridge.counts[id] if stove else 0)
			return '缺少未锁定的%s×%d' % [Bag.NAMES[id],missing]+(' · 请先解锁' if total >= n else '')
	# trade checks capacity after spending the carried share; only then touch the fridge.
	if not bag.trade(costs,outputs): return '背包没有空间存放成品，食材已保留'
	for id in inputs:
		if inputs[id] > costs[id]: bag.fridge.remove(id,inputs[id]-costs[id])
	town.autosave_due = true
	return '制成 '+town.life._list(outputs)

func ferment(town) -> String:
	if not near_ferment(town): return FERMENT_HINT
	var works = town.farm.facilities
	var options = {}
	if 'ferment' in works.batches:
		var batch = works.batches.ferment
		var state = '领取' if batch.ready else works._wait_label('ferment')
		options['%s · %s%s×%d' % [state,Bag.QUALITY[batch.quality],Bag.NAMES[batch.item],batch.count]] = _collect.bind(town)
	else:
		for recipe in works.RECIPES:
			var label = '%s → %s%s×%d · %d天' % [town.life._list(recipe[0]),Bag.QUALITY[recipe[3]],Bag.NAMES[recipe[1]],recipe[2],recipe[4]]
			options[label] = _start.bind(town,recipe)
	options['随身料理 / 腌渍'] = _recipes.bind(town,Station.HAND)
	town.menu('发酵缸 · 使用随身未锁定原料',options,ferment.bind(town))
	return ''

func _start(town,recipe: Array) -> String:
	if not near_ferment(town): return FERMENT_HINT
	var works = town.farm.facilities
	var result = works._ferment(town.bag,recipe)
	if 'ferment' in works.batches: town.autosave_due = true
	return result

func _collect(town) -> String:
	if not near_ferment(town): return FERMENT_HINT
	var works = town.farm.facilities
	var result = works._collect(town.bag,'ferment')
	if 'ferment' not in works.batches: town.autosave_due = true
	return result
