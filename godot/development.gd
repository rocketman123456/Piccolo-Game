extends RefCounted

# Created once per session. Gameplay defaults must work without this object.
const SETTING = 'development/tools/enabled'
const Bag = preload('res://bag.gd')
const DESK = Vector2(.5,-3.1)
const BODY = AABB(Vector3(DESK.x-.45,0,DESK.y-.3),Vector3(.9,.75,.6))
const SCREEN = AABB(Vector3(DESK.x-.4,.75,DESK.y-.24),Vector3(.8,.46,.23))
const Daylight = preload('res://daylight.gd')
const EDITORS = {KEY_P:'人物造型',KEY_O:'动物造型'}
var buttons = {}
var editors = {}
var preview_index = -1

static func enabled() -> bool:
	return OS.is_debug_build() and ProjectSettings.get_setting(SETTING,false)

func install(town):
	for code in EDITORS:
		var button = Button.new()
		buttons[code] = button
		button.text = EDITORS[code]
		button.mouse_default_cursor_shape = Control.CURSOR_POINTING_HAND
		button.position = Vector2(731 if code == KEY_P else 550,24)
		button.size = town.pack_button.size
		button.focus_mode = Control.FOCUS_NONE
		button.add_theme_font_size_override('font_size',19)
		button.pressed.connect(town.key.bind(code))
		town.hud.add_child(button)

func draw(a):
	var x = DESK.x
	var z = DESK.y
	a.box(x,.36,z,.84,.72,.55,'34405c')
	a.box(x,.71,z,.9,.08,.6,'ef9753')
	a.box(x,.38,z+.28,.64,.35,.04,'526786')
	a.box(x,.5,z+.31,.42,.04,.03,'72f2da')
	a.box(x,.98,z-.125,.8,.46,.23,'435376')
	a.box(x,.98,z,.72,.38,.03,'12394c')
	a.sign_text('调试台',Vector3(x,.98,z+.022),.21)
	a.sign_text('调试台',Vector3(x,.98,z-.25),.21,PI)
	a.box(x,.765,z+.15,.54,.03,.16,'92dcd2')

func hit(origin: Vector3,ray: Vector3) -> bool:
	return BODY.intersects_ray(origin,ray) != null or SCREEN.intersects_ray(origin,ray) != null

func near(p: Vector2) -> bool:
	return p.distance_squared_to(DESK) <= 1.15*1.15

func blocked(p: Vector2,from: Vector2) -> bool:
	var offset = (p-DESK).abs()
	return offset.x < .6 and offset.y < .45 and p.distance_squared_to(DESK) <= from.distance_squared_to(DESK)

func menu(town):
	town.menu('北山调试台  ·  仅影响调试存档',{
		'修复全部随身工具并补水':_repair.bind(town),
		'领取建材  ·  木材、石材、玻璃各 99':_materials.bind(town.bag),
		'领取物品  ·  按类别选择':_categories.bind(town),
		'领取资金  ·  ¥10000':_cash.bind(town.bag),
		'解锁鸟居和朱提灯图纸':_plans.bind(town.bag),
		'推进一周  ·  结算七天':_week.bind(town)})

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

func commands(controls):
	for code in EDITORS: controls.add(code,EDITORS[code])
	controls.add(KEY_L,'调试 · 下一时刻')
	controls.add(KEY_K,'调试 · 上一时刻')
	if preview_index >= 0: controls.add(KEY_0,'恢复游戏光照')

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
	if preview_index != previous: town.sounds.play('page')
	return true

func preview():
	return Daylight.keys[preview_index] if preview_index >= 0 else null
