extends RefCounted

const Species = preload('res://data/crops/tree.gd')
const Catalog = preload('res://data/crops/woodland.tres')
static var trees: Dictionary[String,Species] = {}

enum Event { NONE, REGROWN, MUSHROOM, SPREAD }

static func _static_init():
	for tree in Catalog.entries: trees[tree.id] = tree

static func sapling(id: String,age: int) -> Dictionary:
	return {'type':'树','id':id,'age':age,'health':4,'stock':2,'rest':0}

static func needs_space(r: Dictionary) -> bool:
	return r.rest >= 3 if r.age < 0 or r.rest > 0 else r.age >= 4 and r.age < 10

static func blooming(r: Dictionary,season: String,hour: float) -> bool:
	if r.type == '树': return r.age >= 10 and season == trees[r.id].bloom
	return r.age >= 2 and Catalog.blooms.get(r.id,'').contains(season) and (r.id!='萤光草' or hour>=18 or hour<6)

static func grow_tree(r: Dictionary,season: String,rain: bool,spirit: bool,pollen: bool,day: int,roll: int) -> Event:
	if r.age < 0 or r.rest > 0:
		r.rest += 1
		if r.rest >= 6: return Event.REGROWN
		if r.rest >= 4: r.age = 5
		elif r.rest >= 2:
			r.age = 2
			r.health = 4
		elif roll%8 == 0 and rain: return Event.MUSHROOM
		return Event.NONE
	var tree: Species = trees[r.id]
	if r.age < 10:
		if season != '冬' or spirit or tree.evergreen:
			r.age += 1
			r.health = mini(4,r.health+1)
		return Event.NONE
	r.age = mini(90,r.age+1)
	r.health = mini(4,r.health+1)
	r.stock = mini(3,r.stock+int(roll%3 == 0))
	if tree.orchard:
		if season == '冬': r.poll = false
		elif season == tree.bloom and pollen: r.poll = true
		if season in tree.seasons:
			if r.get('pruned',false): r.stock = mini(4,r.stock+1)
			if roll%9 == 0 and not r.get('net',false): r.stock = maxi(0,r.stock-1)
	return Event.SPREAD if day%3 == 0 and roll%193 == 0 and r.id!='御神木' else Event.NONE

static func grow_grass(r: Dictionary,season: String,spirit: bool,roll: int) -> bool:
	if season != '冬' or spirit: r.age = mini(4,r.age+1)
	return r.age >= 3 and roll%27 == 0 and season != '冬'

static func gather(r: Dictionary,season: String,pollen: bool,wind_chime: bool) -> Dictionary:
	var tree: Species = trees[r.id]
	var result := {item=tree.produce(season),amount=r.stock,grade=0}
	if tree.orchard and season in tree.seasons:
		var poll := int(r.get('poll',false) or pollen)
		result.amount += poll+int(wind_chime)
		result.grade = poll+int(r.get('pruned',false))
		r.pruned = false
	r.stock = 0
	return result
