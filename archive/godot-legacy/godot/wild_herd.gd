extends 'res://wild_insects.gd'

const Needs = preload('res://gameplay/herd/needs.gd')
const Production = preload('res://gameplay/herd/production.gd')
const HerdDay = preload('res://gameplay/herd/day.gd')
const Husbandry = preload('res://gameplay/herd/husbandry.gd')
const Routes = preload('res://gameplay/herd/routes.gd')
static var FOOD = Animals.food
static var HOMES = Animals.homes
static var PRODUCE = Animals.produce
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
			var count = 2 if kind in HOMES or Animals.species[kind].flock else 1
			for j in count:
				_spawn(w,kind,side,p+Vector2(j*1.8,0))
			i += 1
		for j in 28:
			var p = Vector2((j*43+side*7)%138-69,(j*79+11)%136-68)
			_spawn(w,Animals.wild[j%Animals.wild.size()],side,p)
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

func _return_home(w,a,sleeping):
	if a.shelter!=null or a.get('home_check',-1.)<=w.minutes:
		Husbandry.house(w,data,a)
		a.home_check = w.minutes+10.
	if Routes.within_reach(w,a,a.home,false):
		_seek(a,a.p,'睡眠' if sleeping else '休息')
		return
	var goal = Routes.waypoint(w,a,a.home,Husbandry.area(data,a),false)
	if goal==null: _seek(a,a.p,'休息')
	else: _seek(a,goal,'归巢',.6 if goal==a.home else 0.)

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
	var spirit = Animals.species[a.kind].spirit_name
	var kind = (spirit if spirit else '灵'+a.kind) if a.side else a.kind
	return '%s%s · %s' % ['幼' if a.age<4 else ('老' if a.age>=90 else ''),kind,a.name if a.name else str(a.id)]

func _sheltered(w,a) -> bool:
	return Husbandry.housed(w,a)

func _award(w,id,n,grades):
	for q in grades:
		w.flora.award(w,id,grades[q],q)
		n -= grades[q]
	if n: w.give(id,n)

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

func _seek_station(w,a) -> bool:
	for drink in [false,true]:
		var trip = Husbandry.station(w,data,a,drink,w.days)
		if trip==null: continue
		var target = w.pos(trip.key)
		if Routes.within_reach(w,a,target,true):
			Needs.serve(a,data.stations[trip.key],w.days)
			a.rest = 2.
			_seek(a,a.p,'进食')
		else:
			_seek(a,trip.goal,'饮水' if drink else '觅食')
		return true
	return false

func day(w):
	_insect_day(w)
	HerdDay.advance(w,data,_birth,_dismount)

func protected_crop(k: Vector3i) -> bool:
	if not host: return false
	var w = host.get_ref()
	if w.build.near(k,'稻草人',6.): return true
	for a in data.herd.values():
		if a.side!=k.y or a.health<30: continue
		var species = Animals.species[a.kind]
		var radius = species.guard_radius
		if not radius or (species.pet and not a.owned): continue
		if a.p.distance_squared_to(w.pos(k))<=radius*radius: return true
	for b in data.bugs.values():
		if b.side==k.y and Animals.insects[b.kind].protects_crops and BUG_SEASONS[b.kind].contains(w.season) and b.caught!=w.days and b.p.distance_squared_to(w.pos(k))<=6.25: return true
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
	var species = Animals.species[a.kind]
	for id in near_ids:
		var b = data.herd[id]
		if b.id==a.id or b.p.distance_squared_to(a.p)>16: continue
		if b.owned and b.state=='睡眠' and b.shelter!=null: continue
		var other = Animals.species[b.kind]
		var guard = a.owned and species.pet and (not species.birds_only or other.flies)
		if guard and not b.owned and other.threat:
			_flee(b,a.p)
			_seek(a,b.p,'驱赶',.75)
			return true
		if (species.prey or species.wary) and other.predator and not b.owned and b.state!='睡眠' and b.food<55:
			_flee(a,b.p)
			return true
		if not a.owned and species.predator and a.food<55 and other.prey:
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
	var species = Animals.species[a.kind]
	if not a.owned and species.raider and a.raided!=w.days:
		target = w.flora.habitat(k,'作物',species.autumn_range if w.season=='秋' else 4)
		if target!=null and protected_crop(target): target = null
		if target!=null and a.p.distance_squared_to(w.pos(target))<1.8 and HerdDay.forage(w,data,a,k,'作物'):
			a.raided = w.days
			a.food = 92
	if target==null and species.grazer and w.season!='冬':
		target = w.flora.habitat(k,'草地',5)
		if target!=null and _grazing(a) and not _inside(a,w.pos(target)): target = null
		if target!=null and a.p.distance_squared_to(w.pos(target))<1.8 and HerdDay.forage(w,data,a,k,'草地'): a.food += 35
	if target==null and species.eats_insects:
		for b in near_bugs:
			if not Animals.insects[b.kind].edible or b.p.distance_squared_to(a.p)>9 or not _awake(w,b): continue
			if _grazing(a) and not _inside(a,b.p): continue
			target = _key(b)
			if b.p.distance_squared_to(a.p)<1.5 and Routes.clear(w,a.side,a.p,b.p):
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
	var species = Animals.species[a.kind]
	var sleeping = night!=species.nocturnal
	var rain = w.weather in ['雨','雪'] and not species.swims
	if species.pond_spawn and w.weather=='雨': sleeping = false
	if species.hibernates and w.season=='冬': sleeping = true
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
		if a.owned and a.mode=='放养' and species.shelter: _return_home(w,a,sleeping or a.fatigue>=70)
		elif a.p.distance_squared_to(a.home)>1.5: _seek(a,a.home,'归巢',.9)
		else: _seek(a,a.p,'睡眠' if sleeping or a.fatigue>=70 else '休息')
		return
	if _forage(w,a,k): return
	if species.flock or _grazing(a):
		for id in near_ids:
			var leader = data.herd[id]
			if _grazing(a) and leader.get('pasture')!=a.pasture: continue
			if id<a.id and leader.kind==a.kind and leader.p.distance_squared_to(a.p)>6 and leader.p.distance_squared_to(a.home)<36:
				_seek(a,leader.p,'跟随',1.45)
				return
	if species.swims:
		for i in range(-3,4):
			for j in range(-3,4):
				var pool = k+Vector3i(i,0,j)
				if w.water.pond(pool) and w.pos(pool).distance_squared_to(a.home)<36:
					_seek(a,w.pos(pool),'游泳')
					return
	if a.p.distance_squared_to(a.goal)>.1 and a.state in ['散步','飞行']: return
	var dir = Vector2.RIGHT.rotated(a.id*2.4+layer.clock*.71)
	if species.climbs and w.ground(a.p+dir)<w.ground(a.p-dir): dir = -dir
	if _grazing(a) and a.p.distance_squared_to(a.home)<1.5:
		var area = _pasture(a).area
		var middle = Vector2(area.get_center())
		_seek(a,middle+dir*1.7,'散步')
		return
	if int(layer.clock+a.id)%4==0: _seek(a,a.p,'休息')
	else: _seek(a,a.p+dir*1.7,'飞行' if species.flies else '散步')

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
	if Routes.blocked(w,a.side,a.p,dest):
		var slide = Vector2(dest.x,a.p.y)
		if slide==a.p or w.space.ground_blocked(w,slide,bool(a.side)): slide = Vector2(a.p.x,dest.y)
		if slide==a.p or w.space.ground_blocked(w,slide,bool(a.side)):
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
