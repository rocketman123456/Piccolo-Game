extends SceneTree

func _initialize(): run.call_deferred()

func run():
	var prefix = 'user://bench-%d-%d-' % [OS.get_process_id(),Time.get_ticks_usec()]
	var start = Time.get_ticks_usec()
	var town = preload('res://town.tscn').instantiate()
	town.wild = preload('res://wild_world.gd').new()
	town.journal = preload('res://core/save/journal.gd').new(prefix)
	root.add_child(town)
	town.set_process(false)
	town.set_physics_process(false)
	var mounted = Time.get_ticks_usec()
	town.key(KEY_ENTER)
	town.persistence = false
	var world = town.world
	var trip = Time.get_ticks_usec()
	town.precinct._walk(town,'松风坪')
	var arrived = Time.get_ticks_usec()
	assert(world == town.world and town.precinct.nearby() == '松风坪')
	for i in 120: town.step(1.0/60)
	var stepped = Time.get_ticks_usec()
	# Startup captures the initial book, so use a cold cache for the first write.
	town.wild._pages = preload('res://core/save/pages.gd').new()
	var first = town.journal.save(town,'manual')
	var written = Time.get_ticks_usec()
	var second = town.journal.save(town,'manual')
	var repeated = Time.get_ticks_usec()
	assert(first and second)
	print('North mountain: startup %.2f ms, travel %.2f ms, step %.3f ms, cold save %.2f ms, unchanged overwrite %.2f ms' % [(mounted-start)/1e3,(arrived-trip)/1e3,(stepped-arrived)/120e3,(written-stepped)/1e3,(repeated-written)/1e3])
	if DisplayServer.get_name() == 'headless':
		print('Headless: GPU timings and draw calls unavailable')
	else:
		var rid = town.viewport.get_viewport_rid()
		RenderingServer.viewport_set_measure_render_time(rid,true)
		for frame in 5: await RenderingServer.frame_post_draw
		print('GPU ms: ',RenderingServer.viewport_get_measured_render_time_gpu(rid),' draw calls: ',town.viewport.get_render_info(Viewport.RENDER_INFO_TYPE_VISIBLE,Viewport.RENDER_INFO_DRAW_CALLS_IN_FRAME))
	town.free()
	for file in DirAccess.get_files_at('user://'):
		if file.begins_with(prefix.get_file()): DirAccess.remove_absolute('user://'+file)
	await create_timer(.35).timeout
	quit()
