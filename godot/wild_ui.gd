extends RefCounted

const Bindings = preload('res://core/input/bindings.gd')

const OFFERINGS = [{'木板':6,'石材':6},{'小麦':3,'胡萝卜':2},{'玻璃':4,'蜂蜜':1}]
const ROOMS = [{'木板':6,'石材':4},{'木板':8,'石材':6,'玻璃':2},{'木板':10,'和纸':4},{'木板':15,'石砖':8,'玻璃':6}]

func status(w) -> String:
	var k = w.target()
	var line = '目标  %d, %d' % [k.x,k.z]
	if w.town.precinct.inside: line = '正殿　修缮 %d / 4' % w.town.precinct.stage
	elif w.other: line += '　印 %d/4' % w.town.precinct.seals.size()
	return '体力 %d　饱食 %d　¥%d\n%s\n%s' % [w.energy,w.food,w.town.story.errands.cash,'手持 '+w.held if w.held else '空手　·　工具自动选用',line]

func resolve(w,c):
	var t = w.town
	var site = t.precinct.nearby()
	var item = t.cabin.nearby(w.player)
	var hint = site
	if item and item.kind in [t.Cabin.DOOR,t.Cabin.LAMP,t.Cabin.LANTERN] and site in ['','正门','正殿']:
		c.job = 'house'
		hint = t.cabin.hint(w.player)
	elif site:
		c.job = 'site'
		if site == '供奉板': hint = t.shrine.hint()
	elif not t.precinct.inside:
		var order = ['build','mines','flora','water','beasts','forge']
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
	c.add(KEY_B,'建造',JOY_BUTTON_X,&'build')
	c.add(KEY_M,'路引',JOY_BUTTON_LEFT_STICK,&'map')
	if not t.precinct.other: c.add(KEY_TAB,'全局大地图',JOY_BUTTON_BACK)
	c.primary = c.hint(KEY_F)
	c.support = '' if c.gamepad else c.binding(&'craft')+' 制作　'
	c.support += c.hint(KEY_B)+'　'+c.hint(KEY_I)+'　'+c.hint(KEY_M)
	c.basics = Bindings.movement(c.gamepad)+' 移动　'
	if not c.gamepad: c.basics += c.binding(&'run')+' 跑　'+Bindings.pair(&'rotate_left',&'rotate_right',false)+' 转镜头　'
	c.basics += c.binding(&'notebook')+' 手帐'
	if not t.precinct.other: c.basics += '　'+(c.binding(&'switch_area')+' ' if c.gamepad else '')+'全图'

func dispatch(w,code: int):
	var t = w.town
	match code:
		KEY_F,KEY_SPACE:
			t.minimap.stop()
			match t.controls.job:
				'house': t.interaction()
				'site': t.precinct.interact(t)
				'': directory(w)
				_:
					var system = w.get(t.controls.job)
					if not system.has_method('interact') or not system.interact(w): system.menu(w)
					t.save_in = minf(t.save_in,5)
		KEY_V: directory(w)
		KEY_M: t.precinct.travel(t)
		KEY_B: w.build.menu(w)
		KEY_C: w.forge.menu(w)
		KEY_I: inventory(w)
		KEY_J: t.calendar_menu()
		KEY_F5 when t.persistence: t.save_menu()
		KEY_ESCAPE: t.minimap.stop()
		KEY_LEFT,KEY_RIGHT: cycle(w,-1 if code == KEY_LEFT else 1)

func directory(w):
	var t = w.town
	var choices = {}
	if not w.other: choices['全局大地图　·　切换地区'] = t.travel.open
	choices.merge({
		'拾取、采矿与挖掘':w.mines.menu.bind(w),'树木、野草与农田':w.flora.menu.bind(w),
		'动物、牧场与昆虫':w.beasts.menu.bind(w),'水系、灌溉与捕鱼':w.water.menu.bind(w),
		'制作、加工与料理　 '+t.controls.binding(&'craft'):w.forge.menu.bind(w),'建造与蓝图　 '+t.controls.binding(&'build'):w.build.menu.bind(w),
		'随身物品　 '+t.controls.binding(&'inventory'):inventory.bind(w),'神社地图与路引　 '+t.controls.binding(&'map'):t.precinct.travel.bind(t),
		'街坊委托、祭典与商店价目':w.market.board.bind(w),'调查手册　·　失约':t.story.notebook.bind(t),
		'日历、等待与睡眠　 '+t.controls.binding(&'calendar'):t.calendar_menu,
		'开启配乐' if t.music.muted else '关闭配乐':t.key.bind(KEY_F3),
		'画质设置':t.quality_menu})
	if t.street_visit:
		choices['恢复实际天气' if t.night_rain else '预览雨夜'] = t.toggle_night_rain
		choices['返回春日手帐'] = t._switch_scene.bind('res://town.tscn')
	else: choices['保存与读取　 '+t.controls.binding(&'save_menu')] = t.save_menu
	w.menu('北山手帐　·　'+('里世界' if w.other else '表世界')+('　·　试玩不存档' if t.street_visit else ''),choices,directory.bind(w))

func street_directory(w):
	var t = w.town
	var choices = {'全局大地图　·　切换地区':t.travel.open}
	var shop = w.market.shop_name(w)
	if shop: choices[shop+'　·　交易'] = w.market.shop.bind(w)
	choices.merge({'街坊委托、祭典与商店价目':w.market.board.bind(w),'调查手册　·　失约':t.story.notebook.bind(t),
		'街区地图　·　步行导航':t.atlas.open,'随身物品　·　手持与进食':inventory.bind(w),
		'收起日历' if t.story.calendar else '奈绪日历':t.key.bind(KEY_J),'等待下一时段':t.key.bind(KEY_T),
		'开启配乐' if t.music.muted else '关闭配乐':t.key.bind(KEY_F3),
		'返回北山　·　南麓山门':t.travel.go.bind(0),'保存与读取':t.save_menu,
		'画质设置':t.quality_menu})
	w.menu('街区手帐　·　体力 %d　饱食 %d　¥%d' % [w.energy,w.food,t.story.errands.cash],choices,street_directory.bind(w))

func inventory(w):
	var choices = {'收起手中物品':equip.bind(w,'')}
	for id in w.items:
		var label = '%s%s　× %d' % ['手持　' if id == w.held else '',id,w.items[id]]
		if id in w.durability: label += '　耐久 %d / 60' % w.durability[id]
		choices[label] = equip.bind(w,id)
	for id in w.items:
		if id in w.forge.FOOD: choices['食用　'+id+'　·　'+w.forge._nutrition(id)] = w.forge.eat.bind(w,id)
	for id in w.effects:
		if w.active(id): choices['生效中　%s　·　剩余 %d 分钟' % [id,ceili(w.effects[id]-w.minutes)]] = _effect.bind(w,id)
	w.menu('随身物品　·　选择手持物　/　工具按需自动使用',choices,inventory.bind(w))

func _effect(w,id) -> String:
	return w.forge.EFFECTS[id]

func equip(w,id: String):
	w.held = id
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
