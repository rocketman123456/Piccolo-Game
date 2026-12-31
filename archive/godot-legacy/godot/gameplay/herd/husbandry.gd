extends RefCounted

const Animals = preload('res://data/animals/index.gd')
const Needs = preload('res://gameplay/herd/needs.gd')
const Routes = preload('res://gameplay/herd/routes.gd')

static func area(data,a) -> Rect2i:
	return data.pastures[a.pasture].area if a.has('pasture') else Rect2i()

static func housed(w,a) -> bool:
	return a.shelter!=null and a.shelter.y==a.side and w.build.has_at(a.shelter,Animals.species[a.kind].shelter)

static func find_home(w,data,a):
	var kind = Animals.species[a.kind].shelter
	if not kind: return null
	var pen = area(data,a)
	var search = pen if pen.has_area() else Rect2i(Vector2i(a.p.round())-Vector2i(4,4),Vector2i(9,9))
	var best = INF if pen.has_area() else 16.
	var found = null
	var sites = w.build.sites
	for x in range(search.position.x,search.end.x):
		for z in range(search.position.y,search.end.y):
			var k = Vector3i(x,a.side,z)
			if sites.get(k)!=kind: continue
			var d = a.p.distance_squared_to(w.pos(k))
			if d<=best and Routes.waypoint(w,a,w.pos(k),pen,false)!=null:
				best = d
				found = k
	return found

static func house(w,data,a):
	if housed(w,a): return
	a.shelter = find_home(w,data,a)
	if a.shelter!=null: a.home = w.pos(a.shelter)

static func station(w,data,a,drink: bool,day: int):
	if not Needs.wants(a,drink,day): return null
	var species = Animals.species[a.kind]
	var pen = area(data,a)
	var grazing = a.mode=='放养' and pen.has_area()
	if grazing and not pen.has_point(Vector2i(a.p.round())): return null
	var best = INF
	var found = null
	for k in data.stations:
		if k.y!=a.side or not Needs.accepts(species,data.stations[k],drink): continue
		var p = w.pos(k)
		var distance = a.p.distance_squared_to(p)
		if distance>=best or (not grazing and distance>16): continue
		var goal = Routes.waypoint(w,a,p,pen if grazing else Rect2i(),true)
		if goal==null: continue
		best = distance
		found = {key=k,goal=goal}
	return found

static func overnight(w,data,a):
	if a.mode=='放养' and a.kind in Animals.homes:
		house(w,data,a)
		var home = Vector3i(roundi(a.home.x),a.side,roundi(a.home.y))
		var pen = area(data,a)
		if (housed(w,a) or (pen.has_area() and home not in w.build.sites)) and Routes.waypoint(w,a,a.home,pen,false)!=null:
			a.p = a.home
			a.fear = 0.
			a.think = 0.
			a.erase('destination')
			a.goal = a.p
			a.state = '睡眠'
	var k = Vector3i(roundi(a.p.x),a.side,roundi(a.p.y))
	if w.water.wet(k): a.water = w.days
	var day = maxi(0,w.days-1)
	for drink in [false,true]:
		var trip = station(w,data,a,drink,day)
		if trip!=null: Needs.serve(a,data.stations[trip.key],day)
