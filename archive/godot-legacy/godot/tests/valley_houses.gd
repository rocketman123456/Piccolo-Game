extends SceneTree

var town
var floors := 0

func _initialize(): run.call_deferred()

func walk_to(goal: Vector2):
	var delta = goal-town.player
	town.walk(delta,delta.length()/town.move_speed())
	assert(town.player.distance_to(goal)<.002,'Blocked at %s toward %s' % [town.player,goal])

func settle():
	town.step(.05)
	for i in 40: town.camera.update_camera(town,.05)

func tour(center: Vector2,street: Vector2,door: float,route: Array):
	var home = town.sacred_art.home_at(center)
	var frame = home.inverse.inverse()
	var outside = frame*Vector2(door,home.plan.lot_bounds.end.y+.5)
	town.player = street
	town.precinct.pos = street
	settle()
	var distance = town.camera.camera_distance
	var path = PackedVector2Array()
	assert(preload('res://mountain_route.gd').new().search(town,outside,path,false,.2),'No approach to %s' % center)
	path.reverse()
	for p in path: walk_to(p)
	walk_to(outside)
	assert(not town.indoors and town.shower.visible)
	walk_to(frame*route[0])
	settle()
	assert(town.sacred_art.active == home and not town.shower.visible)
	assert(is_equal_approx(town.camera.camera_distance,town.camera.shop_distance) and town.camera.camera_distance < distance)
	assert(not home.layers[-1].visible and home.layers[0].visible)
	var ground = town.ground
	floors += 1
	var tall = home.layers.has(1)
	if tall: assert(not home.layers[1].visible)
	for i in range(1,route.size()):
		walk_to(frame*route[i])
		settle()
		if home.plan.ramp:
			assert(town.ground > ground and town.ground < ground+2.)
			if center.x == 18:
				var save = town.journal.capture(town)
				town.journal.restore(town,save)
				town.finish_entry()
				settle()
				home = town.sacred_art.active
				assert(home.plan.ramp and town.player.distance_to(frame*route[i]) < .002)
	if tall:
		assert(home.layers[1].visible and is_equal_approx(town.ground,ground+2.))
		assert(absf(town.camera.focus.y-town.ground-town.camera.headroom)<.01)
		if center.x == 18:
			var save = town.journal.capture(town)
			town.journal.restore(town,save)
			town.finish_entry()
			settle()
			home = town.sacred_art.active
			assert(home.plan.storey == 1 and is_equal_approx(town.ground,ground+2.))
		floors += 1
	for i in range(route.size()-2,-1,-1):
		walk_to(frame*route[i])
		town.step(.05)
	assert(is_equal_approx(town.ground,ground))
	walk_to(outside)
	settle()
	assert(home.layers[-1].visible and not town.indoors and town.shower.visible)
	assert(is_equal_approx(town.camera.camera_distance,distance))
	print('Round trip: ',center)

func run():
	town = preload('res://town.tscn').instantiate()
	town.wild = preload('res://wild_world.gd').new()
	town.journal = preload('res://core/save/journal.gd').new('user://valley-%d-%d-' % [OS.get_process_id(),Time.get_ticks_usec()])
	root.add_child(town)
	town.set_process(false)
	town.set_physics_process(false)
	town.persistence = false
	town.finish_entry()
	town.quarter = 0
	town.night_rain = true
	town.climate.invalidate()
	var tea = Vector2(16,4)
	var well = Vector2(13,-31)
	var pine = Vector2(-3,40)
	var stairs = [Vector2(-.5,1.2),Vector2(-.5,0),Vector2(-.5,-1.375),Vector2(.35,-1.375),Vector2(.35,0)]
	tour(Vector2(16.45,-1.4),tea,-1.,[Vector2(-1,.625),Vector2(1,.625),Vector2(1,-.5),Vector2(1,-1.875),Vector2(.25,-1.875),Vector2(.25,0),Vector2(.25,1.75)])
	tour(Vector2(14.5,-6),tea,-.25,[Vector2(-.25,1),Vector2(-.25,-.5)])
	tour(Vector2(13.75,-11),tea,0.,[Vector2(0,.75),Vector2(0,-.375)])
	tour(Vector2(18,-11),tea,-.5,stairs)
	tour(Vector2(10.52,-37.03),well,-.5,stairs)
	tour(Vector2(15.68,-35.85),well,0.,[Vector2(0,1),Vector2(0,-.5)])
	tour(Vector2(-.38,33.26),pine,-.5,stairs)
	tour(Vector2(-5.84,34.78),pine,-.25,[Vector2(-.25,1),Vector2(-.25,-.5)])
	assert(floors==12)
	for z in range(-10,-5): assert(town.sacred_art.blocked(Vector2(24,z)))
	town.player = tea
	town.precinct.pos = tea
	settle()
	walk_to(Vector2(18,4))
	walk_to(Vector2(18,1.5))
	walk_to(Vector2(19.5,1.5))
	walk_to(Vector2(19.5,-6))
	walk_to(Vector2(20,-7))
	walk_to(Vector2(20,-8))
	town.free()
	await process_frame
	await create_timer(.35).timeout
	print('Valley: 8 doors, 12 floors, stair and upstairs saves, rain, cutaways, falls OK')
	quit()
