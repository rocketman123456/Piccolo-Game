extends RefCounted

signal day_changed(day: int)

# Both calendar anchors start on Saturday, matching the resident schedules.
const MANAGEMENT_YEAR = 2006
const STORY_YEAR = 1995
var era := '200X'
var base_year := MANAGEMENT_YEAR
var date_origin := Time.get_unix_time_from_datetime_dict({year=base_year,month=4,day=1})
var minutes := 15*60+36.0
var speed := 1.0

func set_story_mode(is_story: bool):
	var year := STORY_YEAR if is_story else MANAGEMENT_YEAR
	if base_year == year: return
	base_year = year
	era = '199X' if is_story else '200X'
	date_origin = Time.get_unix_time_from_datetime_dict({year=base_year,month=4,day=1})

func year_label(year: int) -> String:
	return '%s 第%d年' % [era,year-base_year+1]

func period_label(period: String) -> String:
	return year_label(period.left(4).to_int())+' '+period.substr(5)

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
	preload('res://core/simulation/timeline.gd').advance(town,amount,town.wild)
