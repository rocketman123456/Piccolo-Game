extends RefCounted

const Journal = preload('res://core/save/journal.gd')
const Wild = preload('res://wild_world.gd')
const Street = preload('res://street.gd')
const INTERVAL = 90.0
const RETRY = 5.0
var town
var journal:
	get: return town.journal

func _init(scene):
	town = scene

func start(development):
	town.get_tree().auto_accept_quit = not town.persistence
	if town.persistence and (not journal or town.street_visit) and not town.wild: town.wild = Wild.new()
	if not journal: town.journal = Journal.new('user://narusaka-v2-debug-' if development else 'user://narusaka-v2-')
	journal.wilderness = town.wild != null
	town.player = town.positions[0]
	if town.persistence:
		town.precinct.active = true
		town.precinct.pos = town.precinct.ARRIVAL if town.wild else Vector2(0,4)
		if town.wild:
			town.player = town.precinct.pos
			town.wild.start(town)
		town.first_day = journal.capture(town).duplicate(true)
	var saved = journal.resume() if town.persistence else {}
	if saved: journal.restore(town,saved)
	elif town.street_visit:
		town.positions[1] = town.travel.STREET_STOPS[town.mode-1]
		town.night_rain = true
		town.load_area(true)
	else: town.load_area(false)
	if town.street_visit:
		if saved: _depart(town.mode)
		return
	if town.persistence:
		var options = {'继续游戏　·　第 %02d 册' % journal.book:_continue_game,'从头开始　·　另开一本手帐':_new_book,'选择存档':_books}
		if town.wild and not town.precinct.other and not town.story.text:
			for region in [3,2,1]: options[town.travel.REGIONS[region]+'　·　当前手帐直达'] = _depart.bind(region)
		options['画质设置'] = town.quality_menu
		town.menu('鸣坂　·　春日手帐　/　经营 200X',options)
		town.commands.feedback.text = journal.warning
		town.hud.modulate.a = 1.0

func _depart(region: int):
	if town.precinct.other or town.story.text: return
	town.travel.go(region)

func _continue_game():
	town.sounds.play('page')
	if town.wild and not town.mystery and not town.wild.known: town.tell('南参道可拾树枝、碎石。C 制作石斧，M 打开地图，Tab 打开手帐。')

func _summary(data: Dictionary) -> String:
	if not data: return journal.warning if journal.warning else '空白'
	var street = data.street
	var static_street = street and not town.wild
	var day = data.story.day if static_street else floori(data.minutes/1440)
	var date = Time.get_date_dict_from_unix_time(town.date_origin+86400*day)
	var time = Street.STOPS[data.story.slot] if static_street else int(data.minutes)%1440
	var place = '北山'
	if street: place = Street.Plan.ZONES[Street.Plan.zone(data.positions[1])]
	if data.precinct.active: place = '里神社' if data.precinct.other else '神社'
	if town.wild: return '%s　200X.%02d.%02d　%02d:%02d　物品 %d 种' % [place,date.month,date.day,time/60,time%60,data.wild.items.size()]
	return '%s　200X.%02d.%02d　%02d:%02d　¥%d' % [place,date.month,date.day,time/60,time%60,data.bag.coins]

func save_menu():
	_book_menu(journal.book)

func _book_menu(id: int):
	var options = {}
	if id == journal.book:
		options['保存到手动栏'] = save_manual
		options['从头开始　·　另开一本手帐'] = _new_book
		options['选择存档　·　切换手帐'] = _books
	for slot in ['manual','auto']:
		var data = journal.load_slot(slot,id) if town.persistence else {}
		var label = ('读取手动档' if slot == 'manual' else '读取自动档')+'　·　'+_summary(data)
		options[label] = _confirm_load.bind(id,slot,label)
	town.menu('第 %02d 册　·　%s' % [id,'当前手帐' if id == journal.book else '选择进度'],options)

func _books():
	if not town.persistence: return
	var options = {}
	for id in journal.books():
		var data = journal.load_slot('auto',id)
		if not data:
			var issue = journal.warning
			data = journal.load_slot('manual',id)
			if not data and issue: journal.warning = issue
		var label = '第 %02d 册　·　%s' % [id,_summary(data)]
		if id == journal.book: label += '　·　当前'
		options[label] = _book_menu.bind(id)
	town.menu('春日手帐　·　选择存档',options)

func _confirm_load(id: int,slot: String,label: String):
	if not town.persistence: return '存档已关闭'
	if not journal.load_slot(slot,id): return journal.warning if journal.warning else '还没有此存档'
	var hint = '将替换当前进度' if id == journal.book else '切换前会自动保存当前手帐'
	town.menu(hint,{'取消':Callable(),label:load_progress.bind(slot,id)})
	return ''

func _new_book():
	town.menu('从头开始　·　当前手帐会自动保存',{'取消':Callable(),'从 200X 年 4 月 1 日开始':_start_book})

func _start_book() -> String:
	if not town.persistence or not journal.save(town,'auto'): return '当前进度保存失败，未新建手帐'
	var id = journal.books().back()+1
	if not journal.write('auto',id,town.first_day) or not journal.activate(id): return '新手帐打开失败，仍在原手帐中'
	journal.restore(town,town.first_day.duplicate(true))
	return '第 %02d 册　·　春天，从%s开始' % [id,'瀑见茶屋' if town.wild else '正殿前']

func save_manual() -> String:
	return '已手动保存' if town.persistence and journal.save(town,'manual') else '未能保存进度'

func load_progress(slot: String,id = 0) -> String:
	if not town.persistence: return '存档已关闭'
	var data = journal.load_slot(slot,id)
	if not data: return journal.warning if journal.warning else '还没有此存档'
	if id and id != journal.book:
		if not journal.save(town,'auto') or not journal.activate(id): return '切换失败，仍在原手帐中'
	journal.restore(town,data)
	return journal.warning if journal.warning else '已读取存档'

func tick(delta: float):
	if not town.persistence: return
	town.save_in -= delta
	if town.retry_in > 0: town.retry_in -= delta
	if town.retry_in <= 0 and (town.autosave_due or town.save_in <= 0): autosave()

func autosave() -> bool:
	if not town.persistence or town.cabin.editing or town.session.pending.is_valid(): return false
	if not journal.save(town,'auto'):
		town.autosave_due = true
		town.retry_in = RETRY
		town.tell('自动保存失败，5 秒后重试，请检查磁盘空间')
		return false
	town.retry_in = 0.0
	town.save_in = INTERVAL
	town.autosave_due = false
	return true

func request_close():
	if not town.persistence:
		town.get_tree().quit()
		return
	if town.cabin.editing: town.build(KEY_ESCAPE)
	town.session.cancel()
	if autosave():
		town.get_tree().quit()
		return
	if town.wild and town.wild.naming:
		for child in town.get_children():
			if child is ConfirmationDialog: child.hide()
	town.atlas.hide()
	town.hud.show()
	town.commands.dismiss()
	town.menu('自动保存失败　·　请检查磁盘空间',{'重试保存并退出':_retry_close,'放弃未保存的进度并退出':town.get_tree().quit})

func _retry_close():
	# Let the current menu callback finish before opening another failure prompt.
	request_close.call_deferred()
