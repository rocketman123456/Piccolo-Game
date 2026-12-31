extends RefCounted

const OFFERINGS = [{'木板':6,'石材':6},{'小麦':3,'胡萝卜':2},{'玻璃':4,'蜂蜜':1}]
const ROOMS = [{'木板':6,'石材':4},{'木板':8,'石材':6,'玻璃':2},{'木板':10,'和纸':4},{'木板':15,'石砖':8,'玻璃':6}]

func status(w) -> String:
	var k = w.target()
	var line = '目标  %d, %d' % [k.x,k.z]
	if w.town.precinct.inside: line = '正殿　修缮 %d / 4' % w.town.precinct.stage
	elif w.build.upstairs(w): line += '　·　二楼'
	elif w.other: line += '　印 %d/4' % w.town.precinct.seals.size()
	else:
		var site = w.trials.at(w)
		if site: line += '　·　'+site
	return '体力 %d　饱食 %d　¥%d\n%s' % [w.energy,w.food,w.town.story.errands.cash,line]

func _aim(w,c) -> String:
	var k = w.target()
	if w.build.occupied(w,k) or w.build._focus(w)!=k: return ''
	for id in ['beasts','water','flora']:
		if id=='flora' and not w.flora.occupied(w,k):
			if not w.held or not w.available(k): continue
		var hint = w.get(id).quick_action(w,k,c)
		if hint:
			c.job = id
			return hint
	return ''

func resolve(w,c):
	var t = w.town
	var site = t.precinct.nearby()
	var item = t.cabin.nearby(w.player)
	var hint = site
	if w.build.upstairs(w):
		c.job = 'build'
		hint = w.build.prompt(w)
		if not hint: hint = '楼上建造'
	elif item and item.kind in [t.Cabin.DOOR,t.Cabin.LAMP,t.Cabin.LANTERN] and site in ['','正门','正殿']:
		c.job = 'house'
		hint = t.cabin.hint(w.player)
	elif site:
		c.job = 'site'
		if site == '供奉板': hint = t.shrine.hint()
	elif not t.precinct.inside:
		hint = w.build.lot(w).hint(w.player)
		if hint: c.job = 'mountain_house'
		elif w.build.residential(w.held):
			c.job = 'build'
			hint = w.build.prompt(w)
		else: hint = _aim(w,c)
	if not hint and not c.job and not t.precinct.inside:
		var order = ['village','market','build','mines','flora','water','beasts','forge']
		# Aim beats proximity when several actions are within arm's reach.
		for id in ['flora','water','mines']:
			if w.get(id).occupied(w,w.target()):
				order.erase(id)
				order.push_front(id)
				break
		for id in order:
			var system = w.get(id)
			if not system.has_method('prompt'): continue
			hint = system.prompt(w)
			if hint:
				c.job = id
				break
	if hint:
		c.add(KEY_F,hint,JOY_BUTTON_A)
		if not c.gamepad: c.shortcuts[KEY_F] = Bindings.pair(&'field_interact',&'interact',false)
		c.primary = c.hint(KEY_F)
	c.add(KEY_I,'背包',JOY_BUTTON_Y,&'inventory')
	c.add(KEY_B,'场地与建造' if w.trials.at(w) else '建造',JOY_BUTTON_X,&'build')
	c.exploration(t)

func _secondary(w):
	var c = w.town.controls
	var manage = Callable()
	if c.quick.is_valid():
		var k = w.target()
		if c.job=='flora' and k in w.flora.data.cells: manage = w.flora._cell_menu.bind(w,k)
		else: manage = w.get(c.job).menu.bind(w)
	var id = w.held
	var options = {}
	if id in w.forge.FOOD: options['食用 · '+w.forge._nutrition(id)] = w.forge.eat.bind(w,id)
	elif id in w.forge.CHARMS: options['使用 · '+id] = w.forge._use.bind(w,id)
	if options:
		if manage.is_valid(): options['更多现场操作'] = manage
		options['用途与登记'] = describe.bind(w,id)
		w.menu('手持 · '+id,options)
	elif manage.is_valid(): manage.call()
	elif id: describe(w,id)

func dispatch(w,code: int):
	var t = w.town
	match code:
		KEY_F,KEY_SPACE:
			if not t.controls.job: return
			t.minimap.stop()
			if t.controls.quick.is_valid():
				t.run_option(t.controls.quick)
				return
			match t.controls.job:
				'house': t.interaction()
				'mountain_house': t.use_mountain_house()
				'site': t.precinct.interact(t)
				_:
					var system = w.get(t.controls.job)
					if not system.has_method('interact') or not system.interact(w): system.menu(w)
					t.save_in = minf(t.save_in,5)
		KEY_B: w.trials.menu(w)
		KEY_1,KEY_2,KEY_3,KEY_4,KEY_5,KEY_6,KEY_7,KEY_8: t.hotbar.shortcut(w,code-KEY_1)
		KEY_C: w.forge.menu(w)
		KEY_I: inventory(w)
		KEY_J: t.calendar_menu()
		KEY_F5 when t.persistence: t.save_menu()
		KEY_UP:
			if w.held in w.forge.FOOD: t.run_option(w.forge.eat.bind(w,w.held))
			elif w.held in w.forge.CHARMS: t.run_option(w.forge._use.bind(w,w.held))
		KEY_DOWN: _secondary(w)
		KEY_ESCAPE: t.minimap.stop()
		KEY_LEFT,KEY_RIGHT: cycle(w,-1 if code == KEY_LEFT else 1)

const Bindings = preload('res://core/input/bindings.gd')
const Bag = preload('res://bag.gd')
const GROUPS = {'工具':Bag.HOE,'种苗':Bag.RADISH_SEED,'设施':Bag.HAMMER,'农产':Bag.CARROT,'食物':Bag.MEAL,'物料':Bag.WOOD}

func group(w,id: String) -> String:
	if id in Icons.tool_ids: return '工具'
	if id in w.flora.seed_crops or id.ends_with('种子') or id.ends_with('根株') or id in ['菌棒','竹笋']: return '种苗'
	if id in w.build.catalog or id in w.water.WORKS: return '设施'
	if id in w.flora.CROPS or w.beasts.PRODUCE.find_key(id)!=null or id in ['蜂蜜','百花蜜','苹果','梅子','柿子','栗子','鱼','稻束','稻谷']: return '农产'
	return '食物' if id in w.forge.FOOD else '物料'

const SLOT_COUNT = 8
var _tray: Array[String] = []

func _init():
	_tray.resize(SLOT_COUNT)

# Reuse the same eight slots for drawing and input, without snapshotting the whole bag.
func tray(w) -> Array[String]:
	var pinned = w.build.data.get('shortcuts')
	var next = 0
	var last = -1
	for i in SLOT_COUNT:
		_tray[i] = pinned.get(i+1,'') if pinned else ''
	for id in w.items:
		while next < SLOT_COUNT and _tray[next]: next += 1
		if next == SLOT_COUNT: break
		if pinned and pinned.find_key(id) != null: continue
		_tray[next] = id
		last = next
		next += 1
	if last >= 0 and w.held and not _tray.has(w.held): _tray[last] = w.held
	return _tray

func _assign(w,n,id,slot = -1) -> String:
	if slot>=0 and id in Icons.tool_ids: w.selected_tools[id] = slot
	var slots = w.build.data.get_or_add('shortcuts',{})
	if id: slots[n] = id
	else: slots.erase(n)
	w.town.controls_dirty = true
	w.town.save_in = minf(w.town.save_in,5)
	return '快捷栏 %d · %s'%[n,id if id else '已恢复自动填充']

func _slots(w,id,slot = -1):
	var options = {}
	var pinned = w.build.data.get('shortcuts',{})
	var names = tray(w)
	for n in range(1,SLOT_COUNT+1):
		var label = '%d　·　%s　%s'%[n,pinned.get(n,'自动　'+names[n-1]),Bindings.slot_label(n-1)]
		options[label] = _assign.bind(w,n,id,slot)
	w.menu('登记 '+id if id else '清除快捷键',options,_slots.bind(w,id,slot))

func _category(w,kind=''):
	var options = {}
	if not kind:
		for name in GROUPS: options[name] = _category.bind(w,name)
		options['清除快捷键'] = _slots.bind(w,'')
	else:
		var cards = {}
		_fill(w,options,cards,kind)
		w.town.commands.show_inventory(cards)
	w.menu(kind+' · 选择物品查看用途' if kind else '分类与快捷栏 · 未登记时自动填充',options,_category.bind(w,kind))

func describe(w,id,slot = -1):
	if not w.count(id): return
	if slot<0: slot = w.selected(id)
	var options = {'手持 '+id:equip.bind(w,id,slot),'登记快捷键':_slots.bind(w,id,slot),'获取来源与配方':w.forge._product.bind(w,id,null)}
	if id in w.forge.FOOD: options['食用 · '+w.forge._nutrition(id)] = w.forge.eat.bind(w,id)
	elif id in w.forge.CHARMS: options['使用 · '+id] = w.forge._use.bind(w,id)
	if w.town.precinct.active and not w.town.precinct.inside:
		if w.build.residential(id): options['住宅平面图'] = w.town.open_floor_plan.bind(id)
		elif id in w.build.catalog:
			if w.build.MountainLot.part_kind(id)>=0: options['住宅平面图'] = w.town.open_floor_plan.bind(id)
			options['直接放置'] = w.build.place.bind(w,w.build.active_key(w,w.target()),id)
		if not w.build.upstairs(w):
			if group(w,id)=='种苗': options['播种 · 农事菜单'] = w.flora.menu.bind(w)
			if id in w.water.WORKS: options['铺设 · 水工菜单'] = w.water.menu.bind(w)
	w.forge.uses(w,id,options)
	w.menu(_detail(w,id,slot) if id in Icons.tool_ids else id+' · '+_detail(w,id,slot),options,describe.bind(w,id,slot))

const Icons = preload('res://item_icons.gd')
const OBJECT_ICONS = {
	'木板':Bag.PLANK,'石材':Bag.STONE,'木地板':Bag.BOARD,'石地板':Bag.STONE_PANEL,'榻榻米':Bag.WOOD_PANEL,
	'木墙':Bag.WALL,'石墙':Bag.STONE_PANEL,'白灰墙':Bag.WALL,'格子窗':Bag.WINDOW,'障子窗':Bag.WINDOW,
	'拉门':Bag.DOOR,'木门':Bag.DOOR,'栅栏门':Bag.DOOR,'显像管电视':Bag.TV,'双门冰箱':Bag.FRIDGE,
	'木箱':Bag.CABINET,'箪笥':Bag.CABINET,'书架':Bag.BOOKCASE,'木椅':Bag.CHAIR,'矮桌':Bag.TABLE,'被炉':Bag.TABLE,
	'被褥':Bag.BED,'燃气灶':Bag.STOVE,'石灯笼':Bag.LANTERN,'长椅':Bag.BENCH,'庭石':Bag.STONE,'屏风':Bag.SCREEN,
	'座垫':Bag.SOFA,'花瓶':Bag.PLANT,'桧木浴桶':Bag.SINK,'草坪':Bag.PLANTER,'简易工作台':Bag.DESK}

func icon_for(w,id) -> int:
	if id in Icons.tool_ids: return Icons.tool_ids[id]
	if id in w.build.LIGHTS: return Bag.LANTERN if id=='石灯笼' else Bag.LAMP
	if id in w.build.piece_tab and id not in OBJECT_ICONS:
		match w.build.piece_tab[id]:
			'楼梯': return Bag.STAIRS
			'墙柱': return Icons.POST
			'屋顶': return Bag.ROOF
			'庭院': return Bag.FENCE
			'地板': return Bag.BOARD
	if id in OBJECT_ICONS: return OBJECT_ICONS[id]
	var icon = Bag.NAMES.find(id)
	return GROUPS[group(w,id)] if icon<0 else icon

func _detail(w,id,slot):
	if id in Icons.tool_ids:
		var name = w.tool_name(id,slot)
		if id in w.forge.tools: name += ' · 耐久 %d / %d'%[w.uses(id,slot),w.TOOL_USES]
		if id in w.instances and w.instances[id][slot].quality: name += ' · '+Bag.QUALITY[w.instances[id][slot].quality]
		return name
	var detail = '普通 %d　优良 %d　特级 %d'%w.flora.grades(w,id)
	if id in w.forge.FOOD: detail += '\n'+w.forge._nutrition(id)
	return detail

func _card(w,id,action,slot = 0):
	var tool = id in Icons.tool_ids
	return {id=id,count=1 if tool else w.count(id),icon=icon_for(w,id),group=group(w,id),held=id==w.held and slot==w.selected(id),detail=_detail(w,id,slot),action=action,name=w.tool_name(id,slot) if tool else id}

func _fill(w,choices,cards,kind = ''):
	for id in w.items:
		if kind and group(w,id)!=kind: continue
		var tool = id in Icons.tool_ids
		var slots = w.count(id) if tool else 1
		for slot in slots:
			var card = _card(w,id,'查看用途' if kind else '手持',slot)
			var label = card.detail if tool else '%s ×%d'%[id,card.count]
			if not kind: label = card.group+'　'+('手持　' if card.held else '')+label
			choices[label] = describe.bind(w,id,slot) if kind else equip.bind(w,id,slot)
			cards[label] = card

func inventory(w):
	var choices = {'收起手中物品':equip.bind(w,''),'分类与快捷栏 · 来源、用途、品质':_category.bind(w)}
	var cards = {}
	_fill(w,choices,cards)
	for id in w.items:
		if id not in w.forge.FOOD: continue
		var label = '食用　'+id+'　·　'+w.forge._nutrition(id)
		choices[label] = w.forge.eat.bind(w,id)
		cards[label] = _card(w,id,'食用')
	for id in w.effects:
		if w.active(id): choices['生效中　%s　·　剩余 %d 分钟' % [id,ceili(w.effects[id]-w.minutes)]] = _effect.bind(w,id)
	w.town.commands.show_inventory(cards)
	w.menu('随身物品　·　选择手持物　/　工具按需自动使用',choices,inventory.bind(w))

func _effect(w,id) -> String:
	return w.forge.EFFECTS[id]

func equip(w,id: String,slot = -1):
	if id and not w.count(id):
		w.say(id+' · 已用完')
		return
	if slot>0: w.selected_tools[id] = slot
	elif slot==0: w.selected_tools.erase(id)
	w.held = id
	w.town.controls_dirty = true
	w.town.save_in = minf(w.town.save_in,5)
	w.say('手持 · '+id if id else '已收起')
	if w.build.residential(id):
		if w.town.mystery: w.town.notebook.housing()
		elif w.town.precinct.active: w.town.open_floor_plan()

func cycle(w,step: int):
	var ids = w.items.keys()
	ids.push_front('')
	equip(w,ids[posmod(ids.find(w.held)+step,ids.size())])
	w.town.controls_dirty = true

const SANCTUARY = {'御神木':2,'注连绳':1,'石砖':4}

func summit(w):
	if w.sanctuary:
		w.effect('护佑',360)
		w.say('奥社祈愿 · 六小时内免受里界侵蚀')
	else:
		w.menu('山顶奥社　·　修缮后可在两界祈愿',{'重立神龛　'+w.text(SANCTUARY):_rebuild.bind(w)})

func _rebuild(w) -> String:
	if not w.exchange(SANCTUARY,{'灵木种子':1}): return '材料不足'
	w.sanctuary = true
	w.dirty()
	return '奥社重立 · 镜边落下一枚灵木种子'

func offerings(w):
	var shrine = w.town.shrine
	var options = {}
	if shrine.stage < OFFERINGS.size():
		options[shrine.STEPS[shrine.stage]+'　'+w.text(OFFERINGS[shrine.stage])] = _offer.bind(w)
	else: options['祈愿 · 每日肥料一份'] = _bless.bind(w)
	w.menu('供奉板　·　修复 %d / 3' % shrine.stage,options,offerings.bind(w))

func _offer(w) -> String:
	var t = w.town
	var s = t.shrine
	if not w.pay(OFFERINGS[s.stage]): return '供品不足'
	s.stage += 1
	t.cabin.altar.finish = s.stage+1
	t.cabin.touch_piece(t.cabin.altar)
	t.refresh_house()
	return s.MESSAGES[s.stage-1]

func _bless(w) -> String:
	var shrine = w.town.shrine
	if shrine.last_gift == w.days: return '今天已经祈愿过了'
	shrine.last_gift = w.days
	w.give('肥料')
	return '获得肥料 × 1'

func room(w,site: String):
	var p = w.town.precinct
	var i = p.ROOMS.find(site)
	if i > p.stage:
		w.say('请先修缮'+p.ROOMS[p.stage])
	elif i == p.stage:
		w.menu(site+'　·　'+p.SERVICES[i],{'修缮　'+w.text(ROOMS[i]):_restore.bind(w,i)})
	elif i == 0:
		w.menu(site,{'每日整修随身工具':_repair.bind(w)})
	elif i == 1: w.forge.menu(w)
	elif i == 2:
		var options = {}
		for crop in w.flora.CROPS:
			options[crop+' × 1　换种子 × 2'] = _seed.bind(w,crop)
		w.menu('藏书阁　·　留种',options)
	elif p.seals.size()<4: w.say('山顶御神镜通往里世界 · 四方寻印 %d / 4' % p.seals.size())
	else: w.menu(site,{'四印神乐 · 每日蜂蜜一份':_dance.bind(w)})

func _restore(w,i: int) -> String:
	var p = w.town.precinct
	if not w.has(ROOMS[i]): return '材料不足'
	var error = p.building.restore_service(i,{})
	if error: return error
	w.pay(ROOMS[i])
	p.stage += 1
	w.town.refresh_house()
	return p.ROOMS[i]+'修缮完成 · '+p.SERVICES[i]

func _repair(w) -> String:
	var p = w.town.precinct
	if p.last_repair == w.days: return '今日已整修过工具'
	var worn = w.worn_tools()
	if not worn: return '没有需要整修的工具'
	w.repair_tools(worn)
	p.last_repair = w.days
	return '已整修 %d 件工具' % worn.size()

func _seed(w,crop: String) -> String:
	if not w.exchange({crop:1},{crop+'种子':2}): return '缺少'+crop
	return '获得'+crop+'种子 × 2'

func _dance(w) -> String:
	var p = w.town.precinct
	if p.last_dance == w.days: return '今日已献舞'
	p.last_dance = w.days
	w.give('蜂蜜')
	return '风铃应和，月光照亮四印 · 获得蜂蜜 × 1'
