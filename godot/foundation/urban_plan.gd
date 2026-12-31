extends RefCounted

const PIANO = Vector2(3,-2.1)
const WEST = Rect2(-16,-11.5,32,20.92)
const Plan = preload('res://estate_plan.gd')
const Paths = preload('res://estate_paths.gd')
const ESTATE = Plan.ESTATE
const DISTRICT = Plan.DISTRICT
const Yard = preload('res://estate_yard.gd')
const Parks = preload('res://estate_parks.gd')
const Honmachi = preload('res://honmachi.gd')
const CANAL = Rect2(-11,5,22,1.8)
const BRIDGE = Rect2(-1.4,5,2.8,1.8)
const SIGHTS = {'西街邮筒':Vector2(-13,-1.8),'东街花摊':Vector2(13,-1.8),'川岸绘马':Vector2(7,8.95)}
const FIXTURES = [Rect2(-13.45,-2.3,.9,1),Rect2(11.65,-2.38,2.7,1.16),Rect2(5.55,8.48,2.9,.94),
	Rect2(-4.55,4.38,3.15,.62),Rect2(1.4,4.38,3.15,.62)]

static func region_bounds(p: Vector2) -> Rect2:
	if p.x < WEST.position.x: return Plan.TOWN
	return ESTATE if p.x >= ESTATE.position.x else WEST

static func blocked(p: Vector2,from: Vector2) -> bool:
	if p.x < WEST.position.x: return Honmachi.blocked(p)
	if p.x >= ESTATE.position.x:
		if Paths.blocked(p): return true
		var section = Plan.zone(p)
		var offset: Vector2 = p-Plan.CENTERS[section]
		if absf(offset.y) > 9 or absf(offset.x) > 23: return false
		for block in (Yard.BLOCKS if section == 1 else Parks.BLOCKS):
			if block.has_point(p): return true
		return false
	if CANAL.has_point(p): return not BRIDGE.has_point(p)
	for fixture in FIXTURES:
		if fixture.has_point(p): return true
	# The old stop was walkable; a returning player may be standing on the pole.
	var pole = Vector2(5.5,2.6)
	var d = p.distance_squared_to(pole)
	return d < .28*.28 and d <= from.distance_squared_to(pole)
