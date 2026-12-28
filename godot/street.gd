extends RefCounted

# Street time only advances by waiting. April 13, 1996 is Saturday.
const STOPS = [10*60, 16*60+50, 17*60+30, 18*60+10]
const PIANO = Vector2(3,-2.1)
const GEN = Vector2(-6,1.8)
const AKI = Vector2(6,-1.6)
const NAMES = ['奈绪','源叔','秋']
const PLACES = [Vector2(-4,-1.8),Vector2(0,2.4),Vector2(5,1.7),GEN,Vector2(-7,-1.6),Vector2(-2.4,2.45),AKI,Vector2(2.55,2.3),Vector2(-1.1,-1.5)]
const LABELS = ['唱片店','会所木廊','北山站牌','木廊西侧','茶房','西廊灯下','刨冰店东侧','木廊东侧','唱片店东侧']
# Saturday, Sunday and school days. Each place belongs to one resident so
# callbacks can change a shift without blocking someone else's conversation.
const ROUTES = {
	'奈绪':[[0,0,1,2],[1,1,0,2],[2,0,0,1]],
	'源叔':[[4,3,5,4],[3,4,5,3],[5,4,3,5]],
	'秋':[[7,6,8,7],[8,7,6,8],[6,8,7,6]]}
const ACTIVITIES = ['替店里理唱片','在木廊听新买的磁带','等北山行的巴士','给灯笼换灯芯','送还茶壶','校对挂灯表','买一杯柠檬冰','沿着木廊折返跑','给跑步计时']
const CHAT = ['进了几张二手唱片。封套上还有前任主人的名字呢。','耳机分你一边。这里的风刚好。','再晚一班，就赶不上家里的晚饭了。','会所那段木廊，是从山上的旧分校搬来的。','茶房的婆婆借了把大壶，挂灯的人都有热茶喝了。','挂灯得从西头开始，不然暗下来就看不清钉子了。','跑完第二圈，这杯冰就化得正好。','木廊这一头是折返点。再跑一圈就回去。','从这儿跑到木廊，看看今天能不能快一点。']
const RUMOR = '坂口只说没等到人'
const KEY_CLUE = '蓝白绳的钥匙，黄珠缺角'
const LAMP = '源叔 · 挂灯前在木廊拾珠'
const RUNNER = '秋 · 三浦在廊尾比了个五'
const RETURNED = '三浦回家了 · 迟到五分钟？'
const SPLINTER = '琴盖绒布里嵌着黄色碎片'
const CORRECTION = '奈绪划掉了「离家」二字'
const DETAILS = {
	RUMOR:'转述 · 奈绪听坂口说没等到三浦。「离家」是街坊的猜测。',
	KEY_CLUE:'亲见 · 刨冰店前，旧钢琴盖下的钥匙。蓝白绳上串着一颗缺角的黄珠。',
	LAMP:'证词 · 源叔挂灯前捡到黄珠，搁在钢琴上。他没有说看见过三浦。',
	RUNNER:'证词 · 秋跑第二圈时看见三浦在廊尾系鞋带，比了个五。手势的含义不明。',
	RETURNED:'电话 · 拓也报平安。三浦说自己只迟了五分钟，和坂口等到天黑的说法对不上。',
	SPLINTER:'复查 · 碎片正好合上珠子的缺口。它什么时候掉进琴盖，仍不清楚。',
	CORRECTION:'更正 · 奈绪重新问过坂口。坂口只说人没来，从没说过三浦离家。'}
const REVISITS = {
	'源叔':['源叔 · 挂灯表没记拾物时间','源叔 · 已向茶房澄清传闻'],
	'秋':['秋 · 跑步时没看清钥匙','秋 · 已向跑友澄清传闻']}
const ANSWERS = {
	'源叔':['挂灯表只记了点灯的钟点。那颗珠子几时掉的，我可说不准。','我去茶房说清楚了。老板娘说，下回先问问孩子自己。'],
	'秋':['我跑得快，没看见他带没带钥匙。那块碎片先替他留着吧。','我跟跑友说了，别再传他离家的事。明天还是照常等他。']}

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
	return {day=day,slot=slot,state=state,choice=choice,text=text,clues=clues.duplicate(),calendar=calendar,opening=opening,witness=witness,reported_day=reported_day}

func restore(data: Dictionary):
	day = data.day
	slot = data.slot
	state = data.state
	choice = data.choice
	text = data.text
	clues.assign(data.clues)
	calendar = data.calendar
	# Old saves didn't distinguish the two openings once the search began.
	opening = data.get('opening','ask' if state == 'ask' else '')
	witness = data.get('witness','')
	if not witness:
		if state == 'lamp' or LAMP in clues: witness = '源叔'
		elif state == 'runner' or RUNNER in clues: witness = '秋'
	reported_day = data.get('reported_day',day if state == 'home' else -1)

func location(who: String,at: int) -> int:
	if day == reported_day+1 and reported_day >= 0 and at == 1 and who == witness:
		return 5 if who == '源叔' else 7
	return ROUTES[who][mini(day%7,2)][at]

func point(who: String) -> Vector2:
	return PIANO if who == '钢琴' else PLACES[location(who,slot)]

func nao() -> Vector2:
	return point('奈绪')

func wait_next():
	if choice or text != '': return
	slot = (slot + 1) % STOPS.size()
	if slot == 0: day += 1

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
		if who == '钢琴': return '已报平安 · 复查钢琴'
		if who == '奈绪' and CORRECTION not in clues and opening == 'ask': return '已报平安 · 找奈绪核实'
		if who == '奈绪': return '失约  ·  三浦已经回家'
		return '回访%s · %s' % [who,LABELS[location(who,slot)]]
	if who == '钢琴': return '调查刨冰店前的钢琴'
	return '找%s  /  %s' % [who,LABELS[location(who,slot)]]

func decision_text() -> String:
	var result = '尚未选择'
	if opening == 'key': result = '认出钥匙 → 报平安后复查钢琴'
	elif opening == 'ask': result = '追问传闻 → 报平安后请奈绪更正'
	elif state != 'meeting': result = '开场未记录'
	if witness: result += ' · 证人：'+witness
	return result

func notebook(town):
	var impact = decision_text()
	if witness and opening:
		var rendezvous = '西廊灯下' if witness == '源叔' else '木廊东侧'
		impact += '。报平安次日 16:50，%s会在%s等你。错过也可以按日程回访。' % [witness,rendezvous]
	var options = {'选择影响  ·  '+decision_text():_read.bind(impact)}
	for who in NAMES:
		var place = location(who,slot)
		options[who+'  ·  '+LABELS[place]+'  /  '+ACTIVITIES[place]] = _diary.bind(town,who)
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
		options[at_time(i)+'  ·  '+LABELS[place]+'  /  '+ACTIVITIES[place]] = _read.bind(who+'  「'+CHAT[place]+'」')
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
				text = '律  「坂口亲口说三浦离家了？」'
			else: search()
		else:
			state = 'lamp' if code == KEY_1 else 'runner'
			witness = '源叔' if code == KEY_1 else '秋'
			text = '奈绪  「我去打个电话。等会儿碰头。」'
		return
	if code == KEY_T: wait_next()
	if code != KEY_F: return
	if text != '':
		text = ''
		return
	open(target(p))

func open(who: String):
	if not who: return
	if state == 'home' and who == objective_target():
		if who == '钢琴':
			clues.append(SPLINTER)
			text = '琴盖下  ·  有块黄色碎片，正好合上珠子的缺口。去问问%s吧。' % witness
			return
		if who == '奈绪' and opening == 'ask' and CORRECTION not in clues:
			clues.append(CORRECTION)
			text = '奈绪  「你问得对。我又问过坂口，他没说过离家。也跟%s说一声吧。」' % witness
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
				text = '琴盖下  ·  蓝白绳缠着一把钥匙。黄珠子磕掉了一角。'
			else: text = '旧钢琴  ·  琴身贴着一张泛黄的北山春祭海报。'
		'奈绪':
			match state:
				'meeting':
					text = '奈绪  「昨天坂口等到天黑。都说三浦离家了……律，你还记得他的钥匙吗？」'
					choice = true
				'ask': search()
				'found':
					text = '奈绪  「是他的！昨晚源叔在木廊挂灯，秋在跑步。我们找谁打听？」'
					choice = true
				'report':
					state = 'home'
					reported_day = day
					clues.append(RETURNED)
					text = '奈绪  「拓也来电话了，三浦回家了。他问坂口：我才迟了五分钟，你怎么就走了？」'
				'home': text = '奈绪  「'+CHAT[location(who,slot)]+'」'
				_: text = '奈绪  「' + objective() + '。要是我不在，就翻翻行程表。」'
		'源叔','秋':
			if state in ['lamp','runner'] and who == witness:
				state = 'report'
				if who == '源叔':
					clues.append(LAMP)
					text = '源叔  「那颗缺角的珠子？挂灯前在木廊捡的。我搁在琴上，等人来找。」'
				else:
					clues.append(RUNNER)
					text = '秋  「第二圈，三浦还在木廊尽头系鞋带。我喊坂口在等，他朝我比了个五。」'
			else: text = who+'  「'+CHAT[location(who,slot)]+'」'

func search():
	state = 'search'
	clues.append(RUMOR)
	text = '奈绪  「坂口只说人没来。昨晚收摊，钢琴盖里有东西滚。能帮我看看吗？」'
