extends 'res://scenery.gd'

const SPAWNS = [Vector2(-3.1,-.65),Street.Plan.START,Street.Plan.STATION]
const PIANO_BOUNDS = Rect2(1.94,-2.75,2.12,1.25)

@export_enum('旧商街','住宅区','鸣坂本町') var district: int
var spawn: Vector2:
	get: return SPAWNS[district]
var bounds: Rect2

func mount():
	bounds = Street.region_bounds(spawn)
	_draw_district(bounds)
	update_player(spawn)

func blocked(p: Vector2) -> bool:
	if not bounds.has_point(p): return true
	var home = shops.parcel_at(p)
	if home:
		return home.address.kind != 'shop' or home.blocked(home.local_point(p))
	if Street.blocked(p,p): return true
	if bounds != Street.WEST: return false
	return PIANO_BOUNDS.has_point(p) or shops.storefront_blocked(p)

func update_player(p: Vector2):
	shops.update(p)
