extends RefCounted

const Blueprint = preload('res://blueprints.gd')
# 按商铺图纸的编号定价，不按街上的排列顺序。进货与收购均为单价。
const STOCK = [
	{'饭团':100,'茶泡饭':175,'咖喱饭':320,'祭典便当':520},
	{'和纸':85,'蜡烛':95,'玻璃':120,'护手':230},
	{'蚯蚓':20,'鱼篓':280,'水桶':240,'饲料':45},
	{'碎石':25,'石材':70,'青石':95,'花岗岩':105,'砂砾':38,'细沙':40,'黏土':50,'泥土':30,'煤炭':75,'铜矿':125,'铁矿':150,'金矿':350},
	{'树枝':25,'原木':120,'竹材':65,'绳子':65,'铁钉':55,'铜件':120},
	{'肥料':65,'小麦种子':30,'水稻种子':40,'胡萝卜种子':35,'玉米种子':40,'红薯种子':45,'白菜种子':35,'棉花种子':50,'苹果树种子':150,'樱花树种子':150}]
const ORDERS = [
	{'小麦':40,'稻束':40,'大米':65,'荞麦':45,'玉米':50,'白萝卜':45,'胡萝卜':45,'土豆':40,'红薯':50,'白菜':55,'卷心菜':50,'菠菜':40,'番茄':55,'黄瓜':45,'茄子':55,'辣椒':55,'大豆':45,'红豆':50,'毛豆':45,'丝瓜':50,'豆角':50,'茶树':60,'油菜':45,'莲藕':65,'慈姑':65,'山葵':65,'香菇':40,'松茸':90,'便当':195,'厚蛋烧':185,'蜜渍腌菜':170,'山菜汤':140,'神馔':500},
	{'羊毛':95,'兔毛':85,'皮革':80,'羽毛':30,'棉花':55,'布料':160,'和纸':50,'蜡烛':50,'玻璃':65,'灵灯':490,'御守':260},
	{'鱼':70,'鱼干':105,'烤鱼':115,'照烧鱼':230,'牛奶':90,'羊奶':100,'鸡蛋':55,'鸭蛋':60,'生肉':70,'蜂蜜':95,'百花蜜':215,'月露':200},
	{'碎石':8,'石材':30,'青石':45,'花岗岩':50,'砂砾':16,'细沙':18,'黏土':24,'煤炭':35,'铜矿':55,'铁矿':70,'金矿':165,'铜锭':100,'铁锭':125,'金锭':290,'瓦片':20,'打磨石材':45,'灵石':240},
	{'树枝':10,'原木':60,'竹材':30,'木板':14,'树皮':20,'松脂':35,'绳子':30,'铁钉':20,'铜件':60,'石砖':35,'陶罐':95,'灵木':220,'御神木':250},
	{'苹果':45,'梅子':45,'栗子':45,'柿子':50,'葡萄':65,'竹笋':40,'花瓣':25,'红叶':35,'紫阳花':55,'彼岸花':55,'萤光草':70,'月光花':180,'灵稻束':150,'灵稻':200}]
const JOBS = [
	[['苹果',2,175],['鸡蛋',2,200],['蜂蜜',1,185],['便当',1,320]],
	[['树枝',3,110],['木板',4,145],['玻璃',2,250],['铁锭',1,240]],
	[['鱼',1,150],['胡萝卜',2,180],['牛奶',1,180],['饭团',2,260]]]
const GIFTS = ['饼干','铁矿','肥料']
const EXHIBITS = {'春':['花瓣','胡萝卜','蜂蜜'],'夏':['番茄','葡萄','鱼'],'秋':['稻束','栗子','百花蜜'],'冬':['白菜','羊毛','鱼干']}

const QUALITY = ['普通','优良','特级']
const ESTATE = preload('res://estate_catalog.gd')
static var rates := {}

static func _static_init():
	for group in ORDERS: rates.merge(group)
	for section in ESTATE.ROWS:
		for stall in section:
			if stall.kind == 1 and stall.item not in rates: rates[stall.item] = roundi(stall.price/1.2)
	rates.merge({'稻谷':50,'稻米':60,'茶叶':90,'面粉':65,'米粉':75,'豆粉':70,'荞麦粉':70,'鱼片':85,'干菜':65,'干香菇':70,'酱油':100,'味噌':120,'腌萝卜':75,'牧场便当':260,'烤肉':120,'米饭':80,'年糕':110,'味噌汤':100,'木炭':45,'铁板':165,'牧草':18,'肥料':30})
	rates.merge({'杂粮饭团':90,'切菜':50,'馅料':75,'生荞麦面':100,'山菜':65,'腌菜':85,'凉拌菜':80,'简易饭团':48,'烤红薯':80,'烤玉米':80,'炊饭':145,'粥':50,'团子':75,'山菜荞麦面':190,'咖喱':150,'炖菜':170,'奶油炖菜':230,'面包':75,'饼干':80,'蛋糕':210,'参拜便当':275,'供奉年糕':200})
	for group in STOCK:
		for item in group:
			if item not in rates: rates[item] = roundi(group[item]*.5)

func _price(base: int,q: int,percent: int = 100) -> int:
	return maxi(1,roundi(base*[1.,1.25,1.5][q]*percent*.01))

func _value(base: int,bins: Array,percent: int = 100) -> int:
	var total = 0
	for q in 3: total += bins[q]*_price(base,q,percent)
	return total

func _store(w) -> int:
	if not w.town.mystery or w.other: return -1
	var home = w.town.world.shops.at(w.player)
	if not home or home.shop_id >= STOCK.size() or home.storey or home.ramp: return -1
	if w.player.y >= home.lot_bounds.end.y-.5: return -1
	return home.shop_id

func shop_name(w) -> String:
	var id = _store(w)
	return w.town.world.shops.at(w.player).address.title if id >= 0 else ''

func shop(w):
	var id = _store(w)
	if id < 0:
		w.say('请走进商店街店铺一楼。')
		return
	_catalog(w,id,true)

func _catalog(w,id: int,local: bool,n: int = 1):
	var options = {}
	var name = shop_name(w) if local else Blueprint.TITLES[id]
	if id == 0: options[_fair_title(w)] = _fair.bind(w)
	if local:
		for size in [1,5,10,50]: options['每笔 ×%d' % size] = _catalog.bind(w,id,true,size)
	for buying in [true,false]:
		var prices = STOCK[id] if buying else ORDERS[id]
		for item in prices:
			var cost = prices[item]*n if buying or w.count(item)<n else _value(prices[item],w.flora.grades(w,item,n))
			var label = '%s　%s　¥%d　·　持有 %d' % ['买入' if buying else '卖出',item,cost,w.count(item)]
			options[label] = _trade.bind(w,id,item,buying,n) if local else _note.bind('请到'+name+'一楼交易')
	var title = '每笔 ×%d · 钱包 ¥%d' % [n,w.town.story.errands.cash] if local else '价目表 · 到店交易'
	w.menu(name+'　·　'+title,options,_catalog.bind(w,id,local,n))

func _trade(w,id: int,item: String,buying: bool,n: int = 1) -> String:
	if _store(w) != id: return '请到'+Blueprint.TITLES[id]+'一楼交易'
	return _exchange(w,item,buying,(STOCK[id] if buying else ORDERS[id])[item],n)

func _exchange(w,item,buying,base,n) -> String:
	if n<=0: return '数量不足'
	var wallet = w.town.story.errands
	if buying:
		var cost = base*n
		if not w.exchange({},{item:n},-cost,func(delta): _pay(w,'买入 '+item,delta)):
			return '零钱不够，还差 ¥%d' % (cost-wallet.cash)
		return '买入 %s ×%d　−¥%d' % [item,n,cost]
	var income = _value(base,w.flora.grades(w,item,n))
	if not w.exchange({item:n},{},income,func(delta): _pay(w,'卖出 '+item,delta)):
		return '背包里的'+item+'不够'
	return '卖出 %s ×%d　+¥%d' % [item,n,income]

const SERVICES = {'饱食':'用餐 · 饱食 +50','体力':'歇脚 · 体力 +50','保暖':'泡汤 · 保暖 8 小时','工具修理':'修复所有损坏的工具'}

func visit_stall(w):
	var stall = w.town.world.shops.stall_at(w.player)
	if not stall: return
	var item = stall.item
	var label = ''
	match stall.kind:
		0: label = '买入 %s　·　持有 %d' % [item,w.count(item)]
		1: label = '卖出 %s　·　持有 %d' % [item,w.count(item)]
		2: label = '加工 %s → %s　·　原料 %d' % [stall.cost,item,w.count(stall.cost)]
		3: label = SERVICES[item]
	var options = {}
	var price = _price(stall.price,w.flora.grade(w,item)) if stall.kind==1 else stall.price
	options[label+'　¥%d' % price] = _stall_trade.bind(w,stall)
	if stall.kind<2:
		for n in [5,10,50]:
			var cost = _value(stall.price,w.flora.grades(w,item,n)) if stall.kind==1 and w.count(item)>=n else stall.price*n
			options[label+'　×%d　¥%d' % [n,cost]] = _stall_trade.bind(w,stall,n)
	options['离开'] = Callable()
	w.menu('%s　·　钱包 ¥%d' % [stall.title,w.town.story.errands.cash],options,visit_stall.bind(w))

func _stall_trade(w,stall,n: int = 1) -> String:
	if not w.town.mystery or w.other or w.town.world.shops.stall_at(w.player) != stall: return '请回到'+stall.title+'交易'
	var wallet = w.town.story.errands
	var item = stall.item
	var price = stall.price
	if stall.kind < 2: return _exchange(w,item,stall.kind==0,price,n)
	if wallet.cash < price: return '零钱不够，还差 ¥%d' % (price-wallet.cash)
	var result = item+' ×1 已放入背包'
	if stall.kind == 3:
		match item:
			'饱食':
				if w.food >= 100: return '已经吃饱了'
				w.food = minf(100,w.food+50)
				result = '饱食 %d / 100' % w.food
			'体力':
				if w.energy >= 100: return '体力已满'
				w.energy = minf(100,w.energy+50)
				result = '体力 %d / 100' % w.energy
			'保暖':
				if w.effects.get(item,0) >= w.minutes+480: return '身上还很暖和'
				w.effect(item,480)
				result = SERVICES[item]
			'工具修理':
				var worn = w.worn_tools()
				if not worn: return '没有需要修理的工具'
				w.repair_tools(worn)
				result = '已修复 %d 件工具' % worn.size()
		_pay(w,stall.title,-price)
	else:
		var cost = {stall.cost:1} if stall.kind==2 else {}
		if not w.exchange(cost,{item:1},-price,func(delta): _pay(w,stall.title,delta)): return '请带来 '+stall.cost+' ×1'
	return result+'　−¥%d' % price

func _note(text: String) -> String: return text

func _bonus(w) -> int:
	var t = w.town
	return 50*int(t.story.state == 'home')+10*(t.shrine.stage+t.precinct.stage)+25*t.precinct.seals.size()

func _job(w,i: int) -> Array:
	return JOBS[i][w.days%JOBS[i].size()]

func _request(w,i: int) -> String:
	var life = w.town.life
	var job = _job(w,i)
	var state = '已交付' if life.completed.get(3+i) == w.days else '¥%d' % (job[2]+_bonus(w))
	return '%s　%d/%d　·　%s　·　%s %d' % [job[0],w.count(job[0]),job[1],state,life.stage(i),life.friendship[i]]

func board(w):
	var t = w.town
	var story = t.story
	var options = {}
	for i in story.NAMES.size():
		var who = story.NAMES[i]
		var where = story.LABELS[story.location(who,story.slot)]
		options[who+' · '+where+'　'+_request(w,i)] = _note.bind('去%s找%s，当面交付。交情满 3 后每次回赠%s。' % [where,who,GIFTS[i]])
	options['茶房展台　·　'+_fair_title(w)] = _fair.bind(w)
	options['团地 · 千代婆婆　面包 %d/1　·　%s' % [w.count('面包'),'已送达' if story.errands.delivered else '¥200']] = _note.bind('每天可送一次。自己烤面包，或到麦穗面包房买软吐司。')
	var progress = '失约%s · 供奉%d/3 · 正殿%d/4 · 四印%d/4' % ['已解' if story.state == 'home' else '未解',t.shrine.stage,t.precinct.stage,t.precinct.seals.size()]
	options[progress+' · 委托 +¥%d' % _bonus(w)] = _note.bind('每单加酬：报平安 ¥50，供奉与修缮每级 ¥10，每印 ¥25。四印集齐另赠御守。')
	for id in STOCK.size():
		options['查价　'+Blueprint.TITLES[id]+'　·　'+['农产与料理','织物与工艺','鱼获与牧蜂','矿石与陶土','林木与建材','花果与种苗'][id]] = _catalog.bind(w,id,false)
	w.menu('街坊委托　·　每人每天一次　·　钱包 ¥%d' % story.errands.cash,options,board.bind(w))

func _near(w,who: String) -> bool:
	return w.town.mystery and not w.other and w.town.story.target(w.player) == who

func resident(w,who: String):
	if not _near(w,who):
		w.say('请走到'+who+'面前。')
		return
	var i = w.town.story.NAMES.find(who)
	var options = {'交谈':w.town.converse.bind(who)}
	options['交付　'+_request(w,i)] = _deliver.bind(w,i)
	options['街坊委托 · 庆典与商店价目'] = board.bind(w)
	w.menu(who+'　·　交情满 3，每单回赠'+GIFTS[i],options,resident.bind(w,who))

func _deliver(w,i: int) -> String:
	var t = w.town
	var who = t.story.NAMES[i]
	if not _near(w,who): return '请当面交给'+who
	var life = t.life
	if life.completed.get(3+i) == w.days: return '今天已交付，明天再来吧。'
	var job = _job(w,i)
	if not w.take(job[0],job[1]): return '背包里的'+job[0]+'不够。'
	life.completed[3+i] = w.days
	life.friendship[i] += 1
	var pay = job[2]+_bonus(w)
	_pay(w,who+'委托',pay)
	var text = '%s收下了%s　+¥%d　交情 +1' % [who,job[0],pay]
	if life.friendship[i] >= 3:
		w.give(GIFTS[i])
		text += '　回赠'+GIFTS[i]
	if t.precinct.seals.size() == 4:
		w.give('御守')
		text += '　四印礼 · 御守'
	return text

func _until_fair(w) -> int:
	return 28 if w.town.life.last_fair == w.days else posmod(7-w.days,28)

func _fair_title(w) -> String:
	var days = _until_fair(w)
	return w.town.life.FAIRS[w.town.season(w.days+days)]+(' · %d 天后' % days if days else ' · 今天')

func _fair(w):
	var days = _until_fair(w)
	var options = {}
	for item in EXHIBITS[w.town.season(w.days+days)]:
		options['参展　%s　%d/1　·　¥450，三人交情各 +1' % [item,w.count(item)]] = _enter.bind(w,item)
	w.menu(_fair_title(w)+'　·　茶房一楼，每四周限展一件',options,_fair.bind(w))

func _enter(w,item: String) -> String:
	var life = w.town.life
	if _store(w) != 0: return '请到商店街茶房一楼参展。'
	if life.last_fair == w.days: return '本届已经参展了。'
	if w.days%28 != 7: return '尚未开市 · '+_fair_title(w)
	if item not in EXHIBITS[w.season]: return '这不是本届展品。'
	if not w.take(item): return '请携带'+item
	life.last_fair = w.days
	_pay(w,'参展奖励',450)
	for i in life.friendship.size(): life.friendship[i] += 1
	return life.FAIRS[w.season]+'收下了'+item+'　+¥450，三人交情各 +1'

const WAGE = 75
const SHIFTS = [[0,0],[7,13],[12,21],[7,21]]
const CONTRACTS = {'鸡蛋':[12,180],'牛奶':[9,200],'蜂蜜':[8,220],'小麦':[24,240],'苹果':[18,200],'铁锭':[10,320]}
const STAND = {'木板':8,'铁钉':2}
const EXPAND = {'木板':12,'石材':6,'玻璃':2}

func seed(w):
	w.build.data.erase('business')

func _state(w) -> Dictionary:
	return w.build.data.get_or_add('business',{})

func _shops(w) -> Dictionary:
	return _state(w).get_or_add('shops',{})

func occupied(w,k: Vector3i) -> bool:
	if k.y or not w.build.data.has('business'): return false
	var shops = w.build.data.business.get('shops')
	return shops!=null and (k in shops or k+Vector3i.LEFT in shops or k+Vector3i.RIGHT in shops)

func blocks(w,p: Vector2) -> bool:
	return occupied(w,w.key(p))

func prompt(w) -> String:
	return '直卖所 · 出货与经营' if occupied(w,w.target()) and w.trials.outdoors(w) else ''

func interact(w) -> bool:
	if not prompt(w): return false
	business(w)
	return true

func _space(w,k) -> bool:
	if k.y or not w.trials.outdoors(w): return false
	for dx in range(-1,2):
		var cell = k+Vector3i.RIGHT*dx
		if not w.available(cell) or w.water.paddy(cell) or cell==w.key(w.player): return false
	return true

func _open(w,k):
	var shop = {shelf={},prices={},shift=3,staff=false,store=false,last=int(w.minutes/60),paid=-1}
	_shops(w)[k] = shop
	w.dirty()
	return shop

func install(w,k: Vector3i) -> bool:
	if not _space(w,k): return false
	var shop = _open(w,k)
	shop.shelf['蜂蜜'] = [3,0,0]
	return true

func _build(w,k) -> String:
	if not _space(w,k): return '北山表界 · 请面朝南北，留出横向三格空地'
	if not w.pay(STAND): return '建摊需 '+w.text(STAND)
	_open(w,k)
	return '直卖所开张 · 在经营手帐选择新摊位上架'

func _upgrade(w,k) -> String:
	var shop = _shops(w)[k]
	if shop.store: return '已是商店'
	if not w.pay(EXPAND): return '扩建需 '+w.text(EXPAND)
	shop.store = true
	w.dirty(k)
	return '升级为商店 · 每个客流时段多接待一人'

func _remove(w,k) -> String:
	var shop = _shops(w)[k]
	if shop.shelf: return '请先撤下全部商品'
	_shops(w).erase(k)
	w.dirty()
	return '已拆除店铺 · 建材不退'

func draw(w,a,c: Vector2i):
	if w.other or 'business' not in w.build.data: return
	var shops = w.build.data.business.get('shops')
	if not shops: return
	for k in shops:
		if w.chunk(k)!=c: continue
		var shop = shops[k]
		var y = w.height(k)
		var color = '30666b' if shop.store else 'ad493f'
		for dx in [-1,1]:
			a.box(k.x+dx*1.3,y+.97,k.z-.3,.12,2.2,.12,'613c2f')
			if shop.store: a.box(k.x+dx*.68,y+.9,k.z-.44,1.34,1.9,.11,'e4d3aa')
		for i in range(-3,4):
			a.box(k.x+i*.42,y+2,k.z,.42,.16,1.28,color if i%2 else 'f8e5c0')
		a.box(k.x,y+.4,k.z,2.78,.96,.85,'804d32')
		a.box(k.x,y+.87,k.z,2.9,.1,.96,'d6a86d')
		a.box(k.x-1,y+1.12,k.z,.62,.44,.64,'506547')
		a.sign_text('出货',Vector3(k.x-1,y+1.12,k.z+.33),.18)
		a.sign_text('山间商店' if shop.store else '直卖所',Vector3(k.x,y+.51,k.z+.44),.25)
		if shop.shelf:
			for i in 5: a.box(k.x-.43+i*.35,y+1.06,k.z,.27,.28,.32,'e8ad49' if i%2 else 'b44c34')

func _date(w,d) -> String:
	return Time.get_date_string_from_unix_time(w.town.clock.date_origin+d*86400)

func record(w,label: String,delta: int):
	_book(w,label,delta,w.days)

func _book(w,label,delta,d):
	if not delta: return
	var date = _date(w,d)
	var ledger = _state(w).get_or_add('ledger',{})
	for period in [date,date.left(7)]:
		var page = ledger.get_or_add(period,{income=0,expense=0,rows={}})
		if delta>0: page.income += delta
		else: page.expense -= delta
		page.rows[label] = page.rows.get(label,0)+delta

func _pay(w,label,delta,d = -1):
	w.town.story.errands.cash += delta
	_book(w,label,delta,w.days if d<0 else d)

func _ledger(w,monthly):
	var ledger = _state(w).get('ledger',{})
	var options = {}
	var periods = ledger.keys()
	periods.sort()
	periods.reverse()
	for period in periods:
		if (period.length()==7)!=monthly: continue
		var page = ledger[period]
		options['%s · 收 %d　支 %d　净 %d' % [w.town.clock.period_label(period),page.income,page.expense,page.income-page.expense]] = _details.bind(w,period)
	w.menu(('月账' if monthly else '日账')+' · 选择日期查看明细' if options else '暂无收支',options)

func _details(w,period):
	var page = _state(w).ledger[period]
	var date = w.town.clock.period_label(period)
	var options = {}
	for label in page.rows:
		var amount = page.rows[label]
		options['%s　%+d' % [label,amount]] = _note.bind('%s · %s　%+d' % [date,label,amount])
	w.menu('%s · 净额 ¥%d' % [date,page.income-page.expense],options,_details.bind(w,period))

func _orders(w):
	var contracts = _state(w).get_or_add('orders',{})
	var options = {}
	for item in CONTRACTS:
		var spec = CONTRACTS[item]
		if item not in contracts:
			options['签约 · %s ×%d　履约奖 ¥%d' % [item,spec[0],spec[1]]] = _sign.bind(w,item)
		else:
			var order = contracts[item]
			options['交货 · %s %d/%d　余 %d 天 · 持有 %d' % [item,order.done,spec[0],order.end-w.days,w.count(item)]] = _supply.bind(w,item)
	w.menu('七日供货 · 分批按市价支付，足额另奖',options,_orders.bind(w))

func _sign(w,item) -> String:
	var orders = _state(w).get_or_add('orders',{})
	if item in orders: return '已有合约'
	orders[item] = {done=0,end=w.days+7}
	return item+' · 已签约，逾期仅失去履约奖'

func _supply(w,item) -> String:
	var orders = _state(w).orders
	var order = orders.get(item)
	if not order or order.end<=w.days: return '合约已结束'
	var spec = CONTRACTS[item]
	var n = mini(w.count(item),spec[0]-order.done)
	if not n: return '请带来'+item
	var amount = _value(rates[item],w.flora.grades(w,item,n))
	w.take(item,n)
	order.done += n
	_pay(w,'供货 '+item,amount)
	if order.done<spec[0]: return '%s交付 %d/%d　+¥%d' % [item,order.done,spec[0],amount]
	orders.erase(item)
	_pay(w,'履约奖 '+item,spec[1])
	return '%s已履约 · 货款 ¥%d　奖励 ¥%d' % [item,amount,spec[1]]

func _stock(w,k):
	return _state(w).get_or_add('box',{}) if k==null else _shops(w)[k].shelf

func _put(w,k,item,n) -> String:
	if item not in rates or n<1 or n>w.count(item): return '没有足够的可售商品'
	var stock = _stock(w,k)
	var bins = w.flora.grades(w,item,n)
	w.take(item,n)
	var row = stock.get_or_add(item,[0,0,0])
	for q in 3: row[q] += bins[q]
	if k!=null: w.dirty(k)
	return '%s %s ×%d' % ['装箱' if k==null else '上架',item,n]

func _pull(w,k,item) -> String:
	var stock = _stock(w,k)
	var bins = stock[item]
	for q in 3:
		if bins[q]: w.flora.award(w,item,bins[q],q)
	stock.erase(item)
	if k!=null: w.dirty(k)
	return item+'已收回背包'

func _goods(w,k):
	var stock = _stock(w,k)
	var options = {}
	var total = 0
	for item in stock:
		var bins = stock[item]
		var percent = 100 if k==null else _shops(w)[k].prices.get(item,100)
		var value = _value(rates[item],bins,percent)
		total += value
		options['%s · 普%d 良%d 特%d · ¥%d' % [item,bins[0],bins[1],bins[2],value]] = _listing.bind(w,k,item)
	for item in w.items:
		if item not in rates or not w.count(item): continue
		var q = w.flora.grade(w,item)
		options['%s %s ×%d · %s市价 ¥%d' % ['装箱' if k==null else '上架',item,w.count(item),QUALITY[q],_price(rates[item],q)]] = _listing.bind(w,k,item)
	w.menu(('出货箱 · 午夜结算' if k==null else '货架 · 选货定价')+' ¥%d' % total,options,_goods.bind(w,k))

func _listing(w,k,item):
	var options = {}
	var n = w.count(item)
	for size in [1,5,n]:
		if size>0 and size<=n: options['%s %s ×%d' % ['装箱' if k==null else '上架',item,size]] = _put.bind(w,k,item,size)
	var bins = _stock(w,k).get(item)
	if bins:
		options['全部取回 · 普%d 良%d 特%d' % bins] = _pull.bind(w,k,item)
		if k!=null:
			var current = _shops(w)[k].prices.get(item,100)
			for percent in [80,100,120,140,160]:
				var base = rates[item]
				options['%s%d%%　普%d 良%d 特%d' % ['现价 ' if percent==current else '定价 ',percent,_price(base,0,percent),_price(base,1,percent),_price(base,2,percent)]] = _mark.bind(w,k,item,percent)
	w.menu('%s · 持有 %d · 优良 +25%% 特级 +50%%' % [item,n],options,_listing.bind(w,k,item))

func _mark(w,k,item,percent) -> String:
	_shops(w)[k].prices[item] = percent
	return '已调整标价 · 加价越高，愿意购买的人越少'

func _hours(shift) -> String:
	return '%02d–%02d 时' % SHIFTS[shift] if shift else '休业'

func _shift(w,k,shift) -> String:
	_shops(w)[k].shift = shift
	return '营业时间 · '+_hours(shift)

func _hire(w,k) -> String:
	var shop = _shops(w)[k]
	shop.staff = not shop.staff
	return '已聘店员 · 首轮营业扣日薪，不足时仅自助营业' if shop.staff else '已解聘 · 当日已付工资不退'

func _manage(w,k):
	if k not in _shops(w):
		business(w)
		return
	var shop = _shops(w)[k]
	var options = {'货架 · 摆货、定价、撤回':_goods.bind(w,k),'出货箱 · 全店合并':_goods.bind(w,null)}
	for shift in SHIFTS.size(): options['营业 · '+_hours(shift)] = _shift.bind(w,k,shift)
	options[('解聘' if shop.staff else '雇佣')+'店员 · 日薪 ¥%d，每轮多接待两人' % WAGE] = _hire.bind(w,k)
	if not shop.store: options['扩建商店 · '+w.text(EXPAND)] = _upgrade.bind(w,k)
	options['拆除空店 · 不退建材'] = _remove.bind(w,k)
	w.menu('客流 8/12/16/20 时 · '+_hours(shop.shift),options,_manage.bind(w,k))

func business(w):
	_catch_up(w,int(w.minutes/60))
	var options = {'出货箱 · 午夜统一结算':_goods.bind(w,null),'七日供货订单':_orders.bind(w),'日账 · 顾客与收支明细':_ledger.bind(w,false),'月账 · 收支汇总':_ledger.bind(w,true)}
	for k in _shops(w):
		var shop = _shops(w)[k]
		options['%s (%d,%d) · %s · %d 种在售' % ['商店' if shop.store else '直卖所',k.x,k.z,_hours(shop.shift),shop.shelf.size()]] = _manage.bind(w,k)
	if w.trials.outdoors(w): options['面前建直卖所 · '+w.text(STAND)] = _build.bind(w,w.target())
	w.menu('山间经营 · 钱包 ¥%d' % w.town.story.errands.cash,options,business.bind(w))

func _visit(w,shop,d,i):
	var willing = 100+20*posmod(d+i,3)
	var item = ''
	for id in shop.shelf:
		if shop.prices.get(id,100)<=willing:
			item = id
			break
	if not item: return
	var bins = shop.shelf[item]
	var q = 2 if bins[2] else (1 if bins[1] else 0)
	var who = w.town.story.NAMES[i%w.town.story.NAMES.size()]
	_pay(w,who+'购买 '+QUALITY[q]+item,_price(rates[item],q,shop.prices.get(item,100)),d)
	bins[q] -= 1
	if not bins[0] and not bins[1] and not bins[2]: shop.shelf.erase(item)

# Each visit is consumed once, even if sleep skips the entire opening period.
func _catch_up(w,until_hour):
	if 'business' not in w.build.data: return
	var state = w.build.data.business
	var shops = state.get('shops')
	if not shops or state.get('hour')==until_hour: return
	state.hour = until_hour
	for k in shops:
		var shop = shops[k]
		if shop.last>=until_hour: continue
		var hours = SHIFTS[shop.shift]
		for h in range(shop.last+1,until_hour+1):
			var hour = h%24
			if hour%4 or hour<hours[0] or hour>=hours[1]: continue
			var d = floori(h/24.)
			if shop.staff and shop.paid!=d and w.town.story.errands.cash>=WAGE:
				_pay(w,'店员日薪',-WAGE,d)
				shop.paid = d
			if not shop.shelf: continue
			var customers = 1+int(shop.store)+2*int(shop.staff and shop.paid==d)
			for i in customers: _visit(w,shop,d,d+floori(hour/4.)+i)
			if not shop.shelf: w.dirty(k)
		shop.last = until_hour

func settle(w):
	_catch_up(w,int(w.minutes/60))

func day(w):
	if 'business' not in w.build.data: return
	var state = _state(w)
	_catch_up(w,w.days*24)
	if state.get('box'):
		for item in state.box: _pay(w,'出货 '+item,_value(rates[item],state.box[item]),w.days-1)
		state.box.clear()
	if state.get('orders'):
		for item in state.orders.keys():
			if state.orders[item].end<=w.days: state.orders.erase(item)
