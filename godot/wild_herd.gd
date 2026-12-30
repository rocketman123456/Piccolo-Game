extends 'res://wild_insects.gd'

const FOOD = {
	'鸡':['小麦种子','小麦','大米','米糠','蚯蚓'],'鸭':['小麦种子','水稻','大米','米糠','蚯蚓'],'牛':['牧草','小麦'],'羊':['牧草','小麦'],'山羊':['牧草','杂草','树枝'],'猪':['胡萝卜','红薯','橡果'],'兔子':['胡萝卜','牧草','杂草'],'马':['苹果','胡萝卜','牧草'],'狗':['生肉','鱼','鸡蛋'],'猫':['鱼','生肉'],
	'鹿':['苹果','牧草'],'狐狸':['鸡蛋','生肉'],'狸猫':['苹果','橡果'],'野猪':['红薯','橡果'],'松鼠':['橡果','栗子'],'猴子':['苹果','柿子'],'乌鸦':['小麦种子','大米'],'麻雀':['小麦种子','大米'],'猫头鹰':['鱼','生肉'],'青蛙':['蟋蟀','蚯蚓']}
const HOMES = {'鸡':'鸡舍','鸭':'鸡舍','牛':'牛棚','羊':'牛棚','山羊':'牛棚','猪':'牛棚','兔子':'鸡舍','马':'马厩','狗':'宠物窝','猫':'宠物窝'}
const PRODUCE = {'牛':'牛奶','山羊':'羊奶','羊':'羊毛','兔子':'兔毛','鸡':'鸡蛋','鸭':'鸭蛋'}
const GRAZERS = ['牛','羊','山羊','鹿','兔子','马']
const RAIDERS = ['野猪','猴子','乌鸦','麻雀','兔子','鹿']
const NIGHT = ['狐狸','狸猫','猫头鹰','野猪']
const THREATS = ['野猪','猴子','乌鸦','麻雀','兔子','鹿','狐狸']
const FLIERS = ['乌鸦','麻雀','猫头鹰']
const PETS = ['狗','猫']
const GUARDS = {'狗':7,'猫':4,'鸭':3,'青蛙':2,'猫头鹰':4}
const SPIRIT = {'狐狸':'白狐','鹿':'灵鹿','猫头鹰':'月鸮','兔子':'玉兔','青蛙':'玉蛙'}
const START = [Vector2(3,7),Vector2(6,10),Vector2(-7,13),Vector2(10,15),Vector2(-11,18),Vector2(15,12),Vector2(5,16),Vector2(-13,8),Vector2(-4,9),Vector2(8,6)]
const TEMPER = ['胆小','温和','大胆']
var near_ids := []
var near_bugs := []
var scan_time := 0.0

func seed(w):
	data = {serial=0,herd={},bugs={},pollen={},hives={},album={},box={},ride=0,stations={}}
	host = weakref(w)
	for side in 2:
		var i = 0
		for kind in FOOD:
			var p = START[i] if i<10 else Vector2.RIGHT.rotated(i*2.4)*(19+(i%4)*4)+Vector2(0,4)
			if side and kind in ['狐狸','鹿']: p = Vector2(4 if kind=='狐狸' else -6,9)
			var count = 2 if kind in HOMES or kind in ['鹿','麻雀'] else 1
			for j in count:
				_spawn(w,kind,side,p+Vector2(j*1.8,0))
			i += 1
		for j in 28:
			var p = Vector2((j*43+side*7)%138-69,(j*79+11)%136-68)
			_spawn(w,FOOD.keys()[10+j%10],side,p)
	_insects(w)

func _spawn(w,kind: String,side: int,p: Vector2,pen=null):
	var found = false
	var count = 256 if pen==null else pen.area.get_area()
	var width = 0
	var offset = 0
	if pen!=null:
		width = pen.area.size.x
		var start = Vector2i(p.round())-pen.area.position
		offset = start.y*width+start.x
	for i in count:
		var q: Vector2
		if pen==null:
			q = (p+Vector2.RIGHT.rotated(i*2.4)*sqrt(i)).round()
		else:
			var index = posmod(offset+i,count)
			q = Vector2(pen.area.position+Vector2i(index%width,floori(float(index)/width)))
		var k = Vector3i(q.x,side,q.y)
		if not w.available(k) or not w.walkable(q,bool(side)): continue
		var crowded = false
		for animal in data.herd.values():
			if animal.side==side and animal.p.round()==q:
				crowded = true
				break
		if crowded: continue
		found = true
		p = q
		break
	if not found: return null
	data.serial += 1
	var n = data.serial
	var a = {id=n,kind=kind,side=side,p=p,goal=p,home=p,face=Vector2.DOWN,state='休息',name='',age=6+n%12,health=100,food=58+n%25,
		trust=0,owned=false,mode='放养',radius=5,think=0.,fear=0.,fatigue=0.,pet=-1,water=-1,meal=-1,stock={},mate=0,due=-1,cooldown=0,mother=0,
		gene=posmod(hash(n),3),marks=posmod(hash(n*13),4),build=posmod(hash(n+7),3),pace=posmod(hash(n+53),3),yielding=n%2,temper=posmod(hash(n*31),3),cargo={},lead=false,raided=-1,rest=0.,shelter=null}
	data.herd[n] = a
	return a

func stock_trial(w,k: Vector3i) -> bool:
	if data.get('trial_stock',false): return false
	var plot = {area=Rect2i(k.x-2,k.z,5,2)}
	var pair = []
	for kind in ['鸡','牛']:
		var a = _spawn(w,kind,k.y,w.pos(k),plot)
		if a==null:
			for previous in pair: data.herd.erase(previous.id)
			data.serial -= pair.size()
			return false
		a.shelter = k+Vector3i(-2 if kind=='鸡' else 2,0,-1)
		a.home = w.pos(a.shelter)
		a.owned = true
		a.trust = 70
		a.food = 55
		pair.append(a)
	data.trial_stock = true
	scan_time = 0.
	return true

func _pasture(a):
	return data.pastures[a.pasture] if a.has('pasture') else null

func _inside(a,p: Vector2) -> bool:
	var pen = _pasture(a)
	return pen==null or pen.area.has_point(Vector2i(p.round()))

func _grazing(a) -> bool:
	return a.owned and a.mode=='放养' and a.has('pasture')

func _find_home(w,a):
	if not a.kind in HOMES: return null
	var area = _pasture(a).area if a.has('pasture') else Rect2i(Vector2i(a.p.round())-Vector2i(4,4),Vector2i(9,9))
	var best = INF if a.has('pasture') else 16.
	var found = null
	var kind = HOMES[a.kind]
	var sites = w.build.sites
	for x in range(area.position.x,area.end.x):
		for z in range(area.position.y,area.end.y):
			var k = Vector3i(x,a.side,z)
			if sites.get(k)!=kind: continue
			var d = a.p.distance_squared_to(w.pos(k))
			if d<=best:
				best = d
				found = k
	return found

func _house(w,a):
	if _sheltered(w,a): return
	a.shelter = _find_home(w,a)
	if a.shelter!=null: a.home = w.pos(a.shelter)

func _return_home(w,a,sleeping):
	if a.shelter!=null or a.get('home_check',-1.)<=w.minutes:
		_house(w,a)
		a.home_check = w.minutes+10.
	if a.p.distance_squared_to(a.home)>1.:
		_travel(w,a,a.home,'归巢',.6)
	else:
		_seek(a,a.p,'睡眠' if sleeping else '休息')

func reset(w):
	host = weakref(w)
	layer.reset()
	near_ids.clear()
	near_bugs.clear()
	scan_time = 0.0
	if data.ride and not riding(w): _dismount()

func riding(w) -> bool:
	return data.get('ride',0)!=0 and data.herd[data.ride].side==int(w.other) and not w.town.precinct.inside

func _dismount():
	var a = data.herd[data.ride]
	data.ride = 0
	a.mode = '等待'
	a.state = '休息'
	a.goal = a.p
	a.think = 0.

func _label(a) -> String:
	var kind = SPIRIT.get(a.kind,'灵'+a.kind) if a.side else a.kind
	return '%s%s · %s' % ['幼' if a.age<4 else ('老' if a.age>=90 else ''),kind,a.name if a.name else str(a.id)]

func _sheltered(w,a) -> bool:
	return a.shelter!=null and w.build.has_at(a.shelter,HOMES[a.kind])

func _healthy(a) -> bool:
	return a.health>=50 and a.food>=40 and a.age>=4 and a.fear<=0

func _store_quality(record,quality,n):
	if not quality or not n: return
	var grades = record.get_or_add('quality',{})
	grades[quality] = grades.get(quality,0)+n

func _award(w,id,n,grades):
	for q in grades:
		w.flora.award(w,id,grades[q],q)
		n -= grades[q]
	if n: w.give(id,n)

func _stock(a,id,n=1,quality=0):
	var before = a.stock.get(id,0)
	n = mini(12-before,n)
	a.stock[id] = before+n
	if quality and n: _store_quality(a.get_or_add('batches',{}).get_or_add(id,{}),quality,n)

func _quality(w,a) -> int:
	if a.food<60 or a.health<75 or a.water<maxi(0,w.days-1): return 0
	var rich = a.get('rich',-2)>=w.days-1
	if rich and a.trust>=80 and _sheltered(w,a) and a.pet>=maxi(0,w.days-1): return 2
	return int(rich or (a.trust>=70 and _sheltered(w,a)))

func _produce(w,a):
	if not a.owned or not _healthy(a): return
	var n = 1+int(a.yielding and a.trust>=80 and a.age<90)
	var sheltered = _sheltered(w,a) and a.p.distance_squared_to(a.home)<=1.
	var quality = _quality(w,a)
	var k = _key(a)
	if a.kind in HOMES and not a.kind in PETS: _stock(a,'粪肥',2 if a.kind=='猪' else 1)
	if w.weather in ['雨','雪'] and not sheltered: return
	match a.kind:
		'牛','山羊': _stock(a,PRODUCE[a.kind],n,quality)
		'鸡','鸭':
			_stock(a,PRODUCE[a.kind],n+int(w.build.near(k,'鸡窝',3.)),quality)
			if (w.days+a.id)%2==0: _stock(a,'羽毛')
		'羊','兔子':
			if (w.days+a.id)%3==0: _stock(a,PRODUCE[a.kind],n,quality)
		'猪':
			if w.season!='冬' and (w.days+a.id)%2==0: _stock(a,'香菇')
		'狗':
			if a.mode=='跟随': _stock(a,'树枝' if w.days%2 else '松脂')
		'狐狸','鹿':
			if a.side: _stock(a,'月露')

func _birth(w,a):
	var mate = data.herd[a.mate]
	var b = _spawn(w,a.kind,a.side,a.p+Vector2.RIGHT,_pasture(a))
	if b==null: return
	b.age = 0
	b.mother = a.id
	b.owned = true
	b.trust = 65
	b.home = a.home
	b.shelter = a.shelter
	b.radius = a.radius
	if a.has('pasture'): b.pasture = a.pasture
	for field in ['gene','marks','build','pace','yielding','temper']:
		b[field] = a[field] if posmod(hash(field+str(b.id)),2) else mate[field]
	a.due = -1
	a.mate = 0

func _station(w,a,drink: bool):
	if drink and a.water==w.days: return null
	if not drink and (a.food>=65 or a.meal==w.days): return null
	var best = INF
	var found = null
	for k in data.stations:
		var r = data.stations[k]
		if k.y!=a.side or not r.amount or (r.kind=='饮水槽')!=drink: continue
		if r.kind=='干草堆' and a.kind not in GRAZERS: continue
		if r.kind=='饲料槽' and a.kind not in HOMES: continue
		var p = w.pos(k)
		var distance = a.p.distance_squared_to(p)
		if distance>=best: continue
		if _grazing(a):
			if not _inside(a,p): continue
		elif distance>16: continue
		best = distance
		found = k
	return found

func _serve(w,a,k):
	var r = data.stations[k]
	r.amount -= 1
	if r.kind=='饮水槽':
		a.water = w.days
	else:
		a.meal = w.days
		a.food = mini(100,a.food+48)
		if r.has('quality'):
			var q = 2 if 2 in r.quality else 1
			a.rich = w.days
			r.quality[q] -= 1
			if not r.quality[q]: r.quality.erase(q)
			if r.quality.is_empty(): r.erase('quality')

func _travel(w,a,target: Vector2,state: String,stop: float):
	if a.state==state and a.get('destination')==target and a.p.distance_squared_to(a.goal)>.01: return
	_seek(a,target,state,stop)
	a.destination = target
	var probe = a.p
	while probe.distance_squared_to(a.goal)>.01:
		probe = probe.move_toward(a.goal,.4)
		if not w.blocked(probe): continue
		# Only route around obstacles on actual home/feed trips, never on random walks.
		var start = a.p.round()
		var queue = [start]
		var first = {start:start}
		var cursor = 0
		while cursor<queue.size() and cursor<400:
			var at = queue[cursor]
			cursor += 1
			if at!=start and at.distance_squared_to(target)<=1.:
				a.goal = first[at]
				return
			for dir in [Vector2.RIGHT,Vector2.DOWN,Vector2.LEFT,Vector2.UP]:
				var next = at+dir
				if next in first or not _inside(a,next) or w.blocked(next): continue
				first[next] = next if at==start else first[at]
				queue.append(next)
		break

func _seek_station(w,a) -> bool:
	for drink in [false,true]:
		var k = _station(w,a,drink)
		if k==null: continue
		if a.p.distance_squared_to(w.pos(k))>1.56:
			_travel(w,a,w.pos(k),'饮水' if drink else '觅食',.9)
		else:
			_serve(w,a,k)
			a.rest = 2.
			_seek(a,a.p,'进食')
		return true
	return false

func _overnight(w,a):
	# Resolve the previous day's rounds even when the ranch was off screen.
	if a.mode=='放养' and a.kind in HOMES:
		_house(w,a)
		var home = Vector3i(roundi(a.home.x),a.side,roundi(a.home.y))
		if _sheltered(w,a) or (_grazing(a) and not home in w.build.sites and w.walkable(a.home,bool(a.side))):
			a.p = a.home
			a.fear = 0.
			a.think = 0.
			_seek(a,a.p,'睡眠')
	if w.water.wet(_key(a)): a.water = w.days
	for drink in [false,true]:
		var stamp = 'water' if drink else 'meal'
		if a[stamp]==w.days-1 and w.days>0: continue
		var k = _station(w,a,drink)
		if k!=null:
			_serve(w,a,k)
			a[stamp] = maxi(0,w.days-1)
			if not drink and a.get('rich')==w.days: a.rich = a.meal

func day(w):
	_insect_day(w)
	for k in data.stations.keys():
		var r = data.stations[k]
		if not w.build.has_at(k,r.kind): data.stations.erase(k)
		elif r.kind=='饮水槽' and (w.weather=='雨' or w.water.wet(k)): r.amount = 12
	for a in data.herd.values():
		a.age += 1
		if a.owned: _overnight(w,a)
		var k = _key(a)
		if not a.owned and a.kind not in GRAZERS:
			a.food = mini(100,a.food+(20 if w.season=='冬' else 32))
		if a.food<50 and a.kind in GRAZERS and w.season!='冬' and w.flora.graze(k): a.food += 38
		if not a.owned and a.kind in RAIDERS and a.raided<w.days-1 and w.flora.raid(k):
			a.food = 90
			a.raided = w.days
		if a.kind=='松鼠' and w.season=='秋' and (a.id+w.days)%3==0:
			w.flora.bury(k+Vector3i.RIGHT)
		if not a.owned and a.kind in ['松鼠','猴子','猫头鹰','鹿'] and w.flora.habitat(k,'树木',5)==null:
			var tree = w.flora.habitat(k,'树木',16)
			if tree!=null: a.home = w.pos(tree)
		var cold = w.season=='冬' and not (_sheltered(w,a) and a.p.distance_squared_to(a.home)<=1.)
		var hungry = a.food<25
		a.health = clampi(a.health+(-14 if hungry else (8 if a.water>=w.days-1 else 3))-int(cold)*4,10,100)
		if hungry: a.trust = maxi(0,a.trust-6)
		if a.due>=0 and a.due<=w.days and _healthy(a): _birth(w,a)
		_produce(w,a)
		var ration = 17 if a.owned and not a.side and '北祭坛' in w.town.precinct.seals else 22
		a.food = maxi(0,a.food-ration-int(cold)*6-int(a.water<w.days-1)*4)
		a.fatigue = 0.
		if a.id==data.ride and not _healthy(a): _dismount()

func protected_crop(k: Vector3i) -> bool:
	if not host: return false
	var w = host.get_ref()
	if w.build.near(k,'稻草人',6.): return true
	for a in data.herd.values():
		if a.side!=k.y or a.kind not in GUARDS or a.health<30: continue
		if a.kind in PETS and not a.owned: continue
		var radius = GUARDS[a.kind]
		if a.p.distance_squared_to(w.pos(k))<=radius*radius: return true
	for b in data.bugs.values():
		if b.side==k.y and b.kind in BUG_FARM and BUG_SEASONS[b.kind].contains(w.season) and b.caught!=w.days and b.p.distance_squared_to(w.pos(k))<=6.25: return true
	return false

func _lure(w,a) -> bool:
	return w.held!='' and w.count(w.held)>0 and (w.held in FOOD[a.kind] or (w.held=='饲料' and a.kind in HOMES))

func _seek(a,p: Vector2,state: String,stop=0.):
	a.erase('destination')
	a.goal = p.move_toward(a.p,stop)
	if _grazing(a):
		var area = _pasture(a).area
		a.goal = a.goal.clamp(Vector2(area.position),Vector2(area.end-Vector2i.ONE))
	a.state = state

func _flee(a,p):
	a.fear = 1.6
	var away = p.direction_to(a.p)
	_seek(a,a.p+(Vector2.RIGHT if away.is_zero_approx() else away)*4,'逃跑')

func _danger(a) -> bool:
	for id in near_ids:
		var b = data.herd[id]
		if b.id==a.id or b.p.distance_squared_to(a.p)>16: continue
		if b.owned and b.state=='睡眠' and b.shelter!=null: continue
		var guard = a.owned and a.kind in PETS and (a.kind=='狗' or b.kind in FLIERS)
		if guard and not b.owned and b.kind in THREATS:
			_flee(b,a.p)
			_seek(a,b.p,'驱赶',.75)
			return true
		if a.kind in ['鸡','鸭','兔子','麻雀','松鼠'] and b.kind in ['狐狸','猫头鹰'] and not b.owned and b.state!='睡眠' and b.food<55:
			_flee(a,b.p)
			return true
		if not a.owned and a.kind in ['狐狸','猫头鹰'] and a.food<55 and b.kind in ['鸡','麻雀','松鼠','兔子']:
			_seek(a,b.p,'追逐',.3)
			if b.p.distance_squared_to(a.p)<1:
				a.food = 72
				b.health = maxi(20,b.health-8)
				_flee(b,a.p)
			return true
	return false

func _forage(w,a,k) -> bool:
	if a.food>=58: return false
	var target = null
	if not a.owned and a.kind in RAIDERS and a.raided!=w.days:
		target = w.flora.habitat(k,'作物',7 if a.kind=='野猪' and w.season=='秋' else 4)
		if target!=null and protected_crop(target): target = null
		if target!=null and a.p.distance_squared_to(w.pos(target))<1.8 and w.flora.raid(k):
			a.raided = w.days
			a.food = 92
	if target==null and a.kind in GRAZERS and w.season!='冬':
		target = w.flora.habitat(k,'草地',5)
		if target!=null and _grazing(a) and not _inside(a,w.pos(target)): target = null
		if target!=null and a.p.distance_squared_to(w.pos(target))<1.8 and w.flora.graze(k): a.food += 35
	if target==null and a.kind in ['青蛙','鸡','鸭','麻雀']:
		for b in near_bugs:
			if b.kind not in ['蟋蟀','蚯蚓','蝉'] or b.p.distance_squared_to(a.p)>9 or not _awake(w,b): continue
			if _grazing(a) and not _inside(a,b.p): continue
			target = _key(b)
			if b.p.distance_squared_to(a.p)<1.5:
				b.caught = w.days
				layer.hide(b.id)
				a.food += 30
			break
	if a.food>=58:
		a.rest = 2.
		_seek(a,a.p,'进食')
		return true
	if target==null: return false
	_seek(a,w.pos(target),'觅食')
	return true

func _think(w,a):
	if a.fear>0: return
	if a.lead and a.p.distance_squared_to(w.player)>100:
		a.lead = false
		a.mode = '等待'
		w.give('牵引绳')
		w.say(_label(a)+'落在了后面，牵引绳已收回。')
	var d = a.p.distance_squared_to(w.player)
	var k = _key(a)
	var night = w.hour<6 or w.hour>=19
	var sleeping = night!=(a.kind in NIGHT)
	var rain = w.weather in ['雨','雪'] and not a.kind in ['鸭','青蛙']
	if a.kind=='青蛙' and w.weather=='雨': sleeping = false
	if a.kind=='松鼠' and w.season=='冬': sleeping = true
	if a.lead:
		_seek(a,w.player,'跟随',1.)
		return
	if a.owned and a.mode=='放养' and a.kind in HOMES:
		if w.hour>=18 or w.hour<6 or w.weather in ['雨','雪'] or a.fatigue>=90:
			_return_home(w,a,night or a.fatigue>=90)
			return
	if not sleeping and _danger(a): return
	if a.rest>0: return
	if d<49 and _lure(w,a) and (not _grazing(a) or _inside(a,w.player)):
		_seek(a,w.player,'跟随',1.2)
		return
	if not a.owned and a.kind not in HOMES and d<3.5-a.temper and a.trust<25:
		_flee(a,w.player)
		return
	if _grazing(a) and not _inside(a,a.p):
		_return_home(w,a,false)
		return
	if a.mode=='等待':
		_seek(a,a.p,'睡眠' if sleeping else '休息')
		return
	if a.mode=='跟随':
		_seek(a,w.player,'跟随',1.25)
		return
	if a.age<4 and a.mother in data.herd:
		var mom = data.herd[a.mother]
		if mom.p.distance_squared_to(a.p)>2.25:
			_seek(a,mom.p,'跟随',.8)
			return
	if a.owned and not data.stations.is_empty() and _seek_station(w,a): return
	var outside = not _grazing(a) and a.p.distance_squared_to(a.home)>a.radius*a.radius
	if sleeping or rain or a.fatigue>=90 or outside:
		if a.p.distance_squared_to(a.home)>1.5: _seek(a,a.home,'归巢',.9)
		else: _seek(a,a.p,'睡眠' if sleeping or a.fatigue>=70 else '休息')
		return
	if _forage(w,a,k): return
	if a.kind in ['鹿','麻雀'] or _grazing(a):
		for id in near_ids:
			var leader = data.herd[id]
			if _grazing(a) and leader.get('pasture')!=a.pasture: continue
			if id<a.id and leader.kind==a.kind and leader.p.distance_squared_to(a.p)>6 and leader.p.distance_squared_to(a.home)<36:
				_seek(a,leader.p,'跟随',1.45)
				return
	if a.kind in ['鸭','青蛙']:
		for i in range(-3,4):
			for j in range(-3,4):
				var pool = k+Vector3i(i,0,j)
				if w.water.pond(pool) and w.pos(pool).distance_squared_to(a.home)<36:
					_seek(a,w.pos(pool),'游泳')
					return
	if a.p.distance_squared_to(a.goal)>.1 and a.state in ['散步','飞行']: return
	var dir = Vector2.RIGHT.rotated(a.id*2.4+layer.clock*.71)
	if a.kind in ['山羊','猴子'] and w.ground(a.p+dir)<w.ground(a.p-dir): dir = -dir
	if _grazing(a) and a.p.distance_squared_to(a.home)<1.5:
		var area = _pasture(a).area
		var middle = Vector2(area.get_center())
		_seek(a,middle+dir*1.7,'散步')
		return
	if int(layer.clock+a.id)%4==0: _seek(a,a.p,'休息')
	else: _seek(a,a.p+dir*1.7,'飞行' if a.kind in FLIERS else '散步')

func _move(w,a,delta):
	a.fear = maxf(0,a.fear-delta)
	a.rest = maxf(0,a.rest-delta)
	a.think -= delta
	if a.think<=0:
		a.think = .48+.035*(a.id%7)
		_think(w,a)
	if a.state in ['睡眠','休息','进食']: a.fatigue = maxf(0.,a.fatigue-delta*1.5)
	if a.p.distance_squared_to(a.goal)<.01: return
	var speed = .72+a.pace*.13
	if a.state in ['逃跑','追逐','驱赶']: speed *= 3.1
	if a.state=='跟随': speed *= 4.8 if a.lead or a.mode=='跟随' else 1.7
	if a.age>=90 or a.health<45: speed *= .7
	if a.state=='归巢': speed *= 1.5
	var step = minf(.1,speed*delta)
	var dest = a.p.move_toward(a.goal,step)
	if w.blocked(dest):
		var slide = Vector2(dest.x,a.p.y)
		if w.blocked(slide) or slide==a.p: slide = Vector2(a.p.x,dest.y)
		if slide==a.p or w.blocked(slide):
			a.goal = a.p
			return
		dest = slide
	if _grazing(a) and not _inside(a,dest) and _inside(a,a.p):
		a.goal = a.p
		return
	a.face = a.p.direction_to(dest)
	a.p = dest
	a.fatigue = minf(100,a.fatigue+delta*.45)

func tick(w,delta):
	layer.clock += delta
	scan_time -= delta
	if data.ride:
		if not riding(w): _dismount()
		else:
			var horse = data.herd[data.ride]
			horse.p = w.player
			horse.face = w.town.heading
			horse.state = '骑乘'
	if w.town.precinct.inside or w.build.upstairs(w):
		if layer.actors: layer.reset()
		return
	if scan_time<=0:
		scan_time = .4
		near_ids.clear()
		for id in data.herd:
			var a = data.herd[id]
			if a.side==int(w.other) and a.p.distance_squared_to(w.player)<=32*32: near_ids.append(a.id)
			else: layer.hide(a.id)
		near_bugs.clear()
		for id in data.bugs:
			var b = data.bugs[id]
			if b.side==int(w.other) and b.p.distance_squared_to(w.player)<=29*29 and _awake(w,b): near_bugs.append(b)
			else: layer.hide(id)
	for id in near_ids:
		var a = data.herd[id]
		if id!=data.ride: _move(w,a,delta)
		layer.draw(w,a,false)
	for b in near_bugs:
		if b.id in data.bugs and b.caught!=w.days: _bug_tick(w,b,delta)
