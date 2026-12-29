extends RefCounted

const Bag = preload('res://bag.gd')
const ALTAR = Vector2(0,-6.65)
const GATE = Vector2(2.15,-5.9)
const BOX = AABB(Vector3(-.84,.6,-7.22),Vector3(3.83,1.12,.82))
const COURT = Vector2(-4.8,1.4)
const STEPS = ['修补供奉台','重挂铃绳','点亮长明灯']
const COSTS = [{Bag.WOOD:12,Bag.STONE:6},{Bag.RADISH:3,Bag.CARROT:2},{Bag.GLASS:4,Bag.HONEY:1}]
const MESSAGES = ['供奉台修好了，漆木格栅焕然一新。','铃绳重新挂上了。檐下又有了风声。','灯火重燃。以后每天来取一份肥料。']
var stage := 0
var last_gift := -1

func near(p: Vector2) -> bool:
	return p.distance_squared_to(ALTAR) <= 1.35*1.35

func hint() -> String:
	return '供奉板 · '+(STEPS[stage] if stage < STEPS.size() else '祈愿')

func objective(town) -> String:
	if stage == STEPS.size():
		return '神社 · 今日已祈愿' if last_gift == town.today() else '神社 · 可领肥料'
	var text = '神社 · '+STEPS[stage]+'\n'
	for id in COSTS[stage]:
		text += '%s%d/%d ' % [Bag.NAMES[id],town.bag.carried.available(id),COSTS[stage][id]]
	return text.strip_edges()

func menu(town):
	if town.wild:
		town.wild.ui.offerings(town.wild)
		return
	var choices = {}
	var title = '正殿前供奉板  ·  修复 %d / %d' % [stage,STEPS.size()]
	if stage == STEPS.size():
		choices['今日已领 · 明天再来' if last_gift == town.today() else '祈愿 · 领取肥料 × 1'] = _blessing.bind(town)
	else:
		title += '  ·  随身未锁定 / 所需'
		for i in range(stage,STEPS.size()):
			var label = ('供奉  ·  ' if i == stage else '待修  ·  ')+STEPS[i]
			for id in COSTS[i]:
				label += '     %s  %d/%d' % [Bag.NAMES[id],town.bag.carried.available(id),COSTS[i][id]]
			choices[label] = _offer.bind(town,i)
	town.menu(title,choices,menu.bind(town))

func _offer(town,i: int) -> String:
	if i != stage: return '请先完成「'+STEPS[stage]+'」'
	if not town.bag.trade(COSTS[i],{}): return '供品不足 · 请带齐未锁定的物品'
	stage += 1
	var altar = town.cabin.altar
	altar.finish = stage+1
	town.cabin.touch_piece(altar)
	town.refresh_house()
	town.autosave_due = true
	town.commands.repeatable = false
	return MESSAGES[i]

func _blessing(town) -> String:
	if last_gift == town.today(): return '今天已经祈愿过了'
	if not town.bag.give(Bag.FERTILIZER,1): return '背包装不下，腾出空间再来'
	last_gift = town.today()
	town.autosave_due = true
	return '获得肥料 × 1'

func draw(a):
	for p in [ALTAR,GATE]:
		var z = p.y-.54
		a.box(p.x,.12,z,.46,.24,.44,'77736d')
		a.box(p.x,.94,z,.15,1.68,.15,'805339')
		a.box(p.x,1.68,z,.23,.1,.23,'bb833f')
		a.box(p.x,1.29,z,1.68,.56,.19,'48372d')
		for side in [-1,1]:
			a.box(p.x+side*.72,1.28,z,.052,.512,.21,'a16b3d')
			for y in [1.08,1.5]: a.box(p.x+side*.72,y,z,.042,.042,.233,'e8b563')
			for j in 3: a.box(p.x,1.73-j*.054,z+side*(.04+.086*j),1.94,.079,.097,'51626d')
		a.box(p.x,1.806,z,2.01,.087,.116,'819291')
		for face in [-1,1]:
			a.sign_text('北山登山口',Vector3(p.x,1.29,z+face*.105),.25,PI if face<0 else 0.0)

