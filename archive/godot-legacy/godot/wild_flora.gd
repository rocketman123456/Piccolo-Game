extends RefCounted

const Art = preload('res://art.gd')
const Paint = preload('res://wild_flora_art.gd')
const Mountain = preload('res://mountain.gd')
const Stock = preload('res://core/simulation/stock.gd')
const Field = preload('res://gameplay/crops/mountain_field.gd')
const Forest = preload('res://gameplay/crops/woodland.gd')
const WOODLAND = Forest.Catalog
static var TREES := {}
static var SEEDS := {}
static var UNDER = WOODLAND.undergrowth
static var BLOOMS = WOODLAND.blooms
static var CROPS := {}
static var seed_crops := {}
static var _ordinary := []
static var _spirit := []
static var RECIPES = preload('res://data/recipes/mountain.gd').sections.flora
const DIRECTIONS = [Vector3i.RIGHT,Vector3i.LEFT,Vector3i(0,0,1),Vector3i(0,0,-1)]
const QUALITY = ['普通','优良','特级']
static var ORCHARD := []
var data := {'cells':{},'drops':{}}
var chunks := {}
var host: WeakRef
var moving := {}

static func _static_init():
	for tree in WOODLAND.entries:
		TREES[tree.id] = [tree.product,tree.seasons]
		SEEDS[tree.id] = tree.seed
		if tree.orchard: ORCHARD.append(tree.id)
	for id in Field.crops:
		var crop = Field.crops[id]
		CROPS[crop.id] = [crop.seasons,crop.days,crop.habit,crop.color]
		seed_crops[crop.seed_id()] = crop.id
		if crop.spirit_only: _spirit.push_front(crop.id)
		else: _ordinary.append(crop.id)

# Plain goods remain implicit so old inventories and ordinary w.give calls need no migration.
func award(w,id:String,n:int,quality:int):
	if n>0: w.give(id,n,quality)

func grade(w,id:String)->int:
	if not data.has('quality') or not data.quality.has(id) or not w.count(id): return 0
	return 2 if data.quality[id][2] else 1

func grades(w,id:String,n:int=-1)->Array:
	return Stock.grades(w.items,data.get('quality',{}),id,n)

func _sector(k:Vector3i)->Vector3i: return Vector3i(k.x>>4,k.y,k.z>>4)

func _index(k):
	var c = _sector(k)
	if not chunks.has(c): chunks[c] = {}
	chunks[c][k] = true

func _put(k,r):
	data.cells[k] = r
	_index(k)

func _remove(k):
	data.cells.erase(k)
	_trim(k)

func _trim(k):
	if not data.cells.has(k) and not data.drops.has(k): chunks[_sector(k)].erase(k)

func _drop(k,items):
	if not data.drops.has(k): data.drops[k] = {}
	for id in items: data.drops[k][id] = data.drops[k].get(id,0)+items[id]
	_index(k)

func reset(w):
	if not data.has('cleared'): data.cleared = {}
	for node in moving.values():
		if is_instance_valid(node): node.queue_free()
	moving.clear(); chunks.clear(); host = weakref(w)
	for k in data.cells: _index(k)
	for k in data.drops: _index(k)

func _tree(id,age): return Forest.sapling(id,age)
func _wild(id,age): return {'type':'草','id':id,'age':age}
func _field(): return Field.bed()
func _roll(k,n,salt=0): return posmod(hash(k+Vector3i(31*salt,13,17)),n)

func seed(w):
	data = {'cells':{},'drops':{}}
	reset(w)
	var woods=TREES.keys()
	# Starter windfall is hand-gatherable. Choose valid squares around the approach before scattering woodland.
	for side in 2:
		var starter = [{'树枝':5,'木棍':2},{'原木':3},{'苹果':3,'小麦种子':3,'胡萝卜种子':2,'水稻种子':2},{'藤蔓':3,'杂草':3}]
		var spots = [Vector2i(5,12),Vector2i(7,12),Vector2i(6,14),Vector2i(8,14)]
		for i in spots.size():
			var best = null; var distance = INF
			for x in range(5,12):
				for z in range(10,17):
					var k = Vector3i(x,side,z); var d = Vector2i(x,z).distance_squared_to(spots[i])
					if d<distance and not data.drops.has(k) and w.available(k): best = k; distance = d
			if best != null: _drop(best,starter[i])
		# Bracket the open shrine court without placing trunks in its protected footprint.
		for x in [-13,13]:
			for z in [-12,-6,0,6,12]:
				var edge=Vector3i(x,side,z)
				if not w.trials.reserved(edge) and w.available(edge): _put(edge,_tree('杉树' if z<0 else ('樱花树' if not side else '御神木'),47))
		for gx in range(-69,70,6):
			for gz in range(-69,70,6):
				var k = Vector3i(gx,side,gz); var v = _roll(k,30011)
				k += Vector3i(v%3,0,(v/5)%3)
				var meadow = sin(gx*.081+side)*cos(gz*.067)>.38
				var avenue=absi(absi(k.x)-13)<3 and absi(k.z)<=14
				if not avenue and (not meadow or v%5==0) and not w.trials.reserved(k) and not w.build.in_yard(k) and not Mountain.trail(k.x,k.z,3.2) and w.available(k):
					var id = woods[v%woods.size()]
					if v%5<2: id = ('白桦树' if gz< -65 else ('竹子' if gz>50 else '杉树'))
					if id=='御神木' and not side and v%9!=0: id='橡树'
					_put(k,_tree(id,10+v%55))
				for j in 2:
					var p = k+Vector3i(2+j,0,1+v%3-2*j)
					if w.trials.reserved(p) or w.build.in_yard(p) or not w.available(p): continue
					var id = UNDER[_roll(p,UNDER.size())]
					if id=='萤光草' and not side: id='艾草'
					if id=='松茸' and (not data.cells.has(k) or data.cells[k].id!='松树'): id='香菇'
					if id=='香菇' and not data.cells.has(k): id='芒草'
					if id=='山葵' and not w.water.wet(p): id='蕨菜'
					if meadow and v%3!=0: id = '牧草' if j else '野谷穗'
					_put(p,_wild(id,3))

# Older saves can already have trees here. Only clear on request, never on load.
func yard_growth() -> Array:
	var keys = []
	var yard = preload('res://wild_build.gd').YARD
	for x in range(yard.position.x,yard.end.x):
		for z in range(yard.position.y,yard.end.y):
			var k = Vector3i(x,0,z)
			if k in data.cells and data.cells[k].type!='田': keys.append(k)
	return keys

func clear_yard(w) -> String:
	for k in yard_growth():
		_remove(k)
		w.dirty(k)
	return '已清除试建场内的树木和草丛'

func occupied(_w,k:Vector3i)->bool: return data.cells.has(k) or data.drops.has(k)
func blocks(w,p:Vector2,k=w.key(p))->bool:
	var r = data.cells.get(k)
	return r != null and r.type=='树' and (r.age<0 or r.age>=5) and w.pos(k).distance_squared_to(p)<(.27 if r.id=='御神木' else .15)

func _bloom(w,r)->bool:
	if r.type=='田': return Field.blooming(r)
	return Forest.blooming(r,w.season,w.hour)

func habitat(k:Vector3i,kind:String,radius:float=4.0):
	if not host: return null
	var w = host.get_ref(); var nearest = null; var best = radius*radius+.001
	var e = ceili(radius); var lo = _sector(k-Vector3i(e,0,e)); var hi = _sector(k+Vector3i(e,0,e))
	for cx in range(lo.x,hi.x+1):
		for cz in range(lo.z,hi.z+1):
			for p in chunks.get(Vector3i(cx,k.y,cz),{}):
				var dist = k.distance_squared_to(p)
				if dist>=best: continue
				var r = data.cells.get(p)
				if r==null: continue
				match kind:
					'草地':
						if r.type!='草' or r.age<2 or r.id not in ['牧草','杂草','芒草']: continue
					'树木':
						if r.type!='树' or r.age<10: continue
					'花':
						if not _bloom(w,r): continue
					'作物':
						if r.type!='田' or r.id=='': continue
					_: continue
				nearest=p; best=dist
	return nearest

func flowers(k)->bool: return habitat(k,'花',3)!=null
func graze(k)->bool:
	var p = habitat(k,'草地',1.5)
	if p==null: return false
	data.cells[p].age=0; host.get_ref().dirty(p); return true

func raid(k)->bool:
	var p = habitat(k,'作物',1.5)
	if p==null: return false
	var w = host.get_ref()
	if w.beasts.protected_crop(p): return false
	var r=data.cells[p]
	if r.age<2: r.id=''; r.age=0
	else: r.age-=2
	w.dirty(); return true

func _room(w,k,radius)->bool:
	for dx in range(-radius,radius+1):
		for dz in range(-radius,radius+1):
			var p=k+Vector3i(dx,0,dz)
			if p==k: continue
			var r=data.cells.get(p)
			if (r!=null and r.type=='树') or w.build.occupied(w,p): return false
	return true

func bury(k)->bool:
	if not host: return false
	var w=host.get_ref()
	if not w.available(k) or w.water.paddy(k) or not _seed_space(w,k,{}): return false
	_put(k,_tree('橡树',0)); w.dirty(k); return true

func day(w):
	var add = {}
	for k in data.cells:
		var r=data.cells[k]; var v = _roll(k,1009,w.days)
		if r.type=='田':
			var flooded = w.water.wet(k)
			if flooded or w.weather=='雨': r.water=3 if k.y==0 and '东月井' in w.town.precinct.seals else 2
			if not r.id:
				if Field.fallow(r) and not w.water.paddy(k) and not w.trials.reserved(k): add[k]=_wild('杂草',1)
			elif Field.begin_growth(r,w.season,flooded):
				var fish = Field.crops[r.id].habit=='稻' and w.water.rice_fish(k)
				var infestation = v%17==0
				var guarded = not fish and (r.pest or infestation) and w.beasts.protected_crop(k)
				var pollen = not r.poll and (not r.pest or fish or guarded) and Field.blooming(r) and w.beasts.pollinated(k)
				Field.grow(r,fish,guarded,pollen,infestation)
			r.water=maxi(0,r.water-1)
		elif r.type=='树':
			if Forest.needs_space(r) and not _room(w,k,2): continue
			var pollen = Forest.trees[r.id].orchard and not r.get('poll',false) and _bloom(w,r) and w.beasts.pollinated(k)
			match Forest.grow_tree(r,w.season,w.weather=='雨',bool(k.y),pollen,w.days,v):
				Forest.Event.REGROWN: add[k]=_tree(r.id,10)
				Forest.Event.MUSHROOM: _spread(w,k,'香菇',v,add)
				Forest.Event.SPREAD: _spread(w,k,r.id,v,add)
		elif Forest.grow_grass(r,w.season,bool(k.y),v): _spread(w,k,r.id,v,add)
	for k in add: _put(k,add[k])
	w.dirty()

func _quality(r)->int: return Field.quality(r)

func _rotation(r,id)->int: return Field.rotation(r,id)

func _soil_note(r)->String:
	var soil=r.get('soil',2)
	var note='地力 %d/4'%soil
	if r.id:
		note+=' · '+QUALITY[_quality(r)]+'预估'+(' · 已授粉' if r.poll else '')
		if r.get('symbiosis',false): note+=' · 稻鱼共生'
	elif r.get('previous',''): note+=' · 前茬'+r.previous+' · 休耕%d夜恢复'%(2-r.idle)
	return note

func _seed_space(w,p,add) -> bool:
	if w.trials.reserved(p) or w.build.in_yard(p) or p in data.cleared or Mountain.trail(p.x,p.z,3.2) or not _room(w,p,2): return false
	if w.town.precinct.active and p.y==int(w.other) and w.player.distance_squared_to(w.pos(p))<4: return false
	var sector=_sector(p)
	var count=0
	for cell in chunks.get(sector,{}):
		if cell in data.cells and data.cells[cell].type=='树': count+=1
	for other in add:
		if add[other].type!='树' or other in data.cells: continue
		if other.y==p.y and maxi(absi(other.x-p.x),absi(other.z-p.z))<=2: return false
		if _sector(other)==sector: count+=1
	return count<9

func _spread(w,k,id,v,add):
	var is_tree=TREES.has(id); var p=k+DIRECTIONS[v%4]*(3 if is_tree else 1)
	if w.trials.reserved(p) or w.build.in_yard(p) or chunks.get(_sector(p),{}).size()>=42 or not w.available(p) or add.has(p) or w.water.paddy(p): return
	if is_tree and not _seed_space(w,p,add): return
	if id in ['苔藓','山葵','紫阳花','香菇','松茸'] and w.weather!='雨' and not w.water.wet(p): return
	if id=='藤蔓' and habitat(p,'树木',3)==null and not w.build.near(p,'石墙',2): return
	add[p]=_tree(id,0) if is_tree else _wild(id,0)

func draw(w,a,c:Vector2i):
	for k in chunks.get(Vector3i(c.x,int(w.other),c.y),{}):
		var y=w.height(k); var r=data.cells.get(k); var v=_roll(k,37)
		if r!=null:
			if r.type=='树':
				if not moving.has(k) or r.age<0: Paint.tree(a,k.x,y,k.z,r,k.y,w.season,v)
				if r.get('net',false):
					for i in 5:
						a.box(k.x-.6+i*.3,y+1.95,k.z,.024,.024,1.4,'abc0b6')
						a.box(k.x,y+1.95,k.z-.6+i*.3,1.4,.024,.024,'abc0b6')
			elif r.type=='草': Paint.wild(a,k,y,r,w.season,v)
			else:
				Paint.plot(a,k,y,r,CROPS.get(r.id,[]))
				if r.id:
					a.box(k.x-.39,y+.23,k.z+.36,.032,.4,.032,'8c6641')
					a.box(k.x-.39,y+.41,k.z+.36,.17,.11,.05,['b89b74','87cf92','ffd454'][_quality(r)])
					if r.poll: a.box(k.x-.39,y+.52,k.z+.36,.07,.07,.07,'ffb9ce')
		if data.drops.has(k): Paint.bundle(a,k,y,data.drops[k],r!=null)
	Paint.flush(a)

func _motion(w,k,r,fall):
	if not is_instance_valid(w.layer) or not w.layer.is_inside_tree(): return
	if moving.has(k) and is_instance_valid(moving[k]): moving[k].queue_free()
	var obj=Art.new(); moving[k]=obj; w.layer.add_child(obj)
	obj.sight=w.town.world.sight; obj.cube=w.town.world.cube
	obj.position=Vector3(k.x,w.height(k),k.z)
	var v=_roll(k,37); Paint.tree(obj,0,0,0,r,k.y,w.season,v)
	Paint.flush(obj)
	obj.finish()
	var chips=Art.new(); chips.sight=obj.sight; chips.cube=obj.cube
	w.layer.add_child(chips); chips.position=obj.position+Vector3.UP*.65
	for j in 6:
		chips.box(cos(j)*.32,.04*j,sin(j)*.27,.075,.045,.08,'ddbb8d' if j%2 else 'bf945c')
	chips.finish()
	var scatter=chips.create_tween().set_parallel(true)
	scatter.tween_property(chips,'scale',Vector3(1.8,1.2,1.8),.31)
	scatter.tween_property(chips,'position:y',obj.position.y,.31).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_IN)
	scatter.chain().tween_callback(chips.queue_free)
	var dir:Vector2=w.pos(k)-w.player
	if dir.length_squared()<.01: dir=Vector2.RIGHT
	dir=dir.normalized(); var target=Vector3(dir.y,0,-dir.x)*(1.42 if fall else .065)
	var tween=obj.create_tween(); tween.tween_property(obj,'rotation',target,.52 if fall else .09).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_IN)
	if not fall: tween.tween_property(obj,'rotation',Vector3.ZERO,.12)
	tween.tween_callback(func():
		if moving.get(k)==obj: moving.erase(k); w.dirty(k)
		obj.queue_free())

func _nearby(w):
	var target=w.target()
	if occupied(w,target): return target
	var nearest=null; var best=2.1*2.1
	var at=w.key(w.player)
	for dx in range(-2,3):
		for dz in range(-2,3):
			var p=at+Vector3i(dx,0,dz)
			if not occupied(w,p): continue
			var d=w.pos(p).distance_squared_to(w.player)
			if d<best: best=d; nearest=p
	return nearest

func quick_action(w,k,c) -> String:
	var item = w.held
	if k in data.drops: return ''
	var r = data.cells.get(k)
	if not r:
		if item.ends_with('锄'):
			c.quick = _hoe.bind(w,k)
			return '开垦面前空地'
		if item in seed_crops:
			c.quick = _sow.bind(w,k,seed_crops[item])
			return '播种前先用锄开畦'
		if item.ends_with('根株') or item=='菌棒' or SEEDS.find_key(item)!=null:
			c.quick = _plant.bind(w,k,item)
			return '种下 '+item
	elif r.type=='田':
		if item in seed_crops:
			c.quick = _sow.bind(w,k,seed_crops[item])
			return '播种 · '+seed_crops[item] if not r.id else '已有作物 · '+r.id
		if item in ['水壶','水桶','清水'] and not w.water.paddy(k):
			c.quick = _water.bind(w,k)
			return '浇水 · '+_name(r)+' · 清水×1'
		if item in ['肥料','粪肥']:
			c.quick = _feed.bind(w,k,item)
			return '施用'+item+' · '+_name(r)
		if Field.ripe(r) and (not item or item.ends_with('镰刀')):
			c.quick = _harvest.bind(w,k)
			return '收获 · '+r.id
		if not item and r.pest:
			c.quick = _weed.bind(w,k)
			return '捉虫 · '+r.id
	elif r.type=='树' and item.ends_with('斧') and r.id!='御神木' and r.age>=5:
		c.quick = _chop.bind(w,k)
		return '挥斧 · %s %d/4'%[r.id,r.health]
	elif r.type=='草' and item.ends_with('镰刀'):
		c.quick = _cut.bind(w,k)
		return '割除 · '+r.id
	elif not item and ((r.type=='树' and r.age>=10 and r.stock>0) or (r.type=='草' and r.age>=2)):
		c.quick = _gather.bind(w,k)
		return '采摘 · '+r.id
	return ''

func prompt(w)->String:
	var k=_nearby(w)
	if k==null: return ''
	if data.drops.has(k): return '拾取 · '+_bundle_text(k)
	return '照料 · '+_name(data.cells[k])

func interact(w)->bool:
	var k=_nearby(w)
	if k==null: return false
	if data.drops.has(k): w.say(_collect(w,k))
	else: _cell_menu(w,k)
	return true

func _bundle_text(k):
	var parts=PackedStringArray()
	for id in data.drops[k]: parts.append('%s×%d'%[id,data.drops[k][id]])
	return ' · '.join(parts)

func _collect(w,k)->String:
	if not data.drops.has(k): return '地上已拾净。'
	w.animate_tool('gather',k)
	var things=data.drops[k]
	for id in things: w.give(id,things[id])
	var summary=_bundle_text(k)
	data.drops.erase(k); _trim(k); w.dirty(k); return '拾得：'+summary

func _name(r):
	if r.type=='田':
		if r.id=='': return '空畦'
		var crop = Field.crops[r.id]
		if crop.habit=='稻' and not r.pest:
			return r.id+' · '+['返青','分蘖','拔节','孕穗','抽穗','灌浆','成熟待割'][mini(6,r.age)]
		return '%s · %s' % [r.id,'可收成' if Field.ripe(r) else ('虫害' if r.pest else '生长 %d/%d'%[r.age,crop.days])]
	if r.type=='草': return r.id+(' · 再生中' if r.age<2 else '')
	if r.age>=10 and r.stock==0: return r.id+' · 已采净'
	return r.id+' · '+('树桩' if r.age<0 else ('种芽' if r.age<2 else ('幼苗' if r.age<5 else ('小树' if r.age<10 else ('古树' if r.age>=45 else '成树')))))

func menu(w):
	var k=w.target()
	var choices={}
	var near=_nearby(w)
	if near!=null and (near!=k or data.drops.has(near)): choices['身旁 · '+('拾取 '+_bundle_text(near) if data.drops.has(near) else _name(data.cells[near]))]=_open.bind(w,near)
	if data.cells.has(k): choices['面前 · '+_name(data.cells[k])]=_cell_menu.bind(w,k)
	elif w.available(k):
		choices['锄地 · 开一畦田']=_hoe.bind(w,k)
		if data.has('root'): choices['移栽 · '+data.root.id]=_replant.bind(w,k)
		if w.tool('锄')>=2: choices['连片开垦 · 跳过已有植被和设施']=_batch.bind(w,k,false)
		for id in w.items:
			if w.count(id)>0 and (SEEDS.find_key(id)!=null or id.ends_with('根株') or id=='菌棒'):
				choices['种下 · '+id]=_plant.bind(w,k,id)
	choices['山林手册 · 采集与耕作']=_guide.bind(w)
	w.menu('山林与田畴 · 面前 %d, %d'%[k.x,k.z],choices,menu.bind(w))

func _guide(w):
	var options={}
	for id in CROPS:
		var crop=Field.crops[id]; var note='· 搭架' if crop.trellis else ('· 湿水田' if crop.aquatic() else '')
		options['%s　%s　%d 天 %s'%[id,crop.seasons,crop.days,note]]=Callable()
	options['轮作增地力，连作减地力，豆类养地，休耕两夜复原']=Callable()
	options['地力＋种级＋授粉／稻鱼－缺水虫害：3 优良，5 特级']=Callable()
	options['选育少收一件，优良以上可使种级升一档']=Callable()
	options['稻束 → 晒架脱粒、晒稻谷 → 磨坊碾米；水稻也可磨糠']=Callable()
	w.menu('野谷穗可采种 · 稻种泡水育秧 · 晒架脱粒',options)

func _open(w,k):
	if data.drops.has(k): return _collect(w,k)
	_cell_menu(w,k)
	return ''

func _cell_menu(w,k):
	var r=data.cells.get(k)
	if r==null: menu(w); return
	var opts={}; var detail=''
	if r.type=='树':
		if r.age<0:
			opts['保留树根 · %d 天后发芽'%(2-r.rest)]=w.say.bind('保留树根，六天后恢复成树。')
			opts['挖除树根 · 铲 · 不再自然生长']=_dig.bind(w,k)
		elif r.rest>0:
			opts['继续生长 · %d 天后成树'%(6-r.rest)]=w.say.bind('树根正在恢复。')
			opts['挖除树根 · 铲 · 不再自然生长']=_dig.bind(w,k)
		else:
			detail=' · 树势 %d/4'%r.health
			if r.age>=10:
				var harvest=Forest.trees[r.id].produce(w.season)
				opts['采集 · '+harvest+' / '+SEEDS[r.id]]=_gather.bind(w,k)
			if r.id in ORCHARD:
				detail+=' · '+('花期' if _bloom(w,r) else Forest.trees[r.id].seasons+'季结果')+(' · 已授粉' if r.get('poll',false) else '')
				opts['带根移起 · 石铲 · 到空地移栽']=_lift.bind(w,k)
				if r.age>=10:
					opts['果园管理 · 修枝 / 嫁接 / 防鸟网']=_orchard.bind(w,k)
			if r.age<5: opts['移起幼苗 · 铲']=_dig.bind(w,k)
			if r.id!='御神木' and r.age>=5: opts['挥斧']=_chop.bind(w,k)
	elif r.type=='草':
		opts['采摘 / 留种']=_gather.bind(w,k); opts['带土移植 · 铲']=_dig.bind(w,k); opts['清理草丛 · 镰刀']=_cut.bind(w,k)
	else:
		detail=' · %s · '%['湿润' if (w.water.wet(k) or (not w.water.paddy(k) and r.water)) else '缺水']+_soil_note(r)
		if w.water.paddy(k):
			opts['排水收割 · 断水过夜鱼会死亡' if w.water.wet(k) else '开闸引水']=w.water._toggle.bind(w,k)
			if w.water.pond(k): opts['稻田养鱼 · 鱼讯与投喂']=w.water._fish_menu.bind(w,k)
			if w.water.pond(k): opts['排水前捕捞 · 渔网']=w.water._cast.bind(w,k,'渔网')
			for rice in ['稻秧','灵稻秧']:
				if rice=='稻秧' or k.y: opts['浸种 · '+rice+'×3 · 种子×2 清水×1']=w.forge.craft.bind(w,w.forge.sources[rice][0])
		if not w.water.paddy(k): opts['浇水 · 清水×1']=_water.bind(w,k)
		opts['施肥 · 余%d天'%r.fert]=_feed.bind(w,k)
		if r.id=='':
			if not r.rack: opts['扎藤架 · 木棍×2 绳子×1']=_rack.bind(w,k)
			for id in CROPS:
				var seed_id=Field.crops[id].seed_id()
				if w.count(seed_id)>0:
					var rotation=['连作 −1','','轮作 +1'][_rotation(r,id)+1]
					opts['栽种 · '+QUALITY[grade(w,seed_id)]+seed_id+' '+rotation]=_sow.bind(w,k,id)
		else:
			if r.pest: opts['捉去菜虫']=_weed.bind(w,k)
			opts['收成 · '+r.id]=_harvest.bind(w,k)
			if Field.ripe(r) and _quality(r)>r.get('line',0): opts['选育 · 少收一件，种级提高一档']=_harvest.bind(w,k,true)
			if w.tool('镰刀')>=2: opts['连片收割 · 只收成熟作物']=_batch.bind(w,k,true)
		opts['翻除农畦 · 锄']=_clear.bind(w,k)
	w.menu(_name(r)+detail,opts,_cell_menu.bind(w,k))

func _gather(w,k)->String:
	var r=data.cells.get(k)
	if r==null or r.type=='田': return '这里已经采空。'
	if r.type=='树':
		if r.age<10 or r.stock<=0: return '树上尚没有可以采下的东西。'
		var tree=Forest.trees[r.id]
		var pollen=tree.orchard and w.season in tree.seasons and not r.get('poll',false) and w.beasts.pollinated(k)
		var result=Forest.gather(r,w.season,pollen,k.y==0 and '西风铃' in w.town.precinct.seals)
		w.animate_tool('gather',k)
		award(w,result.item,result.amount,result.grade); w.give(tree.seed)
		if r.id=='御神木': w.give('灵木')
		w.dirty(); return '拾得 %s%s×%d，留下了树种。'%[QUALITY[result.grade],result.item,result.amount]
	if r.age<2: return '刚萌芽，等它长好再采。'
	if BLOOMS.has(r.id) and not _bloom(w,r): return '还没开花 · '+BLOOMS[r.id]+('夜间可采' if r.id=='萤光草' else '可采')
	w.animate_tool('gather',k)
	var id=r.id; r.age=0
	if id=='野谷穗':
		var index=_roll(k,_ordinary.size())
		var crop=_spirit[index%_spirit.size()] if k.y and index%3==0 and _spirit else _ordinary[index]
		w.give(crop+'种子',3); w.dirty(); return '从野谷穗中选出 '+crop+'种子×3。'
	w.give(id,2)
	if id in BLOOMS: w.give('花瓣')
	if id in ['牧草','芒草']: w.give('杂草')
	w.give(id+'根株'); w.dirty(); return '采得 '+id+'，另留一株供繁殖。'

func _orchard(w,k):
	var r=data.cells[k]
	var opts={}
	if not r.get('pruned',false): opts['修枝 · 剪毛剪或镰刀 · 催果提质']=_prune.bind(w,k)
	opts['取下防鸟网' if r.get('net',false) else '覆盖防鸟网 · 渔网×1']=_net.bind(w,k)
	for id in ORCHARD:
		if id!=r.id: opts['换种嫁接 · '+SEEDS[id]+'＋绳子 · 缓苗两天']=_graft.bind(w,k,id)
	w.menu('%s · 存果 %d · %s'%[r.id,r.stock,'已修枝' if r.get('pruned',false) else '未修枝'],opts,_cell_menu.bind(w,k))

func _prune(w,k)->String:
	var r=data.cells[k]
	if r.age<10 or r.get('pruned',false): return '暂不需要修枝。'
	if w.count('剪毛剪'): w.animate_tool('shears',k)
	elif not w.use_tool('镰刀',0,k): return '需要剪毛剪或镰刀。'
	r.pruned=true; w.give('树枝'); w.dirty(k)
	return '已剪下弱枝，下一批果实加快生长、品质提高。'

func _net(w,k)->String:
	var r=data.cells[k]
	if r.erase('net'): w.give('渔网')
	elif w.take('渔网'): r.net=true
	else: return '需要一张渔网。'
	w.animate_tool('net',k)
	w.dirty(k); return '已架网防鸟。' if r.has('net') else '已收回渔网。'

func _graft(w,k,id)->String:
	var r=data.cells[k]
	if r.age<10 or r.id==id or id not in ORCHARD: return '需要另一种果树的成树。'
	if not _room(w,k,2): return '先腾出树冠周围两格空间。'
	if not w.pay({SEEDS[id]:1,'绳子':1}): return '需要'+SEEDS[id]+'与绳子各一。'
	r.id=id; r.age=8; r.stock=0; r.poll=false; r.pruned=true
	w.dirty(k); return '已换接为'+id+'，非冬季缓苗两天。'

func _lift(w,k)->String:
	if data.has('root'): return '请先在空地栽下手中的'+data.root.id
	var r=data.cells[k]
	if r.id not in ORCHARD or r.age<0 or r.rest: return '仅可移栽有根的果树。'
	if not w.use_tool('铲',1,k): return '带根移栽需要石铲。'
	data.root=r; _remove(k); w.dirty(k)
	return '已起树，面向两格内没有邻树与建筑的空地，从山林菜单移栽。'

func _replant(w,k)->String:
	if not data.has('root'): return '没有待移栽的果树。'
	if not w.available(k) or w.water.paddy(k) or not _room(w,k,2) or w.key(w.player)==k: return '请选择离树和建筑两格以外的旱地。'
	_put(k,data.root); data.erase('root'); w.dirty(k)
	return '移栽完成，树龄与果实保留。'

func _dig(w,k)->String:
	var r=data.cells.get(k)
	if r==null or r.type=='田' or (r.type=='树' and r.age>=5 and not r.rest): return '这里没有可移起的根。'
	if not w.use_tool('铲',0,k): return '需要一把铲。'
	if r.type=='树' and (r.age<0 or r.rest>0):
		data.cleared[k]=true
		w.give('原木')
	else: w.give(SEEDS[r.id] if r.type=='树' else r.id+'根株')
	_remove(k); w.dirty(); return '根已挖起，这块土地空出来了。'

func _cut(w,k)->String:
	var r=data.cells.get(k)
	if r==null or r.type!='草': return '此处没有草丛。'
	if not w.use_tool('镰刀',0,k): return '清草需要镰刀；也可用铲带根移走。'
	if r.age>=2: w.give(r.id if r.id!='野谷穗' else '稻草'); w.give('杂草')
	_remove(k); w.dirty(); return '已割净草根。'

func _chop(w,k)->String:
	var r=data.cells.get(k)
	if r==null or r.type!='树' or r.age<0: return '这里只剩树桩。'
	if r.id=='御神木': return '神木不可砍伐，只可收取落枝。'
	if r.rest>0: return '树根还在恢复，%d 天后可砍伐。'%(6-r.rest)
	var power=w.tool('斧')
	if r.age<5: return '幼苗太小，用铲子把它移起。'
	if not w.use_tool('斧',0,k): return '随身手作 · 石斧需要 '+w.text(w.forge.sources['石斧'][0][2])
	r.health-=maxi(1,1+power)
	if r.health>0: _motion(w,k,r,false); w.dirty(k); return '木屑纷落 · 树势 %d/4'%r.health
	_motion(w,k,r,true)
	var n=3 if r.age<10 else (7 if r.age>=45 else 5)
	var items={'树枝':2,'树叶':2}; items['竹材' if r.id=='竹子' else '原木']=n; items[SEEDS[r.id]]=1
	if r.erase('net'): items['渔网']=1
	_drop(k,items); r.age=-1; r.rest=0; w.dirty(k); return '树倒下了。靠近树桩拾起木料与种子。'

func _plant(w,k,item)->String:
	if not w.available(k): return '这块地已有别的东西。'
	if w.water.paddy(k): return '水田里只能栽植水生作物。'
	var id=SEEDS.find_key(item); var tree=id!=null
	if not tree: id='香菇' if item=='菌棒' else item.left(-2)
	if not tree and id not in UNDER: return '不是可种下的根株。'
	if id=='萤光草' and not k.y: return '萤光草只在里山生长。'
	if tree and not _room(w,k,2): return '树冠需要两格净空，避开墙壁和邻树。'
	if not w.take(item): return '没有 '+item
	w.animate_tool('sow',k)
	_put(k,_tree(id,0) if tree else _wild(id,1))
	w.dirty(k)
	if id=='御神木':
		var mirror = Vector3i(k.x,1-k.y,k.z)
		if w.available(mirror) and not w.water.paddy(mirror) and _room(w,mirror,2):
			_put(mirror,_tree(id,0))
			return '灵木在表里两座山上同时萌芽。'
	return '种下 '+id

func _batch(w,k,reap:bool)->String:
	var tool='镰刀' if reap else '锄'
	var radius=2 if w.tool(tool)==3 else 1
	var changed=0
	for x in range(-radius,radius+1):
		for z in range(-radius,radius+1):
			var p=k+Vector3i(x,0,z)
			if w.tool(tool)<2: break
			if absf(w.height(k)-w.height(p))>1: continue
			if reap:
				var r=_plot(p)
				if not r or not Field.ripe(r): continue
				if Field.crops[r.id].habit=='稻' and w.water.wet(p): continue
				w.use_tool(tool,2,k)
				_harvest(w,p,false,true)
			else:
				if not w.available(p): continue
				_hoe(w,p,k)
			changed+=1
	return ('收割' if reap else '开垦')+' %d 畦'%changed

func _hoe(w,k,aim=k)->String:
	if not w.available(k): return '先腾出这块地。'
	if not w.use_tool('锄',0,aim): return '先制作一把锄。'
	_put(k,_field()); w.dirty(k); return '翻出了新畦，可浇水、施肥、播种。'

func _plot(k):
	var r=data.cells.get(k)
	return r if r!=null and r.type=='田' else null

func _water(w,k)->String:
	if _plot(k)==null: return '这里没有田畦。'
	if not w.take('清水'): return '到水源取些清水。'
	var radius=int(w.count('水壶')>0)
	w.animate_tool('pour' if w.held=='水桶' or (not radius and w.count('水桶')) else 'water',k)
	for x in range(-radius,radius+1):
		for z in range(-radius,radius+1):
			var r=_plot(k+Vector3i(x,0,z))
			if r!=null: r.water=3 if k.y==0 and '东月井' in w.town.precinct.seals else 2
	w.dirty(); return '水已浸入土里。'

func _feed(w,k,item='')->String:
	var r=_plot(k)
	if r==null or r.fert>=3: return '这块地不需要再施肥。'
	if not item: item='肥料' if w.count('肥料') else '粪肥'
	if not w.take(item): return '需要肥料或粪肥。'
	w.animate_tool('sow',k)
	Field.fertilize(r)
	w.dirty(); return '地力 %d/4，促进三天生长。'%r.soil

func _rack(w,k)->String:
	var r=_plot(k)
	if r==null or r.rack: return '这里不能搭架。'
	if not w.pay({'木棍':2,'绳子':1}): return '需要木棍×2、绳子×1。'
	w.animate_tool('hammer',k)
	r.rack=true; w.dirty(); return '藤架已经扎牢。'

func _sow(w,k,id)->String:
	var r=_plot(k); var crop=Field.crops[id]
	if r==null or r.id!='': return '需要一块空田。'
	if not crop.suitable(w.season): return '%s 适合%s季播种。'%[id,crop.seasons]
	if crop.spirit_only and not k.y: return '这种种子只在里山发芽。'
	if crop.trellis and not r.rack: return '先扎藤架。'
	if crop.aquatic():
		if not (w.water.paddy(k) and w.water.wet(k)): return '需要引水后的水田。'
	elif w.water.paddy(k): return '旱地作物不能栽进水田。'
	var seed_id=crop.seed_id()
	var quality=grade(w,seed_id)
	if not w.take(seed_id): return '没有 '+seed_id
	w.animate_tool('sow',k)
	Field.sow(r,id,quality)
	w.dirty(); return '种下 '+id

func _weed(w,k)->String:
	var r=_plot(k)
	if r==null or not r.pest: return '没有发现害虫。'
	w.animate_tool('reach',k)
	r.pest=false; w.dirty(); return '叶背的虫已捉净。'

func _harvest(w,k,select=false,batch=false)->String:
	var r=_plot(k)
	if r==null or r.id=='': return '田中没有作物。'
	if not Field.ripe(r): return '还没有成熟。'
	if Field.crops[r.id].habit=='稻' and w.water.wet(k): return '稻穗已黄，先关闭水闸或截断水路排水。'
	var result=Field.harvest(r,select)
	if not result: return '品质尚不足以选育更高一级的种子。'
	if not batch: w.animate_tool('sickle' if w.held.ends_with('镰刀') else 'harvest',k)
	award(w,result.item,result.amount,result.grade); award(w,result.seed,2,result.line)
	if result.straw: w.give('稻草',2)
	w.dirty(k); return '收获 %s%s×%d，另存两份%s种子。'%[QUALITY[result.grade],result.item,result.amount,QUALITY[result.line]]

func _clear(w,k)->String:
	var r=_plot(k)
	if r==null: return '这里不是农畦。'
	if not w.use_tool('锄',0,k): return '需要锄头。'
	if r.rack: w.give('木棍',2)
	_remove(k); w.dirty(); return '农畦已翻平。'
