extends RefCounted

const Street = preload('res://street.gd')

func run():
	var town = preload('res://tests/fixture.gd').new()
	town.persistence = false
	Engine.get_main_loop().root.add_child(town)
	town.set_process(false)
	town.set_physics_process(false)
	var troupe = town.troupe
	var cat = troupe.sprites[0]
	var start = cat.position
	troupe.tick(.4,0,Vector2(start.x-.6,start.z))
	assert(cat.position == start and cat.flip_h)
	troupe.tick(.1,0,Vector2(start.x-1.1,start.z))
	assert(cat.position == start)
	troupe.tick(.1,0,Vector2.ZERO)
	assert(cat.position.x > start.x and cat.position.x-start.x < .2)
	var daylight = cat.position.x-start.x
	var before = cat.position.x
	troupe.tick(.1,0,Vector2.ZERO,1110,true)
	assert(cat.position.x > before and cat.position.x-before < daylight)
	var s = Street.new()
	for i in 28:
		for who in Street.NAMES:
			var approach = s.point(who)+Vector2.DOWN*.6
			assert(s.target(approach) == who)
			assert(s.agenda().contains(s.LABELS[s.location(who,s.slot)]))
		s.wait_next()
	_spring_letter()
	for opening in [KEY_1,KEY_2]:
		for witness in [KEY_1,KEY_2]: _revisit(town,opening,witness)
	town.free()

func _spring_letter():
	var story = Street.new()
	var bank = Vector2(5,4.9)
	assert(Street.blocked(Vector2(5,5.1),bank))
	assert(not Street.blocked(Vector2(0,5.1),Vector2(0,4.9)))
	assert(not Street.blocked(Vector2(12,5.1),Vector2(12,4.9)))
	var pole = Vector2(5.5,2.6)
	assert(not Street.blocked(pole+Vector2.RIGHT*.08,pole))
	assert(Street.blocked(pole,pole+Vector2.RIGHT*.08))
	story.open('奈绪')
	story.key(KEY_1,story.nao())
	story.key(KEY_F,story.nao())
	for who in ['川岸绘马','西街邮筒','东街花摊']:
		var point = story.point(who)
		var approach = point+Vector2.UP*.8 if who == '川岸绘马' else point+Vector2.DOWN*.8
		assert(Street.blocked(point,approach) and not Street.blocked(approach,point))
		story.key(KEY_F,approach)
		assert(story.text.begins_with(Street.DETAILS[Street.MEMORIES[who]]))
		var restored = Street.new()
		restored.restore(bytes_to_var(var_to_bytes(story.snapshot())))
		story = restored
		story.key(KEY_F,approach)
		story.key(KEY_F,approach)
		story.key(KEY_F,approach)
		assert(story.clues.count(Street.MEMORIES[who]) == 1)
	assert(story.clues.count(Street.LETTER) == 1 and story.objective_target() == '钢琴')
	story.key(KEY_F,Street.PIANO)
	assert(story.state == 'found' and story.clues.back() == Street.KEY_CLUE)

func _revisit(town,opening: int,witness: int):
	var s = Street.new()
	s.open('奈绪')
	s.key(opening,s.nao())
	if opening == KEY_2: s.open('奈绪')
	s.open('钢琴')
	s.open('奈绪')
	s.key(witness,s.nao())
	var chosen = '源叔' if witness == KEY_1 else '秋'
	var other = '秋' if witness == KEY_1 else '源叔'
	s.open(chosen)
	s.open('奈绪')
	s.key(KEY_F,s.nao())
	for i in 4: s.wait_next()
	assert(s.point(chosen) == (Vector2(-2.4,2.45) if witness == KEY_1 else Vector2(2.55,2.3)))
	var saved = bytes_to_var(var_to_bytes(s.snapshot()))
	var restored = Street.new()
	restored.restore(saved)
	assert(restored.decision_text().contains(chosen))
	restored.open(chosen)
	assert(restored.clues.size() == 4)
	restored.open('钢琴' if opening == KEY_1 else '奈绪')
	assert(restored.clues.back() == (Street.SPLINTER if opening == KEY_1 else Street.CORRECTION))
	assert(restored.objective_target() == chosen)
	restored.open(other)
	assert(restored.clues.size() == 5)
	restored.open(chosen)
	var answer = restored.text
	restored.open(chosen)
	assert(restored.clues.size() == 6 and restored.clues.back().begins_with(chosen))
	assert(restored.state == 'home' and restored.objective().contains('已经回家'))
	restored.notebook(town)
	var menu = town.commands
	menu.list.get_child(menu.entries.size()-1).pressed.emit()
	assert(menu.visible and menu.feedback.text == answer)
	menu.key(KEY_ESCAPE)
