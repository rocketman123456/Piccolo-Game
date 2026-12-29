extends 'res://supplies.gd'

const Field = preload('res://tests/field.gd')
# Coordinates double as persistent harvest keys. Keep the original banks in place.
const POINTS = [
	Vector2(2,4.4),Vector2(4,4.4),Vector2(6,4.4),Vector2(7.5,4.4),
	Vector2(7.78,-1.15),Vector2(7.8,-5.55),Vector2(6.1,-5.66),
	Vector2(4.7,-5.66),Vector2(2.35,-5.66),
	# Pines on either side of the west trail.
	Vector2(-11.8,-5),Vector2(-9.1,-3.5),Vector2(-11.9,-1.1),
	Vector2(-9,1.5),Vector2(-11.6,3.7),Vector2(-9.2,5.4),
	# Eastern outcrop and discarded windows.
	Vector2(10.2,-5.6),Vector2(11.9,-3.6),Vector2(10.3,-1.5),
	Vector2(11.8,1.3),Vector2(10.1,3.2),Vector2(11.7,5.4),
	# Meadow south of the railings.
	Vector2(-9.4,9.1),Vector2(-6.5,8.7),Vector2(-3,9.6),
	Vector2(3.4,8.8),Vector2(6.3,9.6),Vector2(9.6,8.9),
	# The cedar walk, kiln yard and south flower road.
	Vector2(-18,-4),Vector2(-14,-2),Vector2(-18,1),Vector2(-14,3),
	Vector2(-18,6),Vector2(-14,9),Vector2(-18,12),Vector2(-14,13),
	Vector2(18,-4),Vector2(14,-2),Vector2(18,1),Vector2(14,3),
	Vector2(18,6),Vector2(14,9),Vector2(18,12),Vector2(14,13),
	Vector2(-17,17),Vector2(-12,17),Vector2(-8,13),Vector2(-4,17),
	Vector2(4,13),Vector2(8,17),Vector2(12,13),Vector2(17,17)]
const KINDS = [TREE,ROCK,GLASS,GRASS,GRASS,TREE,ROCK,GRASS,GLASS,
	TREE,TREE,GRASS,TREE,TREE,TREE,
	ROCK,ROCK,GLASS,ROCK,GLASS,ROCK,
	TREE,GRASS,GRASS,GRASS,GRASS,ROCK,
	TREE,TREE,TREE,GRASS,TREE,TREE,TREE,GLASS,
	ROCK,GLASS,ROCK,ROCK,GLASS,ROCK,ROCK,GLASS,
	TREE,GRASS,GRASS,GRASS,GRASS,GRASS,GLASS,ROCK]

func _init():
	super(POINTS,KINDS)
	seed_site = _seed

func _clear_site(p: Vector2,player: Vector2) -> bool:
	if p.distance_squared_to(player) < 4: return false
	for path in Field.TRAILS:
		if path.grow(.7).has_point(p): return false
	for i in points.size():
		if p.distance_squared_to(points[i]) < (1.0 if removed.has(i) else 4.0): return false
	return true

func _seed(player: Vector2) -> bool:
	if total(TREE) >= KINDS.count(TREE)+2: return false
	for attempt in 32:
		var p := Vector2(rng.randf_range(-19,-11.8),rng.randf_range(-6,13.5))
		if not _clear_site(p,player): continue
		var i := points.size()
		points.append(p)
		growing[i] = day-SPROUT_DAY
		_add_obstacle(i)
		return true
	return false
