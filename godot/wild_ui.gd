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
	return '体力 %d　饱食 %d　¥%d\n%s\n%s' % [w.energy,w.food,w.town.story.errands.cash,'手持 '+w.held if w.held else '空手　·　工具自动选用',line]

func resolve(w,c):
	var t = w.town
	var site = t.precinct.nearby()
	var item = t.cabin.nearby(w.player)
	var hint = site
	if w.build.upstairs(w) or w.build.editor.mode:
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
	c.add(KEY_F,hint if hint else '查看周围',JOY_BUTTON_A)
	c.add(KEY_I,'背包',JOY_BUTTON_Y,&'inventory')
	c.add(KEY_B,'场地与建造' if w.trials.at(w) else '建造',JOY_BUTTON_X,&'build')
	c.primary = c.hint(KEY_F)
	c.exploration(t)

func dispatch(w,code: int):
	var t = w.town
	match code:
		KEY_F,KEY_SPACE:
			t.minimap.stop()
			match t.controls.job:
				'house': t.interaction()
				'site': t.precinct.interact(t)
				'': t.notebook.open()
				_:
					var system = w.get(t.controls.job)
					if not system.has_method('interact') or not system.interact(w): system.menu(w)
					t.save_in = minf(t.save_in,5)
		KEY_B: w.trials.menu(w)
		KEY_1,KEY_2,KEY_3,KEY_4,KEY_5,KEY_6,KEY_7,KEY_8: shortcut(w,code-KEY_1+1)
		KEY_C: w.forge.menu(w)
		KEY_I: inventory(w)
		KEY_J: t.calendar_menu()
		KEY_F5 when t.persistence: t.save_menu()
		KEY_ESCAPE: t.minimap.stop()
		KEY_LEFT,KEY_RIGHT: cycle(w,-1 if code == KEY_LEFT else 1)

const Icons = preload('res://item_icons.gd')
const Bag = preload('res://bag.gd')
const GROUPS = {'工具':Bag.HOE,'种苗':Bag.RADISH_SEED,'设施':Bag.HAMMER,'农产':Bag.CARROT,'食物':Bag.MEAL,'物料':Bag.WOOD}

func group(w,id: String) -> String:
	if id in w.forge.tools or id in ['奶桶','剪毛剪','水壶','水桶','渔网']: return '工具'
	if id.ends_with('种子') or id.ends_with('秧') or id=='菌棒': return '种苗'
	if id in w.build.catalog or id in w.water.WORKS: return '设施'
	if id in w.flora.CROPS or w.beasts.PRODUCE.find_key(id)!=null or id in ['蜂蜜','百花蜜','苹果','梅子','柿子','栗子','鱼','稻束','稻谷']: return '农产'
	return '食物' if id in w.forge.FOOD else '物料'

func shortcut(w,n: int):
	var id = w.build.data.get('shortcuts',{}).get(n,'')
	if not id: w.say('请在背包的「分类与快捷栏」中登记物品')
	elif not w.count(id): w.say(id+' · 已用完')
	else: equip(w,id)

func _assign(w,n,id) -> String:
	var slots = w.build.data.get_or_add('shortcuts',{})
	if id: slots[n] = id
	else: slots.erase(n)
	w.town.controls_dirty = true
	w.town.save_in = minf(w.town.save_in,5)
	return '快捷键 %d · %s'%[n,id if id else '已清空']

func _slots(w,id):
	var options = {}
	for n in range(1,9):
		var label = '%d　·　%s'%[n,w.build.data.get('shortcuts',{}).get(n,'空位')]
		options[label] = _assign.bind(w,n,id)
	w.menu('登记 '+id if id else '清除快捷键',options,_slots.bind(w,id))

func _category(w,kind=''):
	var options = {}
	if not kind:
		for name in GROUPS: options[name] = _category.bind(w,name)
		options['清除快捷键'] = _slots.bind(w,'')
	else:
		for id in w.items:
			if group(w,id)==kind: options[id+' ×'+str(w.count(id))] = describe.bind(w,id)
	w.menu(kind+' · 选择物品查看用途' if kind else '分类与快捷栏 · 北山按 1–8 切换',options,_category.bind(w,kind))

func describe(w,id):
	var grades = w.flora.grades(w,id)
	var options = {'手持 '+id:equip.bind(w,id),'登记快捷键':_slots.bind(w,id),'获取来源与配方':w.forge._product.bind(w,id,null)}
	if id in w.forge.FOOD: options['食用 · '+w.forge._nutrition(id)] = w.forge.eat.bind(w,id)
	if w.town.precinct.active and not w.town.precinct.inside:
		if id in w.build.catalog: options['放置 · 建造菜单'] = w.build.menu.bind(w)
	if w.town.precinct.active and not w.town.precinct.inside and not w.build.upstairs(w):
		if group(w,id)=='种苗': options['播种 · 农事菜单'] = w.flora.menu.bind(w)
		if id in w.water.WORKS: options['铺设 · 水工菜单'] = w.water.menu.bind(w)
	for r in w.forge.recipes:
		if id in r[2]: options['用途 · %s ×%d → %s · %s'%[id,r[2][id],r[0],r[3] if r[3] else '手作']] = w.forge._detail.bind(w,r,null)
	w.menu(id+' · 普通 %d　优良 %d　特级 %d'%grades,options,describe.bind(w,id))

const TOOL_ICONS = {'斧':Bag.AXE,'镐':Bag.PICK,'锄':Bag.HOE,'铲':Bag.HOE,'镰刀':Bag.BASKET,'钓竿':Bag.BASKET}
const OBJECT_ICONS = {'水壶':Bag.CAN,'木板':Bag.PLANK,'石材':Bag.STONE,'木墙':Bag.WALL,'室内梯':Bag.STAIRS,'显像管电视':Bag.TV,'双门冰箱':Bag.FRIDGE,'木箱':Bag.CABINET,'木栅栏':Bag.FENCE,'被褥':Bag.BED,'燃气灶':Bag.STOVE,'石灯笼':Bag.LANTERN}

func icon_for(w,id) -> int:
	if id in w.forge.tools: return TOOL_ICONS[id.substr(1)]
	if id in OBJECT_ICONS: return OBJECT_ICONS[id]
	var icon = Bag.NAMES.find(id)
	return GROUPS[group(w,id)] if icon<0 else icon

func inventory(w):
	var choices = {'收起手中物品':equip.bind(w,''),'分类与快捷栏 · 来源、用途、品质':_category.bind(w)}
	var offset = choices.size()
	for id in w.items:
		var label = '%s　%s%s　× %d' % [group(w,id),'手持　' if id == w.held else '',id,w.items[id]]
		var grade = w.flora.grade(w,id)
		if grade: label += '　含'+['普通','优良','特级'][grade]
		if id in w.durability: label += '　耐久 %d / 60' % w.durability[id]
		choices[label] = equip.bind(w,id)
	for id in w.items:
		if id in w.forge.FOOD: choices['食用　'+id+'　·　'+w.forge._nutrition(id)] = w.forge.eat.bind(w,id)
	for id in w.effects:
		if w.active(id): choices['生效中　%s　·　剩余 %d 分钟' % [id,ceili(w.effects[id]-w.minutes)]] = _effect.bind(w,id)
	w.menu('随身物品　·　选择手持物　/　工具按需自动使用',choices,inventory.bind(w))
	for id in w.items:
		var icon = icon_for(w,id)
		if icon not in Icons.textures: Icons.textures[icon] = ImageTexture.create_from_image(Icons.paint(icon))
		w.town.commands.list.get_child(offset).icon = Icons.textures[icon]
		offset += 1

func _effect(w,id) -> String:
	return w.forge.EFFECTS[id]

func equip(w,id: String):
	if id and not w.count(id):
		w.say(id+' · 已用完')
		return
	w.held = id
	w.town.controls_dirty = true
	w.town.save_in = minf(w.town.save_in,5)
	w.say('手持 · '+id if id else '已收起')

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
	if not w.pay(SANCTUARY): return '材料不足'
	w.sanctuary = true
	w.give('灵木种子')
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
	var n = 0
	for id in w.durability:
		if w.count(id) and w.durability[id]<60:
			w.durability[id] = 60
			n += 1
	if not n: return '没有需要整修的工具'
	p.last_repair = w.days
	return '已整修 %d 件工具' % n

func _seed(w,crop: String) -> String:
	if not w.take(crop): return '缺少'+crop
	w.give(crop+'种子',2)
	return '获得'+crop+'种子 × 2'

func _dance(w) -> String:
	var p = w.town.precinct
	if p.last_dance == w.days: return '今日已献舞'
	p.last_dance = w.days
	w.give('蜂蜜')
	return '风铃应和，月光照亮四印 · 获得蜂蜜 × 1'
