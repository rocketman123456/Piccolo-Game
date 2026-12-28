extends RefCounted

const Bag = preload('res://bag.gd')
const ANIMALS = {
	Bag.EGG: {title='母鸡',price=160,ration=1,z=.68},
	Bag.MILK: {title='奶牛',price=360,ration=2,z=2.12}}

# Feed covers one night only. Missed days never consume food or lose produce.
var stalls = {}

func snapshot() -> Dictionary:
	return stalls.duplicate(true)

func restore(data: Dictionary):
	stalls = data.duplicate(true)

func dawn(day: int,granary = null):
	for id in ANIMALS:
		if id not in stalls: continue
		var stall = stalls[id]
		if stall.fed >= 0 and stall.fed < day:
			stall.ready += 1
			stall.fed = -1
		if granary and stall.fed < 0 and granary.remove(Bag.FEED,ANIMALS[id].ration) >= 0:
			stall.fed = day

func overview() -> Dictionary:
	var summary := {hungry=0,feed=0,ready=0}
	for id in stalls:
		var stall = stalls[id]
		summary.ready += stall.ready
		if stall.fed < 0:
			summary.hungry += 1
			summary.feed += ANIMALS[id].ration
	return summary

func menu(town):
	var options = {}
	var summary := overview()
	if summary.hungry: options['一键投喂  ·  需饲料×%d  ·  先鸡后牛' % summary.feed] = feed_all.bind(town)
	if summary.ready: options['一键收取  ·  共%d件' % summary.ready] = collect_all.bind(town)
	if 'feeder' in town.farm.facilities.built:
		options['自动饲槽  ·  每晨先鸡后牛  ·  粮仓可用饲料%d' % town.bag.granary.available(Bag.FEED)] = town.open_chest.bind(town.bag.granary)
	for id in ANIMALS:
		var spec = ANIMALS[id]
		if id not in stalls:
			options['领养%s  ·  ¥%d  ·  每日饲料×%d → %s' % [spec.title,spec.price,spec.ration,Bag.NAMES[id]]] = adopt.bind(town,id)
		else:
			var stall = stalls[id]
			var label = '今天已喂' if stall.fed >= 0 else '投喂饲料×%d' % spec.ration
			options[spec.title+'  ·  '+label] = feed.bind(town,id)
			options['收取%s ×%d' % [Bag.NAMES[id],stall.ready]] = collect.bind(town,id)
	options['购买饲料 ×10  ·  ¥80'] = town.life._buy.bind(town.bag,{Bag.FEED:10},80)
	town.menu('东牧场  ·  ¥%d  ·  随身饲料 %d  ·  喂后次日出产，漏喂只停产' % [town.bag.coins,town.bag.carried.available(Bag.FEED)],options,menu.bind(town))

func adopt(town,id: int) -> String:
	if id in stalls: return '栏位已满'
	var spec = ANIMALS[id]
	if town.bag.coins < spec.price: return '余额不足'
	stalls[id] = {fed=-1,ready=0}
	town.bag.earn(-spec.price,'领养'+spec.title)
	town.refresh_life()
	return spec.title+'已入住田东 · 记得喂食'

func _feed(town,id: int) -> bool:
	if not town.bag.take(Bag.FEED,ANIMALS[id].ration): return false
	stalls[id].fed = town.today()
	return true

func feed(town,id: int) -> String:
	if stalls[id].fed >= 0: return '今天已喂过了'
	if not _feed(town,id): return '随身饲料不足，可在工作台制作'
	town.refresh_life()
	return '已喂食 · 明天可收取'+Bag.NAMES[id]

func feed_all(town) -> String:
	var fed := 0
	var missed := 0
	for id in ANIMALS:
		if id not in stalls or stalls[id].fed >= 0: continue
		if _feed(town,id): fed += 1
		else: missed += 1
	if fed: town.refresh_life()
	if not fed and not missed: return '没有待喂的动物'
	return '已喂%d只' % fed+(' · 随身饲料不足，仍有%d只待喂' % missed if missed else '')

func _take_produce(bag,id: int) -> int:
	var stall = stalls[id]
	var amount := mini(stall.ready,bag.carried.room(id,0))
	if amount and bag.give(id,amount):
		stall.ready -= amount
		return amount
	return 0

func collect(town,id: int) -> String:
	if not stalls[id].ready: return '还没有出产，记得每天喂食'
	var amount := _take_produce(town.bag,id)
	if not amount: return '背包已满，产品仍留在牧场'
	town.refresh_life()
	return '收取%s ×%d' % [Bag.NAMES[id],amount]

func collect_all(town) -> String:
	var left := 0
	var taken := 0
	for id in ANIMALS:
		if id not in stalls or not stalls[id].ready: continue
		taken += _take_produce(town.bag,id)
		left += stalls[id].ready
	if taken: town.refresh_life()
	if not taken and not left: return '暂无出产'
	return '收取%d件' % taken+(' · 背包已满，牧场保留%d件' % left if left else '')

func draw(a):
	const X = 7.86
	for id in stalls:
		var z: float = ANIMALS[id].z
		var stall = stalls[id]
		a.box(X,.03,z,1.3,.05,1.31,'afae60')
		for dx in [-.6,.6]:
			for dz in [-.6,.6]: a.box(X+dx,.235,z+dz,.09,.47,.09,'865139')
			a.box(X+dx,.32,z,.065,.08,1.18,'cd8a4d')
		a.box(X,.32,z-.6,1.2,.08,.065,'cd8a4d')
		a.box(X-.25,.13,z+.51,.52,.18,.19,'855039')
		if stall.fed >= 0: a.box(X-.25,.23,z+.51,.45,.055,.15,'ffcc59')
		if id == Bag.EGG: _chicken(a,X,z)
		else: _cow(a,X,z-.11)
		if stall.ready:
			a.box(X+.3,.15,z+.51,.17,.19,.15,'fff5db')
			if id == Bag.MILK: a.box(X+.3,.26,z+.51,.14,.05,.13,'5f8bc4')

func _chicken(a,x,z):
	for dx in [-.09,.09]:
		a.box(x+dx,.15,z,.045,.18,.05,'e18935')
		a.box(x+dx,.09,z+.04,.075,.05,.14,'f0a73f')
		a.box(x+dx*2,.34,z-.03,.09,.22,.25,'e6c99e')
	a.box(x,.33,z,.34,.27,.4,'fff6dc')
	a.box(x,.47,z-.22,.23,.15,.15,'ecd59f')
	a.box(x,.54,z+.14,.26,.27,.24,'fff6dc')
	a.box(x,.69,z+.14,.085,.12,.17,'c93e38')
	a.box(x,.51,z+.3,.1,.075,.1,'f59e3f')
	for dx in [-.08,.08]: a.box(x+dx,.57,z+.265,.045,.05,.03,'36283a')

func _cow(a,x,z):
	for dx in [-.21,.21]:
		for dz in [-.26,.26]:
			a.box(x+dx,.23,z+dz,.12,.36,.13,'fff2db')
			a.box(x+dx,.102,z+dz,.13,.095,.14,'403740')
	a.box(x,.56,z,.59,.47,.79,'ffefd4')
	a.box(x-.08,.65,z-.19,.45,.32,.31,'443941')
	a.box(x+.22,.59,z+.13,.17,.39,.22,'443941')
	a.box(x,.75,z+.39,.52,.46,.32,'fff3d8')
	a.box(x-.12,.84,z+.5,.24,.29,.12,'463943')
	a.box(x,.6,z+.55,.43,.18,.145,'efad9f')
	for dx in [-1,1]:
		a.box(x+dx*.31,.87,z+.37,.16,.11,.12,'523a36')
		a.box(x+dx*.17,1.02,z+.35,.07,.14,.08,'efc46d')
		a.box(x+dx*.14,.79,z+.57,.056,.065,.026,'211c2c')
		a.box(x+dx*.1,.61,z+.63,.046,.035,.02,'81464c')
