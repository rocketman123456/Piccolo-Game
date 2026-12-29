extends SceneTree

func _initialize(): run.call_deferred()

func run():
	var t = preload('res://town.tscn').instantiate()
	t.wild = preload('res://wild_world.gd').new()
	t.journal = preload('res://core/save/journal.gd').new('user://route-%d-%d-' % [OS.get_process_id(),Time.get_ticks_usec()])
	root.add_child(t)
	t.set_process(false)
	t.set_physics_process(false)
	t.persistence = false
	var map = t.minimap
	var w = t.wild
	t.player = Vector2(.137,9.287)
	t.quarter = 3
	map.guide('正殿',Vector2.ZERO)
	assert(map.route)
	w.build._install(w,Vector3i(0,0,6),'木栏杆',0,0.)
	for hz in [30,60,120]:
		if hz != 30:
			t.player = Vector2(.137,9.287)
			map.guide('正殿',Vector2.ZERO)
		for frame in 10*hz:
			map.advance(1.0/hz)
			assert(not w.blocked(t.player))
			if not map.route: break
		assert(not map.route and t.player.distance_to(Vector2.ZERO)<.9,str(t.player,map.status))
	t.player = Vector2(.12,9.17)
	map.guide('正殿',Vector2.ZERO)
	assert(map.route)
	for dir in [Vector3i.LEFT,Vector3i.RIGHT,Vector3i.FORWARD,Vector3i.BACK]:
		w.build._install(w,Vector3i(0,0,9)+dir,'木栏杆',0,0.)
	for frame in 60: map.advance(1./60.)
	assert(not map.route and '受阻' in map.status,str(t.player,map.status))
	t.player = t.precinct.ARRIVAL+Vector2(.371,.23)
	for label in ['月见台','松风坪']:
		var goal = t.precinct.GROUNDS[label]
		map.guide(label,goal)
		map.advance(900.)
		assert(t.player.distance_to(goal)<.9,str(label,t.player,map.status))
	t.free()
	await process_frame
	await create_timer(.35).timeout
	print('Mountain routes: fractional start, moving obstruction, enclosed player and long detour OK')
	quit()
