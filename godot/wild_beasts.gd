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

const SUPPLIES = {'饲料槽':'饲料','饮水槽':'清水','干草堆':'牧草'}

func refund_feed(w,k):
	var s = data.stations[k]
	_award(w,SUPPLIES[s.kind],s.amount,s.get('quality',{}))

func _fill(w,k,bulk=false) -> String:
	var s = data.stations[k]
	var item = SUPPLIES[s.kind]
	var size = 4 if item=='清水' else 1
	var space = floori((12-s.amount)/float(size))
	if not space: return '未留出一份空间 · 每份补充 %d' % size
	var n = mini(w.count(item),space if bulk else 1)
	if not n: return '缺少'+item
	if size==1:
		var grades = w.flora.grades(w,item,n)
		for q in [1,2]: _store_quality(s,q,grades[q])
	w.take(item,n)
	s.amount += size*n
	return '%s　余量 %d / 12' % [s.kind,s.amount]

func _feed(w,a,food: String) -> String:
	var grade = w.flora.grade(w,food)
	if not w.take(food): return '缺少'+food
	a.food = mini(100,a.food+33)
	a.trust = mini(100,a.trust+(22 if food=='饲料' else 25))
	a.health = mini(100,a.health+8)
	a.meal = w.days
	if grade>0: a.rich = w.days
	a.fear = 0.
	a.rest = 2.
	_seek(a,a.p,'进食')
	if not a.owned and a.trust>=(60 if a.kind in HOMES else 90):
		a.owned = true
		a.home = a.p
		return _label(a)+'认得你了，可以命名、牵引或安家。'
	return '%s吃下%s　亲密 %d / 100' % [_label(a),food,a.trust]

func _mix(w,a) -> String:
	var extra = '牧草' if a.kind in GRAZERS else '小麦'
	if not w.count('饲料') or not w.take(extra): return '需要饲料与'+extra+'各一份'
	a.rich = w.days
	return _feed(w,a,'饲料')

func _drink(w,a) -> String:
	if a.water==w.days: return '今天已经喝过水了'
	if not w.take('清水'): return '缺少清水'
	a.water = w.days
	return _label(a)+'喝饱了水。'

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
	var batches = a.get('batches',{})
	_award(w,id,n,batches.get(id,{}).get('quality',{}))
	batches.erase(id)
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
	if mode=='放养' and not _sheltered(w,a) and _inside(a,a.p): a.home = a.p
	return _label(a)+' · '+mode

func _settle(w,a) -> String:
	if not _inside(a,a.p): return '先牵回所属牧场或解除分区。'
	a.shelter = _find_home(w,a)
	_command(w,a,'放养')
	a.home = w.pos(a.shelter) if a.shelter!=null else a.p
	return '安家于'+(HOMES[a.kind] if a.shelter!=null else '此处草场，雨雪天需棚舍遮蔽')

func _pen_at(k):
	for id in data.get('pastures',{}):
		var pen = data.pastures[id]
		if pen.side==k.y and pen.area.has_point(Vector2i(k.x,k.z)): return id
	return 0

func _mark(w) -> String:
	var k = w.key(w.player)
	if not w.valid(k): return '请在参道与神社建筑之外选择草场。'
	if not data.has('corner'):
		data.corner = k
		w.dirty(k)
		return '起点已标记，走到对角再完成划定。'
	var start = data.corner
	if k.y!=start.y: return '两个角必须在同一世界。'
	var area = Rect2i(Vector2i(mini(k.x,start.x),mini(k.z,start.z)),Vector2i(absi(k.x-start.x)+1,absi(k.z-start.z)+1))
	if area.size.x<2 or area.size.y<2 or area.size.x>20 or area.size.y>20: return '长宽各 2 至 20 米。'
	var pens = data.get_or_add('pastures',{})
	for pen in pens.values():
		if pen.side==k.y and pen.area.intersects(area): return '与已有牧场重叠，请改选对角。'
	for x in range(area.position.x,area.end.x):
		for z in range(area.position.y,area.end.y):
			if not w.valid(Vector3i(x,k.y,z)): return '区域内含参道或地标，请改选对角。'
	var id = data.get('pen_serial',0)+1
	data.pen_serial = id
	pens[id] = {area=area,side=k.y}
	data.erase('corner')
	w.dirty()
	return _assign(w,id)

func _assign(w,id) -> String:
	var n = 0
	for a in data.herd.values():
		if not a.owned or a.id==data.ride or _pen_at(_key(a))!=id: continue
		a.pasture = id
		_settle(w,a)
		n += 1
	return '牧场 %d · 区内 %d 只已安家放养，傍晚或雨雪天自行回舍。' % [id,n]

func _unassign(w,a) -> String:
	a.erase('pasture')
	return _settle(w,a)

func _clear_pen(w,id) -> String:
	if id:
		for a in data.herd.values():
			if a.get('pasture')==id: a.erase('pasture')
		data.pastures.erase(id)
	else: data.erase('corner')
	w.dirty()
	return '已撤销划定，保留所有建筑与动物。'

func _pens(w):
	var options = {}
	if data.has('corner'):
		options['完成对角划定 · 起点（%d, %d）' % [data.corner.x,data.corner.z]] = _mark.bind(w)
		options['取消起点'] = _clear_pen.bind(w,0)
	else: options['将脚下设为起点 · 再走到对角划定'] = _mark.bind(w)
	for id in data.get('pastures',{}):
		var pen = data.pastures[id]
		if pen.side!=int(w.other): continue
		var area = pen.area
		var count = 0
		for a in data.herd.values():
			if a.get('pasture')==id: count += 1
		var label = '牧场 %d（%d,%d）%d×%d · %d 只' % [id,area.position.x,area.position.y,area.size.x,area.size.y,count]
		options[label+' · 全区安家'] = _assign.bind(w,id)
		options['撤销牧场 %d · 保留住所与设施' % id] = _clear_pen.bind(w,id)
	w.menu('牧场分区 · 长宽 2–20 米，区内自动寻槽、归舍',options,_pens.bind(w))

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
	if a.has('pasture') and not _inside(a,a.p): return '请先带回所属牧场。'
	var mate = null
	var count = 0
	for b in data.herd.values():
		if b.side!=a.side or b.get('pasture')!=a.get('pasture') or not _inside(a,b.p): continue
		if not _grazing(a) and b.p.distance_squared_to(a.p)>16: continue
		count += 1
		if b.id!=a.id and b.kind==a.kind and _fertile(w,b): mate = b
	if mate==null: return '同一牧场内（未分区时四米内）还需一只满足条件的同种伙伴。'
	var room = 0
	var area = _pasture(a).area if _grazing(a) else Rect2i(Vector2i(a.p.round())-Vector2i(2,2),Vector2i(5,5))
	for x in range(area.position.x,area.end.x):
		for z in range(area.position.y,area.end.y):
			if not w.blocked(Vector2(x,z)): room += 1
			if room>=count*2: break
		if room>=count*2: break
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
	var grades = a.get('freight',{})
	_award(w,id,a.cargo[id],grades.get(id,{}).get('quality',{}))
	grades.erase(id)
	a.cargo.erase(id)
	return '卸下了'+id

func _load_bag(w,a,id) -> String:
	if not w.count('驮袋'): return '需要驮袋'
	if id in w.durability: return '用过的工具请随身保管'
	var n = w.count(id)
	var grades = w.flora.grades(w,id)
	for q in [1,2]:
		if grades[q]: _store_quality(a.get_or_add('freight',{}).get_or_add(id,{}),q,grades[q])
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
		for id in a.stock:
			var grades = a.get('batches',{}).get(id,{}).get('quality',{})
			var note = ' · 优良%d 特级%d' % [grades.get(1,0),grades.get(2,0)] if grades else ''
			options['收取　%s × %d%s' % [id,a.stock[id],note]] = _milk_or_shear.bind(w,a,id)
		if a.water!=w.days: options['喂水 · 清水 × 1'] = _drink.bind(w,a)
		if a.kind in PRODUCE: options['精喂 · 饲料＋'+('牧草' if a.kind in GRAZERS else '小麦')] = _mix.bind(w,a)
		if a.kind=='马':
			if data.ride==a.id: options['下马'] = _off
			else: options['骑乘　需马鞍'] = _ride.bind(w,a)
			options['装卸驮袋'] = _cargo.bind(w,a)
		if a.id!=data.ride:
			for mode in ['跟随','等待','放养','牵引']:
				if a.mode!=mode: options[mode+('　解开牵引绳' if a.lead else '')] = _command.bind(w,a,mode)
			options['指定住所　附近'+HOMES.get(a.kind,'草场')] = _settle.bind(w,a)
			if a.has('pasture'): options['退出牧场 %d · 恢复半径放养' % a.pasture] = _unassign.bind(w,a)
			else: options['调整放养半径　当前 %d 米' % a.radius] = _range.bind(a)
			if a.due<0:
				var note = ' · 休养 %d 天' % (a.cooldown-w.days) if a.cooldown>w.days else ''
				options['配对繁殖　饲料 × 2'+note] = _breed.bind(w,a)
		options['取名'] = _rename.bind(w,a)
		if a.kind in ['牛','猪','羊','山羊'] and a.age>=4 and a.due<0:
			options['送往肉铺　仅限多余的成年牲畜'] = _butcher_menu.bind(w,a)
	var status = ('待产 · 需健康饱食' if a.due<=w.days else '育幼 %d 天' % (a.due-w.days)) if a.due>=0 else (a.mode if a.owned else '野生')
	options['%s · %s · %d日龄 · %s' % [status,TEMPER[a.temper],a.age,'棚舍' if _sheltered(w,a) else '露天']] = _traits.bind(a)
	w.menu('%s　%s　健康%d　饱食%d　亲密%d' % [_label(a),a.state,a.health,a.food,a.trust],options,_animal.bind(w,a))

func _traits(a) -> String:
	return '%s　%s　%s　疲劳 %d' % [['小巧','适中','高大'][a.build],['慢步','轻快','迅捷'][a.pace],['普通','丰产'][a.yielding],a.fatigue]

func _husbandry() -> String:
	return '饱食低于65会找同区食槽，未分区找四米内。健康75、饱食60、饮足水，精喂或优质饲料可产优良品；亲密80、抚摸且有棚舍可达特级。'

func _book(w):
	var options = {}
	for a in data.herd.values():
		if not a.owned: continue
		var pen = '牧场%d' % a.pasture if a.has('pasture') else a.mode
		var note = ' · 待收' if a.stock else ''
		if a.due>=0: note += ' · 待产%d天' % maxi(0,a.due-w.days)
		if a.water!=w.days: note += ' · 待饮'
		var label = '%s #%d %s（%d,%d）%s 饱食%d%s' % [_label(a),a.id,'里' if a.side else '表',a.p.x,a.p.y,pen,a.food,note]
		options[label] = _animal.bind(w,a) if a.side==int(w.other) and not w.town.precinct.inside and not w.build.upstairs(w) and a.p.distance_squared_to(w.player)<=9 else _traits.bind(a)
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
	if w.build.upstairs(w): return ''
	if riding(w): return '下马与驮运'
	for id in near_ids:
		var a = data.herd[id]
		if a.p.distance_squared_to(w.player)<=5: return '照料 · '+_label(a)
	if w.near(data.stations)!=null: return '补充饲料与饮水'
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
	if not w.town.precinct.inside and not w.build.upstairs(w):
		options['牧场分区 · '+('完成对角划定' if data.has('corner') else '划定、安家与管理')] = _pens.bind(w)
		for a in data.herd.values():
			if a.side==int(w.other) and a.p.distance_squared_to(w.player)<=9:
				options['%s　%s　%s　亲密%d　#%d' % [_label(a),a.state,'家养' if a.owned else '野生',a.trust,a.id]] = _animal.bind(w,a)
		for k in data.stations:
			if k.y==int(w.other) and w.pos(k).distance_squared_to(w.player)<=9:
				var s = data.stations[k]
				var label = '%s（%d, %d）　%d / 12' % [s.kind,k.x,k.z,s.amount]
				options[label+' · 添'+SUPPLIES[s.kind]] = _fill.bind(w,k)
				options[label+' · 尽量装满'] = _fill.bind(w,k,true)
		for k in data.hives:
			var hive = data.hives[k]
			if k.y==int(w.other) and w.pos(k).distance_squared_to(w.player)<=9 and _valid_hive(w,k,hive):
				var label = '%s（%d, %d）' % ['野生蜂巢' if hive.wild else '蜂箱',k.x,k.z]
				options[label+' · 花源与授粉'] = _hive_report.bind(w,k)
				options[label+' · 取蜜 × %d / 6' % hive.honey] = _honey.bind(w,k)
		for b in data.bugs.values():
			if b.side==int(w.other) and b.p.distance_squared_to(w.player)<=9 and _awake(w,b):
				options['捕捉　%s　#%d' % [b.kind,b.id]] = _catch.bind(w,b)
	options['寻踪与喜食　·　手持食物引诱'] = _guide.bind(w)
	options['牧场名册'] = _book.bind(w)
	options['饲养指南 · 自动喂养与特级畜产'] = _husbandry
	options['昆虫箱与图鉴'] = _album.bind(w)
	w.menu('牧场　·　三米内照料，投喂建立信任',options,menu.bind(w))
