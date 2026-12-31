extends RefCounted

var controls_position := Vector2.INF
var controls_in_pack := false
var last_modal := false
var last_busy := false
var last_reading := false
var wild_cash := -1
var clock_key := Vector4i(-1,-1,-1,-1)
var date_stamp := -1
var date_text := ''
var conditions := ''
var mission_mode := ''
var mission_key := Vector4i.ZERO
var mission_detail := ''
var wild_seals := -1
var farm_line := ''
var tracker := ''
var plot := ''
var agenda_key := Vector4i.ZERO
var agenda_last := ''
var agenda_witness := ''

func sync(town):
	_clock(town)
	var hud = town.hud
	var editing = town.cabin.editing
	var modal = town.pack.visible or town.commands.visible or town.styling or town.atlas.visible or (town.wild and town.wild.naming)
	var reading = town.mystery and (town.story.calendar or not town.story.text.is_empty())
	var busy = town.session.pending.is_valid() or town.session.preparing
	hud.field.visible = not modal
	town.pack_button.visible = not (modal or reading or busy or editing) and (not town.mystery or town.wild != null)
	var field = town.wild and not (modal or reading or busy or editing)
	var normal = not modal and not town.mystery and (editing or not town.wild and not town.precinct.active)
	if field: town.hotbar.sync_field(town.wild)
	elif normal: town.hotbar.sync()
	town.hotbar.visible = normal or field
	town.minimap.sync(modal or reading or editing and town.wild != null)
	var dirty = town.controls_dirty
	var resolve = dirty or controls_position != town.player or town.pack.visible != controls_in_pack
	if resolve:
		if dirty: town.life.planner.summary = ''
		controls_position = town.player
		controls_in_pack = town.pack.visible
		town.controls.resolve(town)
		town.controls_dirty = false
		if town.pack.visible and town.pack.guide != town.controls.support:
			town.pack.guide = town.controls.support
			town.pack.queue_redraw()
		if town.commands.visible: town.commands.open(town.controls,town.key)
	if resolve or modal != last_modal or busy != last_busy or reading != last_reading:
		last_modal = modal
		last_busy = busy
		last_reading = reading
		hud.prompt(town.controls,modal,busy or reading,town.hotbar.visible)
		if reading: hud.basics.hide()
		hud.sync_actions(town,field and not editing)
	_mission(town,dirty)
	_message(town,modal)

func _message(town,modal: bool):
	var info = ''
	if not modal:
		if town.remaining > 0: info = town.notice
		if not info and town.mystery: info = town.story.text
	town.hud.show_message(info,town.hotbar)

func _clock(town):
	var now = town.street_time()
	var preview = town.development.preview() if town.development and not town.night_rain else null
	var minute = 1200 if town.night_rain else (preview.minute if preview else now)
	if town.climate.light_minute != minute: town.climate.light_at(town,minute)
	var fixed = town.static_street()
	var day = town.story.day if fixed else town.today()
	var mode = 2 if town.night_rain else int(fixed)
	var sky = town.climate.sky
	var key = Vector4i(day,now,town.quarter,mode)
	if preview: key = Vector4i(0,minute,town.development.preview_index,3)
	var weather_preview = town.development and not town.climate.preview.is_empty()
	if weather_preview: key.w += 4
	if town.clock.base_year == town.clock.STORY_YEAR: key.w += 8
	if key == clock_key and conditions == sky: return
	conditions = sky
	var weather_label = ('调试·' if weather_preview else '')+sky
	clock_key = key
	var label = town.hud.clock
	var stamp = town.clock.date_origin+86400*day
	if stamp != date_stamp:
		date_stamp = stamp
		var date = Time.get_date_dict_from_unix_time(stamp)
		date_text = '%s.%02d.%02d' % [town.clock.era,date.month,date.day]
	if town.night_rain:
		label.text = '%s　雨夜预览 · 实际 %02d:%02d　朝%s' % [date_text,now/60,now%60,town.COMPASS[town.quarter]]
	elif preview:
		label.text = '%s　预览 %02d:%02d %s　·　F12 恢复' % [town.clock.era,minute/60,minute%60,preview.name]
	else:
		label.text = '%s　%02d:%02d　%s · %s　朝%s' % [date_text,now/60,now%60,'静时' if fixed else town.season(day),weather_label,town.COMPASS[town.quarter]]
	if preview and weather_preview: label.text += '　'+weather_label

func _changed(mode: String,key: Vector4i,detail := '') -> bool:
	if mission_mode == mode and mission_key == key and mission_detail == detail: return false
	mission_mode = mode
	mission_key = key
	mission_detail = detail
	return true

func _mission(town,dirty: bool):
	var hud = town.hud
	var shrine = town.precinct
	var wild = town.wild
	if hud.book.visible != (town.mystery and town.story.calendar):
		hud.book.visible = town.mystery and town.story.calendar
		dirty = true
	if shrine.active and dirty:
		hud.title.text = '北山神社　·　'+('里世界' if shrine.other else '表世界')
	if town.cabin.editing:
		hud.title.text = '住宅平面图　·　0.25 米'
		_farm(town)
	elif wild and shrine.active:
		var target = wild.target()
		var key = Vector4i(int(wild.energy),int(wild.food),target.x,target.z)
		var mode = 'hall' if shrine.inside else ('other' if wild.other else 'wild')
		if shrine.inside: key = Vector4i(key.x,key.y,shrine.stage,0)
		if _changed(mode,key,wild.held) or dirty or wild_seals != shrine.seals.size() or wild_cash != town.story.errands.cash:
			wild_cash = town.story.errands.cash
			wild_seals = shrine.seals.size()
			hud.mission.text = wild.ui.status(wild)
	elif shrine.active and not town.cabin.editing:
		if shrine.inside:
			if _changed('inside',Vector4i(shrine.stage,0,0,0)):
				hud.mission.text = '正殿　·　侧室修缮 %d / 4\n南侧正门通往参道' % shrine.stage
		else:
			var altitude = roundi(town.feet[0].y-town.Mountain.footing(shrine.GROUNDS['北山山道']))
			if _changed('trail',Vector4i(altitude,shrine.seals.size(),int(shrine.other),0)):
				hud.mission.text = '距山脚高差 %d 米　·　四方印 %d / 4\n' % [altitude,shrine.seals.size()]+('山顶照镜返回表世界' if shrine.other else '沿御神道登顶　·　点击小地图选路')
	elif town.mystery: _street(town,dirty)
	else:
		if dirty: hud.title.text = '北山神社'
		_farm(town)

func _street(town,dirty: bool):
	var story = town.story
	var hud = town.hud
	var district = town.minimap.zone(town.player)
	var shop = town.world.shops.active
	var key = Vector4i(district,story.day,story.slot,story.clues.size())
	var unit = 0
	if shop:
		if shop.address.kind == 'flat':
			var lateral = shop.local_point(town.player).x-shop.address.center.x
			unit = 1 if lateral < -2 else (2 if lateral > 2 else 0)
		key = Vector4i(district,roundi(shop.address.center.x*2),roundi(shop.address.center.y*2),shop.visible_level*3+unit)
	if _changed('shop' if shop else 'street',key,story.state) or dirty:
		hud.title.text = '鸣坂　·　'+town.minimap.ZONES[district] if district else ('旧商街　·　经营' if town.wild else '旧商街　·　鸣坂异闻「失约」')
		if shop:
			var lot = shop.address
			var plan = preload('res://estate_plan.gd')
			var side = plan.FRONTS.find(lot.facing)
			var exit = '一楼%s门出街' % plan.SIDES[side]
			if lot.floors > 1: exit = '%s侧楼梯　向%s上楼　·　' % [plan.SIDES[(side+1)%4],plan.SIDES[(side+2)%4]]+exit
			if lot.kind == 'flat':
				var floor_no = shop.visible_level+1
				if unit:
					exit = '%d0%d 室　·　向%s回公共过道' % [floor_no,unit,plan.SIDES[(side+(1 if unit == 1 else 3))%4]]
				elif floor_no == lot.floors:
					exit = '公共楼梯　向%s下　·　%d01 / %d02 室' % [plan.SIDES[side],floor_no,floor_no]
				else:
					exit = '公共楼梯　向%s上　·　%d01 / %d02 室' % [plan.SIDES[(side+2)%4],floor_no,floor_no]
			hud.mission.text = '%s　·　%d / %d 层\n%s' % [lot.title,shop.visible_level+1,lot.floors,exit]
		elif district == town.Street.Plan.HONMACHI:
			hud.mission.text = '北 · 鸣坂站　南 · 河堤公园\n西 · 高中　跨区 · 全局地图'
		else: hud.mission.text = story.errands.status(town.wild) if district else story.objective()
		if town.wild and (shop or not district): hud.mission.text += '\n零钱 ¥%d' % story.errands.cash
	if not story.calendar: return
	var agenda = Vector4i(story.day,story.slot,story.reported_day,story.clues.size())
	var last = story.clues.back() if story.clues else ''
	if agenda != agenda_key or last != agenda_last or story.witness != agenda_witness or not hud.book.text:
		agenda_key = agenda
		agenda_last = last
		agenda_witness = story.witness
		hud.book.text = story.agenda()

func _farm(town):
	var bar = town.hotbar
	var editing = town.cabin.editing
	var line = town.cabin.status if editing else town.farm.status()
	if bar.stage == 1: line = '选择建筑工具\n整屋落成含地板、墙、门窗与屋顶'
	elif bar.stage == 2:
		if bar.tool == town.Cabin.FURNISH: line = '选择家具 · 在地板上摆放\n'+town.controls.binding(&'notebook')+' 可切换半墙 / 全墙或确认改建'
		else: line = bar.tools[bar.tool]+' · 选择构件'
	var summary = '' if editing else town.life.planner.tracker(town)
	var preview = '' if editing else town.farm.preview(town.player)
	if mission_mode == 'farm' and farm_line == line and tracker == summary and plot == preview: return
	mission_mode = 'farm'
	farm_line = line
	tracker = summary
	plot = preview
	if not editing:
		line += '\n'+summary
		if preview: line += '\n'+preview
	town.hud.mission.text = line
