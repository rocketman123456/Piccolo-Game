extends RefCounted

const Animals = preload('res://data/animals/index.gd')
static var BUG_SEASONS = Animals.seasons
var data := {}
var host: WeakRef
var layer = preload('res://wild_beast_layer.gd').new()

func _key(a) -> Vector3i:
	return Vector3i(roundi(a.p.x),a.side,roundi(a.p.y))

func _insect(kind: String,k: Vector3i):
	data.serial += 1
	var p = Vector2(k.x,k.z)
	var b = {kind=kind,id=data.serial,side=k.y,p=p,home=k,face=Vector2.DOWN,goal=p,state='散步',gene=0,marks=0,nectar=null,think=0.,caught=-1,released=false}
	data.bugs[b.id] = b
	return b

func _hive(k: Vector3i,wild: bool):
	var b = _insect('蜜蜂',k)
	data.hives[k] = {wild=wild,honey=0,bee=b.id,flights=0,flowers={},last=-1}

func _insects(w):
	for side in 2:
		var lakes = []
		for k in w.water.data.flow:
			if k.y == side and w.water.pond(k): lakes.append(k)
		lakes.sort_custom(func(a,b): return w.pos(a).distance_squared_to(w.player)<w.pos(b).distance_squared_to(w.player))
		for i in 12:
			var k = Vector3i(6,side,12) if not i else Vector3i((i*47)%137-68,side,(i*73)%139-69)
			var tree = w.flora.habitat(k,'树木',14)
			if tree != null and tree not in data.hives: _hive(tree,true)
			var water = k if lakes.is_empty() else lakes[(i*lakes.size())/12]
			if i==0:
				for a in data.herd.values():
					if a.side==side and Animals.species[a.kind].pond_spawn:
						a.p = w.pos(water)
						a.home = a.p
			for kind in Animals.insects:
				var species = Animals.insects[kind]
				if species.habitat=='蜂箱' or (species.spirit_only and not side): continue
				var spot = k+Vector3i((data.serial*7)%9-4,0,(data.serial*5)%9-4)
				if species.habitat=='水边': spot = water
				if species.habitat=='树木' and tree != null: spot = tree
				if species.habitat=='花':
					var flower = w.flora.habitat(k,'花',10)
					if flower != null: spot = flower
				_insect(kind,spot)

func _awake(w,b) -> bool:
	var species = Animals.insects[b.kind]
	if b.caught==w.days or not species.seasons.contains(w.season): return false
	if species.dry_only and w.weather in ['雨','雪']: return false
	if species.activity=='全天': return true
	if species.activity=='夜': return w.hour>=18 or w.hour<5
	return w.hour>=6 and w.hour<18

func pollinated(k: Vector3i) -> bool:
	if not host: return false
	var w = host.get_ref()
	if w.season == '冬': return false
	for p in data.pollen:
		if p.y == k.y and p.distance_squared_to(k)<=16 and data.pollen[p]>=w.days: return true
	for p in data.hives:
		if p.y != k.y or p.distance_squared_to(k)>36: continue
		var hive = data.hives[p]
		if _valid_hive(w,p,hive) and data.bugs[hive.bee].caught != w.days and w.weather not in ['雨','雪'] and w.flora.flowers(k): return true
	return false

func _valid_hive(w,k,hive) -> bool:
	if hive.wild: return w.flora.habitat(k,'树木',.1) != null
	return w.build.has_at(k,'蜂箱')

func _blooms(w,k) -> Dictionary:
	var flowers = {}
	var lo = w.chunk(k-Vector3i(7,0,7))
	var hi = w.chunk(k+Vector3i(7,0,7))
	for x in range(lo.x,hi.x+1):
		for z in range(lo.y,hi.y+1):
			for p in w.flora.chunks.get(Vector3i(x,k.y,z),{}):
				if p.distance_squared_to(k)>49: continue
				var plant = w.flora.data.cells.get(p)
				if plant!=null and plant.id!='萤光草' and w.flora._bloom(w,plant): flowers[plant.id] = p
	return flowers

func _hive_report(w,k) -> String:
	var hive = data.hives[k]
	var flowers = _blooms(w,k)
	var activity = '采蜜中' if w.hour>=6 and w.hour<18 else '夜间休息'
	if w.season=='冬': activity = '越冬'
	elif w.weather in ['雨','雪']: activity = '雨雪停飞'
	elif data.bugs[hive.bee].caught==w.days: activity = '工蜂离巢'
	elif not flowers: activity = '缺花 · 七米内栽开花作物或果树'
	elif hive.honey>=6: activity = '蜂箱已满'
	return '%s · 花源 %s · 访花 %d/2 · 两种以上花源可收百花蜜' % [activity,'、'.join(flowers.keys()) if flowers else '无',hive.flights]

func _deposit(w,k,hive,flower):
	if hive.honey>=6 or hive.last == w.days or flower not in w.flora.data.cells: return
	hive.flowers[w.flora.data.cells[flower].id] = true
	hive.flights += 1
	if hive.flights>=2:
		hive.flights = 0
		hive.last = w.days
		hive.honey = mini(6,hive.honey+1)
		if hive.wild: w.dirty(k)

func _insect_day(w):
	for k in data.pollen.keys():
		if data.pollen[k]<w.days: data.pollen.erase(k)
	for k in data.hives.keys():
		var hive = data.hives[k]
		if not _valid_hive(w,k,hive):
			layer.hide(hive.bee)
			data.bugs.erase(hive.bee)
			data.hives.erase(k)
			continue
		if w.season == '冬' or w.weather in ['雨','雪']: continue
		var b = data.bugs[hive.bee]
		if w.days>0 and (hive.last==w.days-1 or b.caught==w.days-1): continue
		# Away from the player, resolve a day's visits without animating flights.
		var flowers = _blooms(w,k)
		for id in flowers:
			var flower = flowers[id]
			data.pollen[flower] = w.days+1
			if hive.honey<6: hive.flowers[id] = true
			_deposit(w,k,hive,flower)
	for id in data.bugs.keys():
		var b = data.bugs[id]
		if b.released and b.caught>=0:
			layer.hide(id)
			data.bugs.erase(id)
			continue
		var species = Animals.insects[b.kind]
		if not species.seasons.contains(w.season) or b.caught==w.days-1: continue
		if species.dry_only and w.weather in ['雨','雪']: continue
		if species.fertilizes:
			var crop = w.flora.habitat(_key(b),'作物',2)
			if crop!=null:
				var soil = w.flora.data.cells[crop]
				soil.fert = maxi(1,soil.fert)
		elif species.pollinator and species.habitat!='蜂箱':
			var flower = w.flora.habitat(b.home,'花',6)
			if flower != null: data.pollen[flower] = w.days+1

func _bug_tick(w,b,delta):
	var species = Animals.insects[b.kind]
	b.think -= delta
	if b.think<=0:
		b.think = .6
		var origin = w.pos(b.home)
		if b.kind == '蜜蜂' and not b.released and not _valid_hive(w,b.home,data.hives[b.home]):
			layer.hide(b.id)
			return
		if b.state=='寻花' and w.flora.habitat(b.nectar,'花',0.)==null:
			b.state = '散步'
			b.nectar = null
		if b.state == '返巢' and b.p.distance_squared_to(origin)<.25:
			if b.kind == '蜜蜂' and not b.released: _deposit(w,b.home,data.hives[b.home],b.nectar)
			b.nectar = null
			b.state = '散步'
		elif b.state == '寻花' and b.p.distance_squared_to(b.goal)<.25:
			data.pollen[b.nectar] = w.days+1
			b.goal = origin
			b.state = '返巢'
		elif b.state == '散步':
			b.goal = origin+Vector2.RIGHT.rotated(layer.clock+b.id)*species.radius
			if species.pollinator:
				b.nectar = w.flora.habitat(b.home,'花',7)
				var probe = b.home+Vector3i(roundi(cos(layer.clock)*4),0,roundi(sin(layer.clock)*4))
				var alternative = w.flora.habitat(probe,'花',3)
				if alternative!=null: b.nectar = alternative
				if b.nectar != null:
					b.goal = w.pos(b.nectar)
					b.state = '寻花'
	b.face = b.p.direction_to(b.goal)
	b.p = b.p.move_toward(b.goal,delta*species.speed)
	layer.draw(w,b,true)

func _catch(w,b) -> String:
	if not _awake(w,b) or b.side!=int(w.other) or b.p.distance_squared_to(w.player)>9: return '已经飞远了'
	if not w.count('捕虫网'): return '用木棍和藤蔓做一把捕虫网'
	w.animate_tool('bug_net',w.key(b.p))
	b.caught = w.days
	layer.hide(b.id)
	data.album[b.kind] = data.album.get(b.kind,0)+1
	w.give(b.kind)
	return '图鉴记下了%s · 共捕获 %d 次' % [b.kind,data.album[b.kind]]

func _album(w):
	var options = {}
	for kind in BUG_SEASONS:
		var count = data.album.get(kind,0)
		var time = Animals.insects[kind].activity
		var label = '%s　%s%s　记录 %d　箱中 %d' % [kind,BUG_SEASONS[kind],time,count,data.box.get(kind,0)]
		options[label] = _specimen.bind(w,kind)
	w.menu('昆虫图鉴　%d / %d　·　选择观察、入箱或放归' % [data.album.size(),BUG_SEASONS.size()],options,_album.bind(w))

func _specimen(w,kind):
	var options = {'放入昆虫箱 × 1':_store_bug.bind(w,kind,1),'取回 × 1':_store_bug.bind(w,kind,-1),'放归手中昆虫':_release.bind(w,kind)}
	w.menu('%s　背包 %d　箱中 %d' % [kind,w.count(kind),data.box.get(kind,0)],options,_specimen.bind(w,kind))

func _store_bug(w,kind,n) -> String:
	if not w.count('昆虫箱'): return '需要昆虫箱'
	if n>0:
		if not w.take(kind): return '没有这种昆虫'
	else:
		if not data.box.get(kind,0): return '箱中没有这种昆虫'
		w.give(kind)
	data.box[kind] = data.box.get(kind,0)+n
	return '箱中%s × %d' % [kind,data.box[kind]]

func _release(w,kind) -> String:
	if not w.take(kind): return '先从箱中取回昆虫'
	var b = _insect(kind,w.key(w.player))
	b.released = true
	return '放归了'+kind+'，在适宜的时节就会活动。'

func _honey(w,k) -> String:
	var hive = data.hives[k]
	if not _valid_hive(w,k,hive): return '蜂巢已经不在这里了'
	if not hive.honey: return _hive_report(w,k)
	var n = hive.honey
	var quality = mini(2,maxi(0,hive.flowers.size()-1))
	w.flora.award(w,'蜂蜜',n,quality)
	if quality: w.flora.award(w,'百花蜜',1,quality)
	hive.honey = 0
	hive.flowers.clear()
	if hive.wild: w.dirty(k)
	return '收得%s蜂蜜 × %d%s' % [['普通','优良','特级'][quality],n,'，另有百花蜜' if quality else '']

func draw(w,a,c: Vector2i):
	if data.has('corner') and data.corner.y==int(w.other) and w.chunk(data.corner)==c:
		var mark = data.corner
		a.box(mark.x,w.height(mark)+.37,mark.z,.09,.74,.09,'966235')
		a.box(mark.x+.16,w.height(mark)+.66,mark.z,.36,.2,.07,'ffd768')
	for pen in data.get('pastures',{}).values():
		if pen.side!=int(w.other): continue
		var area = pen.area
		var part = area.intersection(Rect2i(c*16,Vector2i(16,16)))
		for x in range(part.position.x,part.end.x):
			for z in range(part.position.y,part.end.y):
				var edge_x = x==area.position.x or x==area.end.x-1
				var edge_z = z==area.position.y or z==area.end.y-1
				if not edge_x and not edge_z: continue
				var y = w.height(Vector3i(x,pen.side,z))+.08
				if edge_x: a.box(x+(-.42 if x==area.position.x else .42),y,z,.07,.11,.53,'efbf65')
				if edge_z: a.box(x,y,z+(-.42 if z==area.position.y else .42),.53,.11,.07,'efbf65')
	for k in data.hives:
		var h = data.hives[k]
		if k.y!=int(w.other) or not h.wild or c!=w.chunk(k) or not _valid_hive(w,k,h): continue
		var y = w.height(k)+1.21
		a.box(k.x+.29,y,k.z,.38,.3,.38,'a2632b')
		for j in 3: a.box(k.x+.29,y+.17-j*.15,k.z,.45,.105,.44,'ffc859' if h.honey else 'daa049')
		a.box(k.x+.29,y,k.z+.225,.11,.08,.03,'50342e')
