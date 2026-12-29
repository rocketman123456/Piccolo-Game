extends 'res://wild_herd.gd'

const PLACES = ['蜂箱','饲料槽','饮水槽','孵化箱','鸡窝','干草堆']
static var RECIPES = preload('res://data/recipes/mountain.gd').sections.beasts

func placed(k: Vector3i,id: String):
	if id=='蜂箱' and not data.hives.has(k): _hive(k,false)
	elif id in ['饮水槽','饲料槽','干草堆'] and not data.stations.has(k):
		data.stations[k] = {kind=id,amount=5 if id=='干草堆' else 0}

func removed(k: Vector3i,id: String):
	if id=='蜂箱' and data.hives.has(k) and not data.hives[k].wild:
		var bee = data.hives[k].bee
		layer.hide(bee)
		data.bugs.erase(bee)
		data.hives.erase(k)
	elif id in ['饮水槽','饲料槽','干草堆']: data.stations.erase(k)

func _fill(w,k) -> String:
	var s = data.stations[k]
	if s.amount>=12: return '已经满了'
	var item = {'饲料槽':'饲料','饮水槽':'清水','干草堆':'牧草'}[s.kind]
	if not w.take(item): return '缺少'+item
	s.amount = mini(12,s.amount+(4 if item=='清水' else 1))
	return '%s　余量 %d / 12' % [s.kind,s.amount]

func _feed(w,a,food: String) -> String:
	if not w.take(food): return '缺少'+food
	a.food = mini(100,a.food+33)
	a.trust = mini(100,a.trust+(22 if food=='饲料' else 25))
	a.health = mini(100,a.health+8)
	a.meal = w.days
	a.fear = 0.
	a.rest = 2.
	_seek(a,a.p,'进食')
	if not a.owned and a.trust>=(60 if a.kind in HOMES else 90):
		a.owned = true
		a.home = a.p
		return _label(a)+'认得你了，可以命名、牵引或安家。'
	return '%s吃下%s　亲密 %d / 100' % [_label(a),food,a.trust]

func _pet(w,a) -> String:
	if a.pet==w.days: return '今天已经抚摸过了'
	a.pet = w.days
	a.trust = mini(100,a.trust+7)
	a.health = mini(100,a.health+4)
	a.face = a.p.direction_to(w.player)
	return _label(a)+'在你身边蹭了蹭。'

func _milk_or_shear(w,a,id) -> String:
	var tool = {'牛奶':'奶桶','羊奶':'奶桶','羊毛':'剪毛剪','兔毛':'剪毛剪'}.get(id,'')
	if tool and not w.count(tool): return '需要'+tool
	var n = a.stock[id]
	w.give(id,n)
	a.stock.erase(id)
	return '收得%s × %d' % [id,n]

func _command(w,a,mode) -> String:
	if a.lead:
		a.lead = false
		w.give('牵引绳')
	if mode=='牵引':
		if not w.take('牵引绳'): return '需要牵引绳'
		a.lead = true
	a.mode = mode
	a.think = 0.
	if mode=='放养' and not _sheltered(w,a): a.home = a.p
	return _label(a)+' · '+mode

func _settle(w,a) -> String:
	var id = HOMES.get(a.kind,'')
	var best = 16.
	var found = null
	var k = _key(a)
	if id:
		for dx in range(-4,5):
			for dz in range(-4,5):
				var p = k+Vector3i(dx,0,dz)
				var d = a.p.distance_squared_to(w.pos(p))
				if d<=best and w.build.has_at(p,id):
					best = d
					found = p
	a.shelter = found
	_command(w,a,'放养')
	a.home = w.pos(found) if found!=null else a.p
	return '安家于'+(id if found!=null else '此处草场，雨雪天需棚舍遮蔽')

func _range(a) -> String:
	a.radius = {5:9,9:2,2:5}[a.radius]
	return '放养半径 %d 米' % a.radius

func _rename(w,a):
	var dialog = ConfirmationDialog.new()
	dialog.title = '给'+_label(a)+'取名'
	dialog.ok_button_text = '确定'
	dialog.cancel_button_text = '取消'
	var field = LineEdit.new()
	field.text = a.name
	field.max_length = 8
	field.placeholder_text = '一至八个字'
	field.custom_minimum_size = Vector2(290,42)
	dialog.add_child(field)
	dialog.register_text_enter(field)
	dialog.confirmed.connect(func():
		var value = field.text.strip_edges()
		if value:
			a.name = value
			w.say('以后就叫你'+a.name+'。')
			w.dirty())
	dialog.visibility_changed.connect(func():
		if not dialog.visible:
			w.naming = false
			dialog.queue_free())
	w.town.add_child(dialog)
	w.naming = true
	dialog.popup_centered(Vector2i(360,110))
	field.grab_focus()

func _fertile(w,a) -> bool:
	return a.owned and _healthy(a) and a.trust>=55 and a.age<90 and a.due<0 and a.cooldown<=w.days and a.id!=data.ride

func _breed(w,a) -> String:
	if not _fertile(w,a): return '需成年、亲密55、健康50、饱食40，且不在育幼期。'
	var mate = null
	var count = 0
	for b in data.herd.values():
		if b.side!=a.side or b.p.distance_squared_to(a.p)>16: continue
		count += 1
		if b.id!=a.id and b.kind==a.kind and _fertile(w,b): mate = b
	if mate==null: return '四米内还需一只满足条件的同种伙伴。'
	var room = 0
	for x in range(-2,3):
		for z in range(-2,3):
			if not w.blocked(a.p+Vector2(x,z)): room += 1
	if room<count*2 or data.herd.size()>=260: return '空间太挤，先扩建牧场。'
	if not w.take('饲料',2): return '需要饲料 × 2'
	a.mate = mate.id
	var egg = a.kind in ['鸡','鸭','猫头鹰','麻雀','乌鸦','青蛙']
	a.due = w.days+(1 if egg and w.build.near(_key(a),'孵化箱',4.) else (2 if egg or a.kind=='兔子' else 4))
	a.cooldown = a.due+3
	mate.cooldown = a.cooldown
	return '%s和%s开始%s，约 %d 天后迎来幼崽。' % [_label(a),_label(mate),'孵化' if egg else '孕育',a.due-w.days]

func _ride(w,a) -> String:
	if data.ride: return '请先下马'
	if not w.count('马鞍'): return '需要马鞍'
	if not _healthy(a): return '请先喂饱健康的成年马'
	_command(w,a,'等待')
	data.ride = a.id
	a.p = w.player
	a.state = '骑乘'
	return '已上马 · 移速提高，动物菜单中可下马。'

func stay_on_mountain(w):
	if data.ride: _dismount()
	layer.reset()
	for a in data.herd.values():
		if a.lead: _command(w,a,'等待')

func _off() -> String:
	_dismount()
	return '已下马，马儿会在这里等你。'

func _cargo(w,a):
	var options = {}
	for id in a.cargo: options['卸下%s × %d' % [id,a.cargo[id]]] = _unload.bind(w,a,id)
	for id in w.items:
		if id not in ['马鞍','驮袋'] and id not in w.durability: options['装上%s × %d' % [id,w.count(id)]] = _load_bag.bind(w,a,id)
	w.menu('驮运　·　物品随马保管，靠近马时可卸货',options,_cargo.bind(w,a))

func _unload(w,a,id) -> String:
	w.give(id,a.cargo[id])
	a.cargo.erase(id)
	return '卸下了'+id

func _load_bag(w,a,id) -> String:
	if not w.count('驮袋'): return '需要驮袋'
	if id in w.durability: return '用过的工具请随身保管'
	var n = w.count(id)
	w.take(id,n)
	a.cargo[id] = a.cargo.get(id,0)+n
	return '已把'+id+'放进驮袋。'

func _butcher_menu(w,a):
	w.menu('送去肉铺后无法找回　·　'+_label(a),{'取消':Callable(),'确认送出，取回生肉与皮革':_butcher.bind(w,a)})

func _butcher(w,a) -> String:
	var adults = 0
	for b in data.herd.values():
		if b.kind==a.kind and b.side==a.side and b.age>=4: adults += 1
		if b.mate==a.id or (b.mother==a.id and b.age<4): return '还在育幼期。'
	if adults<=2: return '请至少留下两只成年种畜，先繁殖再送出。'
	if a.lead: w.give('牵引绳')
	near_ids.erase(a.id)
	layer.hide(a.id)
	data.herd.erase(a.id)
	w.give('生肉',2+a.build)
	w.give('皮革')
	return '从肉铺领回生肉 × %d、皮革 × 1' % (2+a.build)

func _animal(w,a):
	var options = {}
	var diet = FOOD[a.kind].duplicate()
	if a.kind in HOMES: diet.append('饲料')
	for food in diet: options['喂食　%s　持有 %d' % [food,w.count(food)]] = _feed.bind(w,a,food)
	if a.trust>0 or a.owned: options['抚摸　每日一次'] = _pet.bind(w,a)
	if a.owned:
		for id in a.stock: options['收取　%s × %d' % [id,a.stock[id]]] = _milk_or_shear.bind(w,a,id)
		if a.kind=='马':
			if data.ride==a.id: options['下马'] = _off
			else: options['骑乘　需马鞍'] = _ride.bind(w,a)
			options['装卸驮袋'] = _cargo.bind(w,a)
		if a.id!=data.ride:
			for mode in ['跟随','等待','放养','牵引']:
				if a.mode!=mode: options[mode+('　解开牵引绳' if a.lead else '')] = _command.bind(w,a,mode)
			options['指定住所　附近'+HOMES.get(a.kind,'草场')] = _settle.bind(w,a)
			options['调整放养半径　当前 %d 米' % a.radius] = _range.bind(a)
			if a.due<0: options['配对繁殖　饲料 × 2'] = _breed.bind(w,a)
		options['取名'] = _rename.bind(w,a)
		if a.kind in ['牛','猪','羊','山羊'] and a.age>=4 and a.due<0:
			options['送往肉铺　仅限多余的成年牲畜'] = _butcher_menu.bind(w,a)
	var status = '育幼 %d 天' % maxi(0,a.due-w.days) if a.due>=0 else (a.mode if a.owned else '野生')
	options['%s · %s · %d日龄 · %s' % [status,TEMPER[a.temper],a.age,'棚舍' if _sheltered(w,a) else '露天']] = _traits.bind(a)
	w.menu('%s　%s　健康%d　饱食%d　亲密%d' % [_label(a),a.state,a.health,a.food,a.trust],options,_animal.bind(w,a))

func _traits(a) -> String:
	return '%s　%s　%s　疲劳 %d' % [['小巧','适中','高大'][a.build],['慢步','轻快','迅捷'][a.pace],['普通','丰产'][a.yielding],a.fatigue]

func _book(w):
	var options = {}
	for a in data.herd.values():
		if not a.owned: continue
		var label = '%s　%s（%d, %d）%s　饱食%d' % [_label(a),'里' if a.side else '表',a.p.x,a.p.y,a.mode,a.food]
		options[label] = _traits.bind(a)
	w.menu('牧场名册　·　靠近后可照料',options)

func _guide(w):
	var options = {}
	for kind in FOOD:
		var nearest = null
		var best = INF
		for a in data.herd.values():
			if a.side!=int(w.other) or a.kind!=kind: continue
			var d = a.p.distance_squared_to(w.player)
			if d<best:
				best = d
				nearest = a
		if nearest!=null:
			var label = '%s（%d, %d）　%s' % [_label(nearest),nearest.p.x,nearest.p.y,'、'.join(FOOD[kind])]
			options[label] = _traits.bind(nearest)
	w.menu('寻踪　·　手持喜爱的食物，七米内会靠近',options)

func prompt(w) -> String:
	if riding(w): return '下马与驮运'
	for id in near_ids:
		var a = data.herd[id]
		if a.p.distance_squared_to(w.player)<=5: return '照料 · '+_label(a)
	if w.near(data.hives)!=null: return '查看蜂巢'
	if w.count('捕虫网'):
		for b in data.bugs.values():
			if b.side==int(w.other) and b.p.distance_squared_to(w.player)<=6 and _awake(w,b): return '捕捉 · '+b.kind
	return ''

func interact(w) -> bool:
	menu(w)
	return true

func menu(w):
	var options = {}
	if riding(w): options['下马'] = _off
	if not w.town.precinct.inside:
		for a in data.herd.values():
			if a.side==int(w.other) and a.p.distance_squared_to(w.player)<=9:
				options['%s　%s　%s　亲密%d　#%d' % [_label(a),a.state,'家养' if a.owned else '野生',a.trust,a.id]] = _animal.bind(w,a)
		for k in data.stations:
			if k.y==int(w.other) and w.pos(k).distance_squared_to(w.player)<=9:
				var s = data.stations[k]
				options['补充%s（%d, %d）　%d / 12' % [s.kind,k.x,k.z,s.amount]] = _fill.bind(w,k)
		for k in data.hives:
			var hive = data.hives[k]
			if k.y==int(w.other) and w.pos(k).distance_squared_to(w.player)<=9 and _valid_hive(w,k,hive):
				options['%s（%d, %d）　取蜜 × %d' % ['野生蜂巢' if hive.wild else '蜂箱',k.x,k.z,hive.honey]] = _honey.bind(w,k)
		for b in data.bugs.values():
			if b.side==int(w.other) and b.p.distance_squared_to(w.player)<=9 and _awake(w,b):
				options['捕捉　%s　#%d' % [b.kind,b.id]] = _catch.bind(w,b)
	options['寻踪与喜食　·　手持食物引诱'] = _guide.bind(w)
	options['牧场名册'] = _book.bind(w)
	options['昆虫箱与图鉴'] = _album.bind(w)
	w.menu('牧场　·　三米内照料，投喂建立信任',options,menu.bind(w))
