extends RefCounted

signal day_changed(day: int)

var date_origin := Time.get_unix_time_from_datetime_string('1996-04-06T00:00:00')
var minutes := 15*60+36.0
var speed := 1.0

func today() -> int:
	return floori(minutes/1440)

func season(day: int) -> String:
	var month = Time.get_date_dict_from_unix_time(date_origin+day*86400).month
	return '冬春夏秋'[month/3%4]

func weather(day: int) -> String:
	var roll = posmod(hash(day+19960406),100) if day else 99
	if roll < 28: return '雪' if season(day) == '冬' else '雨'
	return '阴' if roll < 50 else '晴'

func advance(town,amount: float):
	if town.wild:
		town.wild.advance(amount)
		return
	var target = minutes+amount
	var day = today()
	if target >= (day+1)*1440:
		var regrown = false
		while target >= (day+1)*1440:
			town.life.planner.close_day(town)
			day += 1
			minutes = day*1440.0
			town.farm.new_day(day,weather(day),season(day))
			if town.supplies.new_day(day,town.positions[0] if town.mystery or town.precinct.active else town.player): regrown = true
			town.life.new_day(town)
		town.refresh_farm()
		town.refresh_life()
		if regrown and not town.mystery and not town.precinct.active: town.supply_layer = town.redraw(town.supplies,town.supply_layer)
		town.controls_dirty = true
		day_changed.emit(day)
		town.autosave_due = true
	minutes = target
