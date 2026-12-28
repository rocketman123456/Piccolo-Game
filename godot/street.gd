extends RefCounted

# Each stop is an explicit wait destination. Walking, examining and talking never tick the clock.
const STOPS = [10*60, 16*60+50, 17*60+30, 18*60+10]
const PLACES = [Vector2(-4,-1.8), Vector2(0,2.4), Vector2(5,1.7)]
const LABELS = ['唱片店','会所木廊','北山站牌']
const PIANO = Vector2(3,-2.1)
const GEN = Vector2(-6,1.8)
const AKI = Vector2(6,-1.6)
var day := 0
var slot := 1
var state := 'meeting'
var choice := false
var text := ''
var clues: Array[String] = []
var calendar := false

func schedule() -> Array:
	# 13 April 1996 is Saturday. On Sunday the record shop opens late.
	match day % 7:
		0: return [0,0,1,2]
		1: return [1,1,0,2]
		_: return [2,0,0,1]

func nao() -> Vector2:
	return PLACES[schedule()[slot]]

func wait_next():
	if choice or text != '': return
	slot = (slot + 1) % STOPS.size()
	if slot == 0: day += 1

func agenda() -> String:
	var s = '奈绪的日历   ·   周' + '六日一二三四五'[day%7]
	for i in STOPS.size():
		s += '\n%s  %02d:%02d    %s' % ['◆' if i == slot else '◇',STOPS[i]/60, STOPS[i]%60, LABELS[schedule()[i]]]
	return s + '\n\n调查手册\n' + ('尚无线索' if clues.is_empty() else '\n'.join(clues))

func target(p: Vector2) -> String:
	var dist = 1.65
	var result = ''
	var actors = {'奈绪':nao(),'钢琴':PIANO,'源叔':GEN,'秋':AKI}
	for who in actors:
		var d = p.distance_to(actors[who])
		if d < dist:
			dist = d
			result = who
	return result

func objective() -> String:
	match state:
		'search': return '调查刨冰店前的钢琴'
		'lamp': return '去木廊西侧问源叔'
		'runner': return '去刨冰店东侧找秋'
		'home': return '失约  ·  三浦已经回家'
	return '找奈绪  /  ' + LABELS[schedule()[slot]]

func hint(p: Vector2,gamepad: bool) -> String:
	if choice:
		var options = ['认出钥匙','追问传闻'] if state == 'meeting' else ['问源叔','问秋']
		return ('A  %s    X  %s' if gamepad else '1  %s    2  %s') % options
	var use_key = 'A  ' if gamepad else 'F  '
	if text: return use_key+'继续'
	var who = target(p)
	if not who: return ''
	return use_key+('调查钢琴' if who == '钢琴' else '与%s交谈' % who)

func key(code: int, p: Vector2):
	if code == KEY_J:
		calendar = not calendar
		return
	if choice:
		if code not in [KEY_1,KEY_2]: return
		choice = false
		if state == 'meeting':
			if code == KEY_2:
				state = 'ask'
				text = '律  「坂口亲口说三浦离家了？」'
			else: search()
		else:
			state = 'lamp' if code == KEY_1 else 'runner'
			text = '奈绪  「我去打个电话。等会儿碰头。」'
		return
	if code == KEY_T: wait_next()
	if code != KEY_F: return
	if text != '':
		text = ''
		return
	match target(p):
		'钢琴':
			if state == 'search':
				state = 'found'
				clues.append('蓝白绳的钥匙，黄珠缺角')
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
					clues.append('三浦回家了 · 迟到五分钟？')
					text = '奈绪  「拓也来电话了，三浦回家了。他问坂口：我才迟了五分钟，你怎么就走了？」'
				'home': text = '奈绪  「钥匙，等见到他再亲手还吧。」'
				_: text = '奈绪  「' + objective() + '。要是我不在，就翻翻行程表。」'
		'源叔':
			text = '源叔  「会所那段木廊，是从山上的旧分校搬来的。」'
			if state == 'lamp':
				state = 'report'
				clues.append('源叔 · 挂灯前在木廊拾珠')
				text = '源叔  「那颗缺角的珠子？挂灯前在木廊捡的。我搁在琴上，等人来找。」'
		'秋':
			text = '秋  「今天想一路跑到北山的鸟居那儿。」'
			if state == 'runner':
				state = 'report'
				clues.append('秋 · 三浦在廊尾比了个五')
				text = '秋  「第二圈，三浦还在木廊尽头系鞋带。我喊坂口在等，他朝我比了个五。」'

func search():
	state = 'search'
	clues.append('坂口只说没等到人')
	text = '奈绪  「坂口只说人没来。昨晚收摊，钢琴盖里有东西滚。能帮我看看吗？」'
