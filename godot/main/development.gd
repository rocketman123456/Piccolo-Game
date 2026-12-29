extends RefCounted

# Created once per session. Gameplay defaults must work without this object.
const SETTING = 'development/tools/enabled'
const Bag = preload('res://bag.gd')
const Daylight = preload('res://daylight.gd')
const EDITORS = {KEY_P:'人物造型',KEY_O:'动物造型'}
var editors = {}
var preview_index = -1

static func enabled() -> bool:
	return OS.is_debug_build() and ProjectSettings.get_setting(SETTING,false)


func menu(town):
	var options = {}
	if not town.wild and not town.street_visit:
		options = {
			'修复全部随身工具并补水':_repair.bind(town),
			'领取建材  ·  木材、石材、玻璃各 99':_materials.bind(town.bag),
			'领取物品  ·  按类别选择':_categories.bind(town),
			'领取资金  ·  ¥10000':_cash.bind(town.bag),
			'解锁鸟居和朱提灯图纸':_plans.bind(town.bag),
			'推进一周  ·  结算七天':_week.bind(town)
		}
	elif town.wild:
		options['推进一周  ·  结算七天'] = _week.bind(town)
	options['天气调试'] = town.climate.menu.bind(town)
	for code in EDITORS: options[EDITORS[code]] = dispatch.bind(town,code)
	options['光照 · 下一时刻'] = dispatch.bind(town,KEY_L)
	options['光照 · 上一时刻'] = dispatch.bind(town,KEY_K)
	options['光照 · 恢复游戏时间'] = dispatch.bind(town,KEY_0)
	town.menu('调试台  ·  '+('临时试玩' if town.street_visit else '独立调试存档'),options)

func _repair(town) -> String:
	var worn = town.bag.worn_tools()
	if not worn: return '随身工具均已满耐久'
	town.bag.repair_tools(worn)
	town.sounds.play('repair')
	return '已修复 %d 件随身工具' % worn.size()

func _materials(bag) -> String:
	return '已领取三种建材各 99' if bag.trade({},{Bag.WOOD:99,Bag.STONE:99,Bag.GLASS:99}) else '背包空间不足，未领取建材'

func _categories(town):
	var choices = {}
	for i in range(1,Bag.TYPES.size()): choices[Bag.TYPES[i]] = _items.bind(town,i)
	town.menu('调试台  ·  物品类别',choices)

func _items(town,category: int):
	var choices = {}
	for id in Bag.NAMES.size():
		if id >= Bag.BOARD and id <= Bag.LANTERN: continue
		if Bag.Chest.category(id) != category: continue
		var n = mini(10,Bag.Chest.limit(id))
		choices['%s ×%d' % [Bag.NAMES[id],n]] = _give.bind(town.bag,id,n)
	town.menu('调试台  ·  '+Bag.TYPES[category],choices)

func _give(bag,id: int,n: int) -> String:
	return '已领取%s ×%d' % [Bag.NAMES[id],n] if bag.give(id,n) else '背包空间不足'

func _cash(bag) -> String:
	bag.earn(10000,'调试台')
	return '已领取 ¥10000'

func _plans(bag) -> String:
	for plan in ['torii','lantern']:
		if plan not in bag.unlocked: bag.unlocked.append(plan)
	return '已解锁鸟居和朱提灯图纸'

func _week(town) -> String:
	town.advance(7*1440)
	return '已推进一周'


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
		_: return false
	if preview_index != previous:
		town.night_rain = false
		town.climate.invalidate()
		town.sounds.play('page')
	return true

func preview():
	return Daylight.keys[preview_index] if preview_index >= 0 else null
