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

func _catalog(w,id: int,local: bool):
	var options = {}
	var name = shop_name(w) if local else Blueprint.TITLES[id]
	if id == 0: options[_fair_title(w)] = _fair.bind(w)
	for buying in [true,false]:
		var prices = STOCK[id] if buying else ORDERS[id]
		for item in prices:
			var label = '%s　%s　¥%d　·　持有 %d' % ['买入' if buying else '卖出',item,prices[item],w.count(item)]
			options[label] = _trade.bind(w,id,item,buying) if local else _note.bind('请到'+name+'一楼交易')
	var title = '每次一件　·　钱包 ¥%d' % w.town.story.errands.cash if local else '价目表 · 到店交易'
	w.menu(name+'　·　'+title,options,_catalog.bind(w,id,local))

func _trade(w,id: int,item: String,buying: bool) -> String:
	if _store(w) != id: return '请到'+Blueprint.TITLES[id]+'一楼交易'
	var wallet = w.town.story.errands
	if buying:
		var price = STOCK[id][item]
		if wallet.cash < price: return '零钱不够，还差 ¥%d' % (price-wallet.cash)
		wallet.cash -= price
		w.give(item)
		return '买入 %s ×1　−¥%d' % [item,price]
	if not w.take(item): return '背包里没有'+item
	wallet.cash += ORDERS[id][item]
	return '卖出 %s ×1　+¥%d' % [item,ORDERS[id][item]]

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
	t.story.errands.cash += pay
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
	w.town.story.errands.cash += 450
	for i in life.friendship.size(): life.friendship[i] += 1
	return life.FAIRS[w.season]+'收下了'+item+'　+¥450，三人交情各 +1'
