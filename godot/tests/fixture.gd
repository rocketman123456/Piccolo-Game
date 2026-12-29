extends 'res://town.gd'

const Field = preload('res://tests/field.gd')
const FARM_BOUNDS = Field.CAMP
const SHRINE = preload('res://shrine.gd').ALTAR
const OUTDOORS = {'神社':SHRINE,'西林':Vector2(-10.3,0),'石场':Vector2(9.2,.3),'草甸':Vector2(0,8.6),'杉林':Vector2(-16,0),'旧窑':Vector2(16,0),'南花径':Vector2(0,15)}

func _init():
	supplies = preload('res://tests/field_supplies.gd').new()

func _create_world(to_street: bool):
	if not to_street and not precinct.active: return Field.new()
	return super._create_world(to_street)

func configure_map(map):
	map.points = {'储物':Fields.CHESTS[1],'卖货':Fields.CHESTS[0],'农田':Vector2(3.5,.5)}
	map.home_label = '宅地'
	var home = Cabin.SITE_BOUNDS.get_center()
	for item in cabin.parts:
		if item.level or item.kind not in [Cabin.DOOR,Cabin.BOARD]: continue
		if map.home_label == '宅地' or item.kind == Cabin.DOOR:
			home = item.bounds().get_center()
			map.home_label = '家门' if item.kind == Cabin.DOOR else '新家'
		if item.kind == Cabin.DOOR: break
	map.points[map.home_label] = home
	map.points['工作台'] = life.crafting.DESK
	map.points.merge(OUTDOORS)
	map.update_resources()

func passable(p: Vector2,from: Vector2,walker: Cabin) -> bool:
	if precinct.active or mystery: return super.passable(p,from,walker)
	if not FARM_BOUNDS.has_point(p): return false
	if life.crafting.blocked(p,from): return false
	if 'ferment' in farm.facilities.built and p.distance_squared_to(life.kitchen.FERMENT) < .33*.33 and p.distance_squared_to(life.kitchen.FERMENT) <= from.distance_squared_to(life.kitchen.FERMENT): return false
	if p.y < -5.3:
		var mirrored = Vector2(absf(p.x),p.y)
		if mirrored.distance_squared_to(Vector2(1.3,-5.75)) < .37*.37: return false
		if Rect2(-3.64,-6.74,.78,.78).has_point(p) or Rect2(3.01,-7.04,.78,.78).has_point(p): return false
		if (p+Vector2(0,.54)).distance_squared_to(shrine.ALTAR) < .36*.36 or (p+Vector2(0,.54)).distance_squared_to(shrine.GATE) < .36*.36: return false
	if Field.RAIL.has_point(p) or supplies.blocked(p,from): return false
	return not walker.blocked(p) and not farm.blocked(p)
