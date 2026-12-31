extends RefCounted

const Animals = preload('res://data/animals/index.gd')
const Husbandry = preload('res://gameplay/herd/husbandry.gd')
const Needs = preload('res://gameplay/herd/needs.gd')
const Production = preload('res://gameplay/herd/production.gd')
const Routes = preload('res://gameplay/herd/routes.gd')

static func advance(w,data,birth: Callable,dismount: Callable):
	var winter = w.season=='冬'
	var storm = w.weather in ['雨','雪']
	var blessed = '北祭坛' in w.town.precinct.seals
	for k in data.stations.keys():
		var r = data.stations[k]
		if not w.build.has_at(k,r.kind): data.stations.erase(k)
		elif r.kind=='饮水槽' and (w.weather=='雨' or w.water.wet(k)): r.amount = 12
	# Snapshot before births: newborns do not eat or age until the following day.
	for a in data.herd.values():
		var species = Animals.species[a.kind]
		a.age += 1
		if a.owned: Husbandry.overnight(w,data,a)
		var k = Vector3i(roundi(a.p.x),a.side,roundi(a.p.y))
		if not a.owned and not species.grazer:
			a.food = mini(100,a.food+(20 if winter else 32))
		if a.food<50 and species.grazer and not winter and forage(w,data,a,k,'草地'): a.food += 38
		if not a.owned and species.raider and a.raided<w.days-1 and forage(w,data,a,k,'作物'):
			a.food = 90
			a.raided = w.days
		if species.caches_seeds and w.season=='秋' and (a.id+w.days)%3==0:
			w.flora.bury(k+Vector3i.RIGHT)
		if not a.owned and species.woodland and w.flora.habitat(k,'树木',5)==null:
			var tree = w.flora.habitat(k,'树木',16)
			if tree!=null: a.home = w.pos(tree)
		var housed = Husbandry.housed(w,a)
		var sheltered = housed and Routes.within_reach(w,a,a.home,false)
		var cold = winter and not sheltered
		Needs.recover(a,w.days,cold)
		if a.due>=0 and a.due<=w.days and Needs.healthy(a): birth.call(w,a)
		if a.owned:
			var nest = species.nest_bonus and w.build.near(k,'鸡窝',3.)
			Production.produce(a,species,w.days,winter,storm,housed,sheltered,nest)
		Needs.consume(a,w.days,cold,blessed)
		if a.id==data.ride and not Needs.healthy(a): dismount.call()

static func forage(w,data,a,k,kind: String) -> bool:
	var target = w.flora.habitat(k,kind,1.5)
	if target==null: return false
	if a.mode=='放养' and a.has('pasture') and not Husbandry.area(data,a).has_point(Vector2i(target.x,target.z)): return false
	if not Routes.clear(w,a.side,a.p,w.pos(target)): return false
	return w.flora.graze(target) if kind=='草地' else w.flora.raid(target)
