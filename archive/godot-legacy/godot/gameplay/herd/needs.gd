extends RefCounted

static func healthy(a) -> bool:
	return a.health>=50 and a.food>=40 and a.age>=4 and a.fear<=0

static func feed(a,food: String,rich: bool,day: int,domestic: bool) -> bool:
	a.food = mini(100,a.food+33)
	a.trust = mini(100,a.trust+(22 if food=='饲料' else 25))
	a.health = mini(100,a.health+8)
	a.meal = day
	if rich: a.rich = day
	a.fear = 0.
	a.rest = 2.
	if a.owned or a.trust<(60 if domestic else 90): return false
	a.owned = true
	a.home = a.p
	return true

static func wants(a,drink: bool,day: int) -> bool:
	if drink: return a.water<day
	return a.food<65 and a.meal<day

static func accepts(species,station,drink: bool) -> bool:
	if not station.amount: return false
	if drink: return station.kind=='饮水槽'
	if station.kind=='干草堆': return species.grazer
	return station.kind=='饲料槽' and not species.shelter.is_empty()

static func serve(a,station,day: int):
	station.amount -= 1
	if station.kind=='饮水槽':
		a.water = day
		return
	a.meal = day
	a.food = mini(100,a.food+48)
	if station.has('quality'):
		var q = 2 if 2 in station.quality else 1
		a.rich = day
		station.quality[q] -= 1
		if not station.quality[q]: station.quality.erase(q)
		if station.quality.is_empty(): station.erase('quality')

static func recover(a,day: int,cold: bool):
	var hungry = a.food<25
	a.health = clampi(a.health+(-14 if hungry else (8 if a.water>=day-1 else 3))-int(cold)*4,10,100)
	if hungry: a.trust = maxi(0,a.trust-6)

static func consume(a,day: int,cold: bool,blessed: bool):
	var ration = 17 if a.owned and not a.side and blessed else 22
	a.food = maxi(0,a.food-ration-int(cold)*6-int(a.water<day-1)*4)
	a.fatigue = 0.
