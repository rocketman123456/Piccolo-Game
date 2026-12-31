extends RefCounted

# Created once per session. Gameplay defaults must work without this object.
const SETTING = 'development/tools/enabled'
const Bag = preload('res://bag.gd')
const Supplies = preload('res://supplies.gd')
const Daylight = preload('res://daylight.gd')
const RAW = '原材料'
const MADE = '加工制作品'
const OTHER = '其他物品'
const EDITORS = {KEY_P:'人物造型',KEY_O:'动物造型'}
var editors = {}
var preview_index = -1

static func enabled() -> bool:
	return ProjectSettings.get_setting(SETTING,false)


func menu(town):
	var grants = {'修理工作台 · 随身工具与补水':_bench.bind(town)}
	if not town.wild:
		grants['领取建材  ·  木石玻璃各 99'] = _materials.bind(town.bag)
	grants['领取物品  ·  按来源和类别'] = _origins.bind(town)
	if not town.wild:
		grants['领取资金  ·  ¥10000'] = _cash.bind(town.bag)
		grants['解锁鸟居和朱提灯图纸'] = _plans.bind(town.bag)
	var world = {'天气调试':town.climate.menu.bind(town),
		'光照 · 下一时刻':_light.bind(town,KEY_L),
		'光照 · 上一时刻':_light.bind(town,KEY_K),
		'光照 · 恢复游戏时间':_light.bind(town,KEY_0),
		'推进一周  ·  结算七天':_confirm_week.bind(town)}
	var looks = {}
	for code in EDITORS: looks[EDITORS[code]] = dispatch.bind(town,code)
	var sections = {'物品与补给':grants,'时间与天气':world,'造型编辑':looks}
	var options = {}
	for group in sections.values(): options.merge(group)
	town.commands.sections = sections
	town.menu('调试台  ·  独立调试存档',options,menu.bind(town))

func _light(town,code) -> String:
	dispatch(town,code)
	var sky = preview()
	if not sky: return '光照已恢复游戏时间'
	return '预览 %02d:%02d　%s　·　游戏时间不变'%[sky.minute/60,sky.minute%60,sky.name]

func _bench(town):
	var w = town.wild
	var field = w.worn_tools() if w else []
	var carried = town.bag.worn_tools()
	var count = field.size()+carried.size()
	var options = {'全部修复 · %d 件'%count:_repair.bind(town,field,carried)}
	if w: options['补充清水 ×8 · 持有 %d'%w.count('清水')] = _give_field.bind(w,'清水',8)
	for tool in field:
		options['修理 %s · 耐久 %d/%d'%[w.tool_name(tool.id,tool.slot),w.uses(tool.id,tool.slot),w.TOOL_USES]] = _repair.bind(town,[tool],[])
	for tool in carried:
		var slot = town.bag.carried.index_of(tool)+1
		var action = '补水' if tool.id == Bag.CAN else '修理'
		var label = '%s %s · 第%d格 · %d/%d'%[action,Bag.NAMES[tool.id],slot,tool.durability,Bag.USES]
		options[label] = _repair.bind(town,[],[tool])
	town.menu('调试修理工作台 · 免费 · '+('待修 %d 件'%count if count else '无需修理'),options,_bench.bind(town))

func _repair(town,field: Array,carried: Array) -> String:
	if not field and not carried: return '随身工具均已满耐久'
	if field: town.wild.repair_tools(field)
	if carried: town.bag.repair_tools(carried)
	town.sounds.play('repair')
	return '已修复 %d 件随身工具' % (field.size()+carried.size())

func _materials(bag) -> String:
	return '已领取三种建材各 99' if bag.trade({},{Bag.WOOD:99,Bag.STONE:99,Bag.GLASS:99}) else '背包空间不足，未领取建材'

func _origins(town):
	var groups = {RAW:[],MADE:[],OTHER:[]}
	if town.wild: _field_origins(town.wild,groups)
	else: _town_origins(town,groups)
	var options = {}
	for origin in groups:
		if groups[origin]: options[origin] = _categories.bind(town,origin,groups[origin])
	town.menu('调试台 · 领取物品',options)

func _town_origins(town,groups):
	var inputs = {}
	var outputs = {}
	var crafting = town.life.crafting
	for book in [crafting.PARTS,crafting.GEAR,crafting.FARM]:
		for recipe in book:
			inputs.merge(recipe[1])
			outputs[recipe[2]] = true
	var kitchen = town.life.kitchen
	for book in [kitchen.HAND,kitchen.STOVE,kitchen.SHRINE]:
		for recipe in book:
			inputs.merge(recipe[0])
			outputs.merge(recipe[1])
	for recipe in town.farm.facilities.RECIPES:
		inputs.merge(recipe[0])
		outputs[recipe[1]] = true
	for id in Bag.NAMES.size():
		if not town.bag.carried.accepts(id): continue
		# Collectible supplies stay raw even when a recycling recipe returns them.
		if id in Supplies.DROPS: groups[RAW].append(id)
		elif id in outputs: groups[MADE].append(id)
		elif id in inputs: groups[RAW].append(id)
		else: groups[OTHER].append(id)

func _field_origins(w,groups):
	var inputs = w.forge.consumers
	# Include undiscovered items, not just the player's current recipe book.
	var ids = {}
	for source in [w.forge.sources,inputs,w.forge.FOOD,w.forge.CHARMS,w.build.catalog,w.water.WORKS,
		w.market.rates,w.market.GIFTS,w.beasts.BUG_SEASONS,w.beasts.PRODUCE.values(),w.known,
		['树叶','灵木','羽毛','粪肥','百花蜜','月露','面包','稻草','稻束','灵稻束','御守']]:
		for id in source: ids[id] = true
	for stock in w.market.STOCK: ids.merge(stock)
	for kit in w.trials.KITS.values(): ids.merge(kit)
	for section in w.market.ESTATE.ROWS:
		for stall in section:
			if stall.kind!=3: ids[stall.item] = true
			if stall.kind==2: ids[stall.cost] = true
	for tree in w.flora.WOODLAND.entries:
		ids[tree.seed] = true
		ids[tree.product] = true
	for id in w.flora.UNDER:
		if id!='野谷穗': ids[id] = true
		ids[id+'根株'] = true
	for id in w.flora.CROPS:
		ids[id] = true
		ids[id+'种子'] = true
	for id in w.water.FISH: ids['活鱼桶·'+id] = true
	for id in ids:
		if id in w.forge.sources: groups[MADE].append(id)
		elif id in inputs: groups[RAW].append(id)
		else: groups[OTHER].append(id)

func _categories(town,origin,ids):
	var w = town.wild
	var categories = {}
	for kind in (w.ui.GROUPS if w else Bag.TYPES): categories[kind] = []
	for id in ids:
		var kind = w.ui.group(w,id) if w else Bag.TYPES[Bag.Chest.category(id)]
		categories[kind].append(id)
	var options = {}
	for kind in categories:
		var items = categories[kind]
		if items: options['%s · %d 种'%[kind,items.size()]] = _items.bind(town,origin+' · '+kind,items)
	town.menu('领取物品 · '+origin,options)

func _items(town,title,ids):
	var options = {}
	var w = town.wild
	for id in ids:
		if w: options['%s　持有 %d'%[id,w.count(id)]] = _quantity.bind(w,id)
		else:
			var n = mini(10,Bag.Chest.limit(id))
			options['%s ×%d' % [Bag.NAMES[id],n]] = _give.bind(town.bag,id,n)
	town.menu(title,options,_items.bind(town,title,ids))

func _quantity(w,id):
	var options = {}
	for n in [1,10,99]: options['领取 ×%d'%n] = _give_field.bind(w,id,n)
	w.menu('%s · 持有 %d'%[id,w.count(id)],options,_quantity.bind(w,id))

func _give_field(w,id,n) -> String:
	w.give(id,n)
	return '已领取 %s ×%d · 背包共 %d'%[id,n,w.count(id)]

func _give(bag,id: int,n: int) -> String:
	return '已领取%s ×%d' % [Bag.NAMES[id],n] if bag.give(id,n) else '背包空间不足'

func _cash(bag) -> String:
	bag.earn(10000,'调试台')
	return '已领取 ¥10000'

func _plans(bag) -> String:
	for plan in ['torii','lantern']:
		if plan not in bag.unlocked: bag.unlocked.append(plan)
	return '已解锁鸟居和朱提灯图纸'

func _confirm_week(town):
	town.menu('推进一周？　·　将结算七天，无法撤销',{
		'取消，保留当前时间':Callable(),
		'确认推进七天':_week.bind(town)})

func _week(town):
	town.advance(7*1440)
	menu(town)
	town.commands.feedback.text = '已推进一周　·　七天结算完成'


func dispatch(town,code: int) -> bool:
	var previous = preview_index
	match code:
		KEY_0: preview_index = -1
		KEY_L: preview_index = (preview_index+1)%Daylight.keys.size()
		KEY_K: preview_index = posmod(maxi(preview_index,0)-1,Daylight.keys.size())
		KEY_P,KEY_O:
			var animal = code == KEY_O
			if not editors.has(code):
				var editor = preload('res://dresser.gd').new(animal)
				editor.sounds = town.sounds
				town.hud.add_child(editor)
				editor.applied.connect(town.change_animals if animal else town.change_looks)
				editors[code] = editor
			town.dresser = editors[code]
			town.dresser.gamepad = town.pad.active
			town.dresser.open(town.animals if animal else town.recipes)
			town.commands.suspend()
			if town.commands.suspended: town.dresser.hidden.connect(town.commands.resume,CONNECT_ONE_SHOT)
		_: return false
	if preview_index != previous:
		town.night_rain = false
		town.climate.invalidate()
		town.sounds.play('page')
	return true

func preview():
	return Daylight.keys[preview_index] if preview_index >= 0 else null
