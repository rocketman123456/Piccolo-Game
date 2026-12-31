extends RefCounted

func occupied(w,k: Vector3i,except_system=null,for_house=false) -> bool:
	if for_house:
		if k in w.build.data.heights or k in w.build.data.reserved: return true
	elif w.build.occupied(w,k): return true
	return (except_system!=w.water and w.water.occupied(w,k)) or w.mines.occupied(w,k) or w.flora.occupied(w,k) or w.village.occupied(w,k) or w.market.occupied(w,k)

func blocked(w,p: Vector2) -> bool:
	if w.build.upstairs(w) and p.distance_squared_to(w.player)<1.: return w.build.blocks(w,p)
	return _blocked(w,p,w.other,true)

# Animals stay on their own side and never inherit the player's upper floor.
func ground_blocked(w,p: Vector2,side: bool) -> bool:
	return _blocked(w,p,side,false)

func _blocked(w,p: Vector2,side: bool,player: bool) -> bool:
	var town = w.town
	if not town.precinct.bounds().has_point(p) or town.sacred_art.blocked(p): return true
	if town.precinct.building and town.precinct.building.blocked(p): return true
	if not w.walkable(p,side,player): return true
	var k = Vector3i(roundi(p.x),int(side),roundi(p.y))
	if player:
		if w.build.blocks(w,p): return true
	elif w.build.ground_blocks(w,p,k): return true
	return w.water.blocks(w,p,k) or w.mines.blocks(w,p,k) or w.flora.blocks(w,p,k) or w.village.blocks(w,p,k) or w.market.occupied(w,k)
