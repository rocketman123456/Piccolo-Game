extends RefCounted

const Art = preload('res://village_art.gd')
const HALL = '旧公会堂'
const HOME = '朝雾长屋'
const SHOPS = '参道市集'
const INN = '松风旅舍'
const SITES = {
	HALL:{at=Vector3i(30,0,6),cost={'木板':6,'石材':6},fee=450,use='修复会堂 · 举办四季祭典、吸引游人'},
	HOME:{at=Vector3i(30,0,9),cost={'木板':10,'石材':6,'玻璃':2},fee=720,use='整修两间空屋 · 邀请亲属迁来'},
	SHOPS:{at=Vector3i(-30,0,6),cost={'木板':8,'石材':4,'铁钉':2},fee=600,use='修复旧铺 · 招商、采购与供货分成'},
	INN:{at=Vector3i(-30,0,9),cost={'木板':12,'石砖':6,'玻璃':4},fee=900,use='建造客舍 · 为游客备餐留宿'}
}
const PEOPLE = {
	'梢':{job='木匠',family='杉田',kin='弟弟 晴人',need='木板',price=60,birthday=407,story='老会堂的梁上，还留着我和弟弟量身高的刻痕。'},
	'澄江':{job='菜农',family='小野',kin='女儿 琴',need='胡萝卜',price=55,birthday=1008,story='屋后第一垄菜，留给琴做她最拿手的汤。'},
	'晴人':{job='种苗商',family='杉田',kin='姐姐 梢',need='小麦',price=50,birthday=618,story='姐姐修好了窗框，我就在窗边试育第一盘秧。'},
	'琴':{job='料理人',family='小野',kin='母亲 澄江',need='蜂蜜',price=145,birthday=112,story='母亲以前给我的饭盒，现在装着旅人的晚餐。'}
}
const STORES = {
	'晴人':{name='杉田种苗铺',stock='小麦',sale='水稻种子',price=65,share=70},
	'琴':{name='小野食堂',stock='胡萝卜',sale='饭团',price=120,share=85}
}
const FAIRS = {
	'春':{name='北山花祭',cost={'和纸':2,'蜂蜜':1}},'夏':{name='纳凉灯会',cost={'和纸':2,'清水':3}},
	'秋':{name='丰收祭',cost={'小麦':3,'胡萝卜':2}},'冬':{name='初雪祭',cost={'木炭':2,'蜂蜜':1}}
}
const MEAL = {'小麦':1,'清水':1}
const INVITE = {'胡萝卜':2,'小麦':2}
const STALL = {'木板':3,'和纸':1}
const CRAFT = {'蜂蜜':1,'和纸':1}
const RITUAL = {'灵石':1,'和纸':1}
const SEASONAL = {'春':'小麦','夏':'清水','秋':'胡萝卜','冬':'木炭'}
var art = Art.new()

func seed(w):
	w.build.data.erase('village')

func _date(w) -> Dictionary:
	return Time.get_date_dict_from_unix_time(w.town.clock.date_origin+w.days*86400)

func _resident() -> Dictionary:
	return {bond=0,mood=3,served=-1}

func _state(w) -> Dictionary:
	if 'village' in w.build.data: return w.build.data.village
	return w.build.data.get_or_add('village',{projects={},people={'梢':_resident(),'澄江':_resident()},moving={},stores={},meals=0,visitors=0,guests=0,stars=0,years={},fair=-1,craft=-1,ritual=-1,charms=0,last=w.days,news='先交付居民所需，再修复公会堂、长屋和市集。'})

func _year(w,s) -> Dictionary:
	var year = _date(w).year
	if not year in s.years:
		s.years[year] = {visitors=0,guests=0,net=0,fairs={},orders=0,award=false}
	return s.years[year]

func _cash(w,s,label,delta):
	w.town.story.errands.cash += delta
	w.market.record(w,label,delta)
	_year(w,s).net += delta

func _open(s,id) -> bool:
	return s.projects.get(id,-1)==0

func _site(k: Vector3i) -> String:
	if k.y!=0 or absi(absi(k.x)-30)>1 or k.z<6 or k.z>10 or k.z==8: return ''
	if k.x>0: return HALL if k.z<=7 else HOME
	return SHOPS if k.z<=7 else INN

func occupied(w,k: Vector3i) -> bool:
	var id = _site(k)
	return id!='' and 'village' in w.build.data and id in w.build.data.village.projects

func blocks(w,p: Vector2,k=w.key(p)) -> bool:
	return occupied(w,k) and p.y<SITES[_site(k)].at.z+.55

func _near(w) -> String:
	if w.other or not 'village' in w.build.data: return ''
	var best = 2.5*2.5
	var result = ''
	for id in w.build.data.village.projects:
		var d = w.player.distance_squared_to(w.pos(SITES[id].at)+Vector2.DOWN)
		if d<best:
			best = d
			result = id
	return result

func prompt(w) -> String:
	var id = _near(w)
	return '走访 · '+id if id else ''

func interact(w) -> bool:
	var id = _near(w)
	if not id: return false
	if not _open(_state(w),id): _projects(w)
	elif id==HOME: _neighbors(w)
	elif id==SHOPS: _shops(w)
	elif id==INN: _lodging(w)
	else: _festival(w)
	return true

func draw(w,a,c: Vector2i):
	if w.other or not 'village' in w.build.data: return
	var s = w.build.data.village
	for id in s.projects:
		var at = SITES[id].at
		if w.chunk(at)!=c: continue
		var crowd = []
		if id==SHOPS: crowd = s.stores.keys()
		elif id==INN:
			for i in mini(2,s.guests): crowd.append('旅人'+str(i))
		elif id==HOME:
			for who in STORES:
				if who in s.people and not who in s.stores: crowd.append(who)
		elif id==HALL: crowd = ['梢','澄江']
		art.site(a,at,w.height(at),id,_open(s,id),crowd,s.fair==w.days)

func _start(w,id,money: bool) -> String:
	var s = _state(w)
	if id in s.projects: return '工程已登记'
	var plan = SITES[id]
	for x in range(-1,2):
		for z in 2:
			var k = plan.at+Vector3i(x,0,z)
			if w.key(w.player)==k: return '请先走出工地'
			if w.build.occupied(w,k) or w.flora.occupied(w,k) or w.mines.occupied(w,k) or w.market.occupied(w,k) or k in w.water.data.tiles:
				return '请先清理工地 (%d, %d)'%[k.x,k.z]
	if money:
		if w.town.story.errands.cash<plan.fee: return '工程款不足'
		_cash(w,s,id+'工程款',-plan.fee)
	elif not w.pay(plan.cost): return '工程材料不足'
	s.projects[id] = w.days+1
	w.dirty(plan.at)
	return id+'已开工 · 明早开放'

func _projects(w):
	var s = _state(w)
	var options = {}
	for id in SITES:
		var p = SITES[id]
		var status = ('开放' if _open(s,id) else '施工中') if id in s.projects else '待建'
		options['%s (%d,%d) · %s · %s'%[id,p.at.x,p.at.z,status,p.use]] = Callable()
		if id not in s.projects:
			options['交料 · '+id+'　'+w.text(p.cost)] = _start.bind(w,id,false)
			options['出资 · '+id+'　¥'+str(p.fee)] = _start.bind(w,id,true)
	w.menu('公共工程 · 交料或出资任选一种，次日开放',options,_projects.bind(w))

func _need(w,who) -> String:
	var date = _date(w)
	if date.month*100+date.day==PEOPLE[who].birthday: return '蜂蜜'
	return SEASONAL[w.season] if w.days%3==2 else PEOPLE[who].need

func _serve(w,who) -> String:
	var s = _state(w)
	var person = s.people[who]
	if person.served==w.days: return '今天的委托已完成'
	var item = _need(w,who)
	if not w.take(item): return '还缺'+item
	var date = _date(w)
	var birthday = date.month*100+date.day==PEOPLE[who].birthday
	person.served = w.days
	person.bond += 3 if birthday else 1
	for name in s.people:
		if PEOPLE[name].family==PEOPLE[who].family:
			var member = s.people[name]
			member.mood = mini(6,member.mood+(3 if name==who else 1))
	var pay = PEOPLE[who].price*(2 if birthday else 1)
	_cash(w,s,who+'·'+item,pay)
	_year(w,s).orders += 1
	w.dirty(SITES[HOME].at)
	return ('生日回礼 · ' if birthday else '')+who+'：'+PEOPLE[who].story+'　¥'+str(pay)

func _invite(w,who) -> String:
	var s = _state(w)
	if who in s.people or who in s.moving: return '已登记入住'
	if not _open(s,HOME): return '请先整修朝雾长屋'
	var family = PEOPLE[who].family
	for name in s.people:
		if PEOPLE[name].family==family and not s.people[name].bond: return '先回应'+name+'一次需求，托其引荐'
	if not w.pay(INVITE): return '缺少迎新食材'
	s.moving[who] = w.days+1
	w.dirty(SITES[HOME].at)
	return who+'明早迁入长屋，可在市集开店'

func _neighbors(w):
	var s = _state(w)
	var options = {}
	for who in PEOPLE:
		var p = PEOPLE[who]
		var label = '%s%s · %s · %s'%[p.family,who,p.job,p.kin]
		if who not in s.people:
			if who in s.moving: options[label+' · 明日迁入'] = Callable()
			else: options[label+' · 邀请 '+w.text(INVITE)] = _invite.bind(w,who)
			continue
		var person = s.people[who]
		options['%s · 生日 %d/%d · 交情 %d 心情 %d/6'%[label,p.birthday/100,p.birthday%100,person.bond,person.mood]] = Callable()
		if person.served==w.days: options[who+'：'+p.story] = Callable()
		else: options['回应'+who+' · '+w.text({_need(w,who):1})+' · 平日 ¥'+str(p.price)] = _serve.bind(w,who)
	w.menu('邻里 · 照顾家人可提振全家心情，修好长屋后请亲属引荐',options,_neighbors.bind(w))

func _lease(w,who) -> String:
	var s = _state(w)
	if not _open(s,SHOPS): return '请先修好市集'
	if who not in s.people: return '请先邀请'+who+'迁入长屋'
	if who in s.stores: return '已经入驻'
	if not w.pay(STALL): return '铺面材料不足'
	s.stores[who] = {goods=0,bought=-1}
	w.dirty(SITES[SHOPS].at)
	return STORES[who].name+'开张 · 备货后次日分成'

func _trade(w,who,buy) -> String:
	var s = _state(w)
	var store = s.stores[who]
	var spec = STORES[who]
	if buy:
		if store.bought==w.days: return '今天已售罄'
		if not w.exchange({},{spec.sale:1},-spec.price,func(delta): _cash(w,s,spec.name+'采购',delta)): return '零钱不足'
		store.bought = w.days
	else:
		if not w.take(spec.stock): return '缺少'+spec.stock
		store.goods += 1
	w.dirty(SITES[SHOPS].at)
	return '购得'+spec.sale if buy else '已备货 · 库存 '+str(store.goods)

func _shops(w):
	var s = _state(w)
	var options = {}
	for who in STORES:
		var p = STORES[who]
		if who not in s.stores:
			options['邀请'+who+'开设'+p.name+' · '+w.text(STALL)] = _lease.bind(w,who)
		else:
			var store = s.stores[who]
			options['%s · 存 %d · 供 %s · 每份分成 ¥%d'%[p.name,store.goods,w.text({p.stock:1}),p.share]] = _trade.bind(w,who,false)
			options[p.name+' · 购'+p.sale+' ¥'+str(p.price)+(' · 售罄' if store.bought==w.days else '')] = _trade.bind(w,who,true)
	w.menu('参道市集 · 店主迁入后招商，心情低落时暂停代售',options,_shops.bind(w))

func _meal(w) -> String:
	var s = _state(w)
	if not _open(s,INN): return '请先建好松风旅舍'
	if not w.pay(MEAL): return '缺少餐食材料'
	s.meals += 1
	w.dirty(SITES[INN].at)
	return '已备一人份晚餐，余量顺延'

func _beds(s) -> int:
	return 2+s.stars+int('琴' in s.people and s.people['琴'].mood>0)

func _lodging(w):
	var s = _state(w)
	var options = {'备一份晚餐 · '+w.text(MEAL):_meal.bind(w),'修复公会堂或开店吸引客流 · 琴心情好时加一床':Callable(),'开办当季祭典，引来更多游客':_festival.bind(w)}
	w.menu('旅舍 · 床位 %d · 存餐 %d · 每人一餐，隔夜收 ¥180'%[_beds(s),s.meals],options,_lodging.bind(w))

func _hold(w) -> String:
	var s = _state(w)
	var y = _year(w,s)
	var fair = FAIRS[w.season]
	if not _open(s,HALL): return '先修复旧公会堂'
	if w.season in y.fairs: return '本年度已办过'+fair.name
	if not w.pay(fair.cost): return '祭典物资不足'
	y.fairs[w.season] = fair.name
	s.fair = w.days
	for person in s.people.values(): person.mood = 6
	var income = 100*s.people.size()+60*s.stores.size()
	_cash(w,s,fair.name+'摊费',income)
	w.dirty(SITES[HALL].at)
	w.dirty(SITES[INN].at)
	return '%s · 全员心情满，摊费 ¥%d · 今晚多四位游客'%[fair.name,income]

func _festival(w):
	var s = _state(w)
	var fair = FAIRS[w.season]
	var options = {'举办'+fair.name+' · '+w.text(fair.cost):_hold.bind(w)}
	for season in FAIRS:
		options[season+' · '+FAIRS[season].name+(' · 已举办' if season in _year(w,s).fairs else ' · 待办')] = Callable()
	w.menu('公会堂 · 每年每季一次，收摊费、提振心情与客流',options,_festival.bind(w))

func _make(w) -> String:
	var s = _state(w)
	if w.other:
		if s.ritual==w.days: return '今日已制符'
		if not w.pay(RITUAL): return '缺少灵石或和纸'
		s.ritual = w.days
		s.charms += 2
		w.effect('护佑',360)
		w.dirty()
		return '制成两枚镜纹印 · 获六小时护佑，回表界可给伴手礼加印'
	if s.craft==w.days: return '今日伴手礼已交货'
	if not w.pay(CRAFT): return '缺少蜂蜜或和纸'
	s.craft = w.days
	var price = 220+20*s.stars
	var stamped = s.charms>0
	if stamped:
		s.charms -= 1
		price += 250
		w.give('灵稻种子')
	_cash(w,s,'北山蜜礼',price)
	w.dirty(SITES[SHOPS].at)
	return '蜜礼交货 ¥%d%s'%[price,' · 加印回礼：灵稻种子' if stamped else '']

func _crafts(w):
	var s = _state(w)
	var options = {'表 · 包装蜜礼 ¥220 起 · '+w.text(CRAFT):Callable(),'里 · 制镜纹印 ×2 · '+w.text(RITUAL):Callable(),'每件自动加印一枚 · 加价 ¥250 并获灵稻种子':Callable()}
	options['制作镜纹印' if w.other else '交付北山蜜礼'] = _make.bind(w)
	w.menu('两界特产 · 各界每日一单 · 库存镜纹印 %d'%s.charms,options,_crafts.bind(w))

func day(w):
	if 'village' not in w.build.data: return
	var s = _state(w)
	if s.last>=w.days: return
	s.last = w.days
	var y = _year(w,s)
	var report = PackedStringArray()
	for id in s.projects:
		if s.projects[id] and s.projects[id]<=w.days:
			s.projects[id] = 0
			report.append(id+'开放')
	for who in s.moving.keys():
		if s.moving[who]<=w.days:
			s.people[who] = _resident()
			s.moving.erase(who)
			report.append(who+'迁入')
	var visitors = int(_open(s,HALL))+int(_open(s,INN))+s.stores.size()+s.stars
	if s.fair==w.days-1: visitors += 4
	if visitors and w.weather=='晴': visitors += 1
	s.visitors = visitors
	s.guests = mini(visitors,mini(s.meals,_beds(s))) if _open(s,INN) else 0
	y.visitors += visitors
	y.guests += s.guests
	if s.guests:
		s.meals -= s.guests
		_cash(w,s,'松风旅舍住宿',180*s.guests)
		report.append('住宿 ¥'+str(180*s.guests))
	for who in s.stores:
		var shop = s.stores[who]
		var spec = STORES[who]
		if not s.people[who].mood:
			report.append(who+'心情低落，暂停代售')
			continue
		var sales = mini(shop.goods,mini(visitors,1+int(s.people[who].bond>=3)))
		if sales:
			shop.goods -= sales
			_cash(w,s,spec.name+'分成',sales*spec.share)
			report.append(spec.name+' ¥'+str(sales*spec.share))
	for person in s.people.values():
		if w.days%3==0 and person.served<w.days-2: person.mood = maxi(0,person.mood-1)
	s.news = ' · '.join(report) if report else '暂无新收入 · 记得回应需求、给店铺和旅舍备货'

func _award(w) -> String:
	var s = _state(w)
	var y = _year(w,s)
	if y.award: return '本年度已获表彰'
	if not y.fairs or y.guests<5 or y.orders<5: return '本年需办祭、接待五人住宿、完成五份委托'
	y.award = true
	s.stars += 1
	_cash(w,s,'年度振兴奖',500)
	w.dirty(SITES[HALL].at)
	return '振兴奖 ¥500 · 永久增加一床、一名游客和蜜礼单价 ¥20'

func _annual(w):
	var s = _state(w)
	var options = {'申请年度振兴奖 · 办祭一次、住宿五人、委托五份':_award.bind(w)}
	for year in s.years:
		var y = s.years[year]
		options['%s · 访 %d 宿 %d 单 %d · 净额 ¥%d · %s%s'%[w.town.clock.year_label(year),y.visitors,y.guests,y.orders,y.net,'、'.join(y.fairs.values()),' · 获奖' if y.award else '']] = Callable()
	w.menu('北山年鉴 · 振兴 %d 星 · 每年可永久扩建一次'%s.stars,options,_annual.bind(w))

func menu(w):
	var s = _state(w)
	var date = _date(w)
	_year(w,s)
	var options = {s.news:Callable(),'居民、家庭委托与迁入':_neighbors.bind(w),'公共工程与修复':_projects.bind(w),'市集 · 招商与供货':_shops.bind(w),'旅游 · 备餐与住宿':_lodging.bind(w),'祭典 · '+FAIRS[w.season].name:_festival.bind(w),'表里特产 · 蜜礼与镜纹印':_crafts.bind(w),'历年收支与振兴奖':_annual.bind(w)}
	w.menu('%s/%d/%d · 北山 %d 人 · 商户 %d · 来访 %d 住宿 %d'%[w.town.clock.era,date.month,date.day,s.people.size(),s.stores.size(),s.visitors,s.guests],options,menu.bind(w))
