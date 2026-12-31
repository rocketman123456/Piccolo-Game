extends RefCounted

func _plot(w) -> Vector3i:
	for x in range(12,28):
		for z in range(6,10):
			var k = Vector3i(x,0,z)
			var clear = true
			for dx in 5:
				for dz in 3:
					var p = k+Vector3i(dx,0,dz)
					if not w.available(p) or w.blocked(w.pos(p)) or w.water.wet(p) or w.build._check(w,p,'蜂箱')!='': clear = false
			if clear: return k
	assert(false,'找不到牧场试验空地')
	return Vector3i.ZERO

func run(w):
	var ranch = w.beasts
	var k = _plot(w)
	var coop = k
	var barn = k+Vector3i(4,0,0)
	var feed = k+Vector3i.RIGHT
	var water = feed+Vector3i.RIGHT
	var hive = k+Vector3i(1,0,2)
	var fittings = {coop:'鸡舍',barn:'牛棚',feed:'饲料槽',water:'饮水槽',hive:'蜂箱'}
	var before = ranch.data.serial
	var received = ranch.stock_trial(w,k+Vector3i(2,0,1))
	var repeat = ranch.stock_trial(w,k)
	assert(received and not repeat and ranch.data.serial==before+2)
	for p in fittings:
		w.give(fittings[p])
		w.build.place(w,p,fittings[p])
		assert(w.build.has_at(p,fittings[p]))
	var hen = ranch.data.herd[before+1]
	var cow = ranch.data.herd[before+2]
	assert(hen.owned and hen.kind=='鸡' and cow.owned and cow.kind=='牛')
	w.town.player = w.pos(k)
	ranch._mark(w)
	w.town.player = w.pos(k)+Vector2(4,2)
	ranch._mark(w)
	assert(hen.pasture==cow.pasture and cow.shelter==barn and hen.shelter==coop)
	ranch._seek(hen,w.pos(k)-Vector2(5,5),'散步')
	assert(hen.goal==w.pos(k))
	w.town.minutes = 720.
	w.climate_day = w.days
	w.current_season = '春'
	w.current_weather = '雨'
	hen.p = w.pos(k)+Vector2(0,2)
	ranch._think(w,hen)
	assert(hen.state=='归巢' and hen.goal.distance_to(w.pos(coop))<1.)
	w.current_weather = '晴'
	w.town.minutes = 1080.
	ranch._think(w,hen)
	assert(hen.state=='归巢')
	w.town.minutes = 1140.
	for i in 60: ranch._move(w,hen,.1)
	assert(hen.p.distance_to(w.pos(coop))<=1. and hen.state=='睡眠')
	w.town.minutes = 1200.
	w.flora.award(w,'饲料',2,1)
	w.give('清水',2)
	ranch._fill(w,feed,true)
	ranch._fill(w,water,true)
	assert(w.count('饲料')==0 and ranch.data.stations[feed].amount==2)
	w.give('饲料')
	w.give('小麦')
	ranch._mix(w,hen)
	ranch._pet(w,hen)
	# Keep the coop's only exit clear: the feeder blocks its east side.
	var cherry = k+Vector3i(2,0,2)
	w.flora._put(cherry,w.flora._tree('樱花树',10))
	w.flora._put(k+Vector3i(0,0,2),w.flora._wild('紫阳花',3))
	w.town.minutes = 1440.
	w.climate_day = w.days
	w.current_weather = '晴'
	ranch.day(w)
	assert(cow.p==w.pos(barn) and cow.food>=70 and cow.water==w.days-1)
	assert(ranch.data.stations[feed].amount==1 and ranch.data.stations[water].amount==6)
	assert(hen.stock.has('鸡蛋') and cow.stock.has('牛奶'))
	ranch._milk_or_shear(w,cow,'牛奶')
	assert(not w.count('牛奶') and cow.stock.has('牛奶'))
	w.give('奶桶')
	ranch._milk_or_shear(w,cow,'牛奶')
	assert(w.town.session.motion=='bucket')
	ranch._milk_or_shear(w,hen,'鸡蛋')
	assert(w.flora.grade(w,'牛奶')==1 and w.flora.grade(w,'鸡蛋')==2)
	assert(ranch.pollinated(cherry) and ranch.data.hives[hive].honey==1)
	ranch._honey(w,hive)
	assert(w.count('蜂蜜')==1 and w.count('百花蜜')==1 and w.flora.grade(w,'蜂蜜')>=1)
	w.town.minutes += 9*60
	cow.food = 20
	cow.meal = -1
	cow.p = w.pos(feed)+Vector2.DOWN
	ranch._think(w,cow)
	assert(cow.food==68 and ranch.data.stations[feed].amount==0)
	var mate = ranch._spawn(w,'鸡',0,w.pos(k)+Vector2(3,2),ranch._pasture(hen))
	assert(mate!=null)
	mate.owned = true
	mate.trust = 70
	ranch._assign(w,hen.pasture)
	w.give('饲料',2)
	ranch._breed(w,hen)
	assert(hen.due>w.days and mate.cooldown>hen.due)
	w.town.minutes = hen.due*1440.
	ranch.day(w)
	var chick = ranch.data.herd[ranch.data.serial]
	assert(chick.mother==hen.id and chick.age==0 and chick.pasture==hen.pasture and ranch._inside(hen,chick.p))
	_barrier(w,ranch,k,cow,hen,feed,water)
	ranch._clear_pen(w,cow.pasture)
	assert(not cow.has('pasture') and not hen.has('pasture') and ranch._sheltered(w,hen))

func _barrier(w,ranch,k,cow,hen,feed,water):
	var fence = k+Vector3i(3,0,0)
	w.give('木栅栏',3)
	for z in 3:
		var p = fence+Vector3i(0,0,z)
		w.build.place(w,p,'木栅栏')
		assert(w.build.has_at(p,'木栅栏'))
	w.give('饲料',2)
	w.give('清水',1)
	ranch._fill(w,feed,true)
	ranch._fill(w,water,true)
	var stations = ranch.data.stations
	var meals = stations[feed].amount
	var drinks = stations[water].amount
	assert(meals>=2 and drinks>=2)
	var far_side = w.pos(k)+Vector2(4,1)
	cow.p = far_side
	hen.p = far_side
	cow.food = 35
	cow.meal = -1
	cow.water = -1
	assert(not ranch._seek_station(w,cow))
	ranch._return_home(w,hen,true)
	assert(hen.goal==far_side and hen.state!='睡眠')
	_next_day(w,ranch,cow)
	assert(hen.p==far_side and cow.meal==-1 and cow.water==-1)
	assert(stations[feed].amount==meals and stations[water].amount==drinks)
	w.build.remove(w,fence+Vector3i(0,0,1))
	assert(ranch._seek_station(w,cow) and cow.state=='觅食')
	ranch._return_home(w,hen,true)
	assert(hen.state=='归巢' and hen.goal!=far_side)
	_next_day(w,ranch,cow)
	assert(hen.p==w.pos(k) and cow.meal==w.days-1 and cow.water==w.days-1)
	assert(stations[feed].amount==meals-1 and stations[water].amount==drinks-1)

func _next_day(w,ranch,cow):
	for a in ranch.data.herd.values():
		if a.owned and a.id!=cow.id:
			a.meal = w.days
			a.water = w.days
	w.town.minutes += 1440.
	w.climate_day = w.days
	w.current_weather = '晴'
	ranch.day(w)
