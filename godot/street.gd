extends RefCounted

# Both the main calendar and the independent street walk begin on a Saturday.
const STOPS = [10*60, 16*60+50, 17*60+30, 18*60+10]
const PIANO = Vector2(3,-2.1)
const WEST = Rect2(-16,-11.5,32,20.92)
const Plan = preload('res://estate_plan.gd')
const Paths = preload('res://estate_paths.gd')
const ESTATE = Plan.ESTATE
const DISTRICT = Plan.DISTRICT
const Yard = preload('res://estate_yard.gd')
const Parks = preload('res://estate_parks.gd')
const Honmachi = preload('res://honmachi.gd')
var neighbors = preload('res://neighbors.gd').new()
var errands = preload('res://errands.gd').new()
const CANAL = Rect2(-11,5,22,1.8)
const BRIDGE = Rect2(-1.4,5,2.8,1.8)
const SIGHTS = {'西街邮筒':Vector2(-13,-1.8),'东街花摊':Vector2(13,-1.8),'川岸绘马':Vector2(7,8.95)}
const FIXTURES = [Rect2(-13.45,-2.3,.9,1),Rect2(11.65,-2.38,2.7,1.16),Rect2(5.55,8.48,2.9,.94),
	Rect2(-4.55,4.38,3.15,.62),Rect2(1.4,4.38,3.15,.62)]
const TIMETABLE = preload('res://data/story/timetable.tres')
const QUEST = preload('res://data/story/mystery.tres')
static var NAMES: Array[String] = []
static var PLACES: Array[Vector2] = []
static var LABELS: Array[String] = []
static var schedules := {}
static var MEMORIES = QUEST.memories
static var DETAILS = QUEST.details
static var LETTER = QUEST.letter
# Main-story tokens are persisted verbatim in existing notebooks.
const RUMOR = '坂口只说没等到人'
const KEY_CLUE = '蓝白绳的钥匙，黄珠缺角'
const LAMP = '源叔 · 挂灯前在木廊拾珠'
const RUNNER = '秋 · 三浦在廊尾比了个五'
const RETURNED = '三浦回家了 · 迟到五分钟？'
const SPLINTER = '琴盖绒布里嵌着黄色碎片'
const CORRECTION = '奈绪划掉了「离家」二字'
static var REVISITS = QUEST.revisits
static var ANSWERS = QUEST.answers

static func _static_init():
	for stop in TIMETABLE.stops:
		PLACES.append(stop.position)
		LABELS.append(stop.label)
	for schedule in TIMETABLE.schedules:
		NAMES.append(schedule.resident)
		schedules[schedule.resident] = schedule
		assert(schedule.saturday.size() == STOPS.size() and schedule.sunday.size() == STOPS.size() and schedule.school_days.size() == STOPS.size())

var day := 0
var slot := 1
var state := 'meeting'
var choice := false
var text := ''
var clues: Array[String] = []
var calendar := false
var opening := ''
var witness := ''
var reported_day := -1

func snapshot() -> Dictionary:
	return {day=day,slot=slot,state=state,choice=choice,text=text,clues=clues.duplicate(),calendar=calendar,opening=opening,witness=witness,reported_day=reported_day,errands=errands.snapshot()}

func restore(data: Dictionary):
	day = data.day
	errands.restore(data.errands)
	slot = data.slot
	state = data.state
	choice = data.choice
	text = data.text
	clues.assign(data.clues)
	calendar = data.calendar
	opening = data.opening
	witness = data.witness
	reported_day = data.reported_day

func location(who: String,at: int) -> int:
	if day == reported_day+1 and reported_day >= 0 and at == 1 and who == witness:
		return schedules[who].rendezvous
	return schedules[who].location(day,at)

static func region_bounds(p: Vector2) -> Rect2:
	if p.x < WEST.position.x: return Plan.TOWN
	return ESTATE if p.x >= ESTATE.position.x else WEST

static func blocked(p: Vector2,from: Vector2) -> bool:
	if p.x < WEST.position.x: return Honmachi.blocked(p)
	if p.x >= ESTATE.position.x:
		if Paths.blocked(p): return true
		var section = Plan.zone(p)
		var offset: Vector2 = p-Plan.CENTERS[section]
		if absf(offset.y) > 9 or absf(offset.x) > 23: return false
		for block in (Yard.BLOCKS if section == 1 else Parks.BLOCKS):
			if block.has_point(p): return true
		return false
	if CANAL.has_point(p): return not BRIDGE.has_point(p)
	for fixture in FIXTURES:
		if fixture.has_point(p): return true
	# The old stop was walkable; a returning player may be standing on the pole.
	var pole = Vector2(5.5,2.6)
	var d = p.distance_squared_to(pole)
	return d < .28*.28 and d <= from.distance_squared_to(pole)

func point(who: String) -> Vector2:
	if who in Honmachi.SIGHTS: return Honmachi.SIGHTS[who]
	if who in neighbors.NAMES: return neighbors.point(who)
	if who in Yard.SIGHTS: return Yard.SIGHTS[who]
	if who in Parks.SIGHTS: return Parks.SIGHTS[who]
	if who in SIGHTS: return SIGHTS[who]
	return PIANO if who == '钢琴' else PLACES[location(who,slot)]

func nao() -> Vector2:
	return point('奈绪')

func sync_clock(minutes: float) -> bool:
	var next_day = floori(minutes/1440)
	var next_slot = maxi(0,STOPS.bsearch(int(minutes)%1440,false)-1)
	if day == next_day and slot == next_slot: return false
	day = next_day
	slot = next_slot
	return true

func next_stop(minutes: float) -> float:
	var midnight = day*1440
	for stop in STOPS:
		if midnight+stop > minutes: return midnight+stop
	return midnight+1440+STOPS[0]

func wait_next():
	if choice or text != '': return
	slot = (slot + 1) % STOPS.size()
	if slot == 0:
		day += 1
		errands.morning()

func at_time(i: int) -> String:
	return '%s %02d:%02d' % ['◆' if i == slot else '◇',STOPS[i]/60,STOPS[i]%60]

func agenda() -> String:
	var s = '奈绪的日历   ·   周' + '六日一二三四五'[day%7]
	for i in STOPS.size(): s += '\n'+at_time(i)+'  '+LABELS[location('奈绪',i)]
	for who in ['源叔','秋']: s += '\n'+who+'  ·  '+LABELS[location(who,slot)]
	s += '\n\n调查手册  ·  %d 条' % clues.size()
	return s+'\n'+('尚无线索' if not clues else clues.back())

func target(p: Vector2) -> String:
	var dist = 1.65
	var result = ''
	if not WEST.has_point(p):
		result = neighbors.target(p)
		if result: dist = p.distance_to(neighbors.point(result))
		var sites = Yard.SIGHTS if Plan.zone(p) == 1 else Parks.SIGHTS
		if p.x < WEST.position.x: sites = Honmachi.SIGHTS
		for sight in sites:
			var gap = p.distance_to(sites[sight])
			if gap < dist:
				dist = gap
				result = sight
		return result
	for sight in SIGHTS:
		if p.distance_squared_to(SIGHTS[sight]) < dist*dist: return sight
	for who in ['奈绪','钢琴','源叔','秋']:
		var d = p.distance_to(point(who))
		if d < dist:
			dist = d
			result = who
	return result

func objective_target() -> String:
	match state:
		'search': return '钢琴'
		'lamp','runner': return witness
		'home':
			if not opening: return '奈绪'
			if opening == 'key' and SPLINTER not in clues: return '钢琴'
			if opening == 'ask' and CORRECTION not in clues: return '奈绪'
			if witness and REVISITS[witness][int(opening == 'ask')] not in clues: return witness
	return '奈绪'

func objective() -> String:
	var who = objective_target()
	if state == 'home':
		if who == '钢琴': return QUEST.inspect_again
		if who == '奈绪' and CORRECTION not in clues and opening == 'ask': return QUEST.confirm
		if who == '奈绪': return QUEST.completed
		return QUEST.revisit % [who,LABELS[location(who,slot)]]
	if who == '钢琴': return QUEST.investigate
	return QUEST.find_resident % [who,LABELS[location(who,slot)]]

func decision_text() -> String:
	var result = '尚未选择'
	if opening == 'key': result = QUEST.key_decision
	elif opening == 'ask': result = QUEST.ask_decision
	elif state != 'meeting': result = '开场未记录'
	if witness: result += ' · 证人：'+witness
	return result

func notebook(town):
	var impact = decision_text()
	if witness and opening:
		var rendezvous = LABELS[schedules[witness].rendezvous]
		impact += '。报平安次日 16:50，%s会在%s等你。错过也可以按日程回访。' % [witness,rendezvous]
	var options = {'选择影响  ·  '+decision_text():_read.bind(impact)}
	for who in NAMES:
		var place = location(who,slot)
		options[who+'  ·  '+LABELS[place]+'  /  '+TIMETABLE.stops[place].activity] = _diary.bind(town,who)
	for i in clues.size():
		var clue = clues[i]
		var detail = DETAILS.get(clue,clue)
		if witness and clue in REVISITS[witness]: detail = witness+'  「'+ANSWERS[witness][REVISITS[witness].find(clue)]+'」'
		options['线索 %02d  ·  %s' % [i+1,clue]] = _read.bind(detail)
	town.menu('调查手册  ·  失约  /  %s  ·  周%s  %s' % [objective(),'六日一二三四五'[day%7],at_time(slot)],options,notebook.bind(town))

func _diary(town,who: String):
	var options = {}
	for i in STOPS.size():
		var place = location(who,i)
		options[at_time(i)+'  ·  '+LABELS[place]+'  /  '+TIMETABLE.stops[place].activity] = _read.bind(who+'  「'+TIMETABLE.stops[place].dialogue+'」')
	town.menu(who+'的行程  ·  周'+'六日一二三四五'[day%7],options,_diary.bind(town,who))

func _read(note: String) -> String:
	return note

func key(code: int, p: Vector2):
	if code == KEY_J:
		calendar = not calendar
		return
	if choice:
		if code not in [KEY_1,KEY_2]: return
		choice = false
		if state == 'meeting':
			opening = 'ask' if code == KEY_2 else 'key'
			if opening == 'ask':
				state = 'ask'
				text = QUEST.question
			else: search()
		else:
			state = 'lamp' if code == KEY_1 else 'runner'
			witness = '源叔' if code == KEY_1 else '秋'
			text = QUEST.phone
		return
	if code == KEY_T: wait_next()
	if code != KEY_F: return
	if text != '':
		text = ''
		return
	open(target(p))

func open(who: String):
	if not who: return
	if who in neighbors.NAMES:
		text = who+'  「'+neighbors.chat(who)+'」'
		return
	if who in Honmachi.NOTES:
		text = Honmachi.NOTES[who]
		return
	if who in Yard.NOTES or who in Parks.NOTES:
		text = Yard.NOTES[who] if who in Yard.NOTES else Parks.NOTES[who]
		return
	if who in MEMORIES:
		var memory = MEMORIES[who]
		text = DETAILS[memory]
		if memory not in clues:
			clues.append(memory)
			for sight in MEMORIES:
				if MEMORIES[sight] not in clues: return
			if LETTER not in clues:
				clues.append(LETTER)
				text += '\n'+LETTER+'  ·  已收入调查手册'
		return
	if state == 'home' and who == objective_target():
		if who == '钢琴':
			clues.append(SPLINTER)
			text = QUEST.fragment % witness
			return
		if who == '奈绪' and opening == 'ask' and CORRECTION not in clues:
			clues.append(CORRECTION)
			text = QUEST.clarification % witness
			return
		if who == witness:
			var branch = int(opening == 'ask')
			clues.append(REVISITS[who][branch])
			text = who+'  「'+ANSWERS[who][branch]+'」'
			return
	match who:
		'钢琴':
			if state == 'search':
				state = 'found'
				clues.append(KEY_CLUE)
				text = QUEST.discovery
			else: text = QUEST.poster
		'奈绪':
			match state:
				'meeting':
					text = QUEST.meeting
					choice = true
				'ask': search()
				'found':
					text = QUEST.found
					choice = true
				'report':
					state = 'home'
					reported_day = day
					clues.append(RETURNED)
					text = QUEST.report
				'home': text = '奈绪  「'+TIMETABLE.stops[location(who,slot)].dialogue+'」'
				_: text = '奈绪  「' + objective() + '。要是我不在，就翻翻行程表。」'
		'源叔','秋':
			if state in ['lamp','runner'] and who == witness:
				state = 'report'
				if who == '源叔':
					clues.append(LAMP)
					text = QUEST.lamp
				else:
					clues.append(RUNNER)
					text = QUEST.runner
			else: text = who+'  「'+TIMETABLE.stops[location(who,slot)].dialogue+'」'

func search():
	state = 'search'
	clues.append(RUMOR)
	text = QUEST.search
