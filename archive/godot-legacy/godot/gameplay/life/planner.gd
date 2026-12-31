extends RefCounted

const GOALS = ['今日农务','农协交单','村民委托','东牧场','调查失约','北山神社']
var goal = 0
var reports = []
var summary = ''

func snapshot() -> Dictionary:
	return {goal=goal,reports=reports.duplicate(true)}

func restore(data):
	goal = data.get('goal',0)
	reports = data.get('reports',[]).duplicate(true)
	summary = ''

func close_day(town):
	var day = town.today()
	reports.push_front({day=day,flow=town.bag.flow,balance=town.bag.coins,orders=town.life.completed.values().count(day)})
	if reports.size() > 28: reports.pop_back()
	town.bag.flow = Vector2i.ZERO
	summary = ''

func brief(town) -> String:
	var farm = town.farm.overview()
	var cattle = town.life.pasture.overview()
	return '可收%d格 · 浇水%d格 · 待喂%d只 · 待领%d件' % [farm.ripe,farm.dry,cattle.hungry,farm.ready+cattle.ready]

func tracker(town) -> String:
	if summary: return summary
	var day = town.today()
	match goal:
		0:
			var f = town.farm.overview()
			var p = town.life.pasture.overview()
			summary = '收%d 浇%d 喂%d 领%d' % [f.ripe,f.dry,p.hungry,f.ready+p.ready]
		1,2:
			var keys = [0,1,2,6,7] if goal == 1 else [3,4,5]
			var done = 0
			for k in keys:
				if town.life.completed.get(k) == day: done += 1
			summary = '%s · 今日 %d / %d' % [GOALS[goal],done,keys.size()]
		3:
			var p = town.life.pasture.overview()
			summary = '待喂%d只 · 需饲料%d · 可收%d件' % [p.hungry,p.feed,p.ready]
		4: summary = town.story.objective()
		5: summary = town.shrine.objective(town)
	return summary

func menu(town):
	var life = town.life
	var farm = town.farm.overview()
	var p = life.pasture.overview()
	var options = {
		'田间 · 成熟%d格 / 待浇%d格 · 设施加工%d批 / 可领%d件' % [farm.ripe,farm.dry,farm.processing,farm.ready]:town.farm.facilities.menu.bind(town,-1),
		'东牧场 · 待喂%d只 / 需要饲料%d / 可收%d件' % [p.hungry,p.feed,p.ready]:life.pasture.menu.bind(town),
		'追踪目标 · '+GOALS[goal]:goals.bind(town),
		'农协 · 常规与高级订单':life._orders.bind(town),
		'村民委托与个人事件':life._villagers.bind(town),
		'节庆 · '+life._fair_title(town):life._fair.bind(town),
		'调查手册 · '+town.story.objective():town.story.notebook.bind(town),
		'七日预报 · 明天'+town.weather(town.today()+1):forecast.bind(town),
		'经营日结 · 今日净额 ¥%d' % (town.bag.flow.x-town.bag.flow.y):ledger.bind(town)}
	if not town.mystery: options['日历与休息'] = town.calendar_menu
	town.menu('今日概览 · '+date(town,town.today())+' · '+town.weather(town.today()),options,menu.bind(town))

func goals(town):
	var options = {}
	for i in GOALS.size(): options[('追踪中 · ' if goal == i else '追踪 · ')+GOALS[i]] = track.bind(town,i)
	town.menu('选择北山左上角的追踪目标',options,goals.bind(town))

func track(town,i):
	goal = i
	summary = ''
	return tracker(town)

func date(town,day):
	var d = Time.get_date_dict_from_unix_time(town.date_origin+86400*day)
	return '%02d月%02d日' % [d.month,d.day]

func forecast(town):
	var rows = {}
	for i in 7:
		var day = town.today()+i
		var sky = town.weather(day)
		var advice = '雨水浇田 · 雨桶蓄水' if sky == '雨' else '检查土壤水分'
		if day%28 == 7: advice += ' · '+town.life.FAIRS[town.season(day)]
		rows[date(town,day)+' · '+town.season(day)+' · '+sky+' · '+advice] = Callable()
	town.menu('北山气象台 · 七日预报',rows)

func ledger(town):
	var flow = town.bag.flow
	var rows = {'今天 · 收 ¥%d / 支 ¥%d · 账本明细' % [flow.x,flow.y]:town.life._ledger.bind(town)}
	for r in reports:
		rows[date(town,r.day)+' 收%d 支%d 净%d 余额%d 交单%d' % [r.flow.x,r.flow.y,r.flow.x-r.flow.y,r.balance,r.orders]] = Callable()
	town.menu('经营日结 · 最近四周 · 每日零点结算',rows,ledger.bind(town))
