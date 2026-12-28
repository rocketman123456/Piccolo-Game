extends RefCounted

const Bag = preload('res://bag.gd')
const Cabin = preload('res://cabin.gd')
const Fields = preload('res://fields.gd')
const Street = preload('res://street.gd')
const Pasture = preload('res://pasture.gd')
const SEED_PRICES = [9,14,24,36,65,68,55,70]
const WORKSHOP = [
	[{Bag.WOOD:2,Bag.STONE:3},{Bag.GLASS:2}],
	[{Bag.RADISH:1},{Bag.FEED:5}],
	[{Bag.CARROT:1},{Bag.FEED:8}],
	[{Bag.DRIED:1},{Bag.FERTILIZER:4}],
	[{Bag.PUMPKIN:1},{Bag.FEED:28}]]
const KITCHEN = [
	[{Bag.RADISH:1,Bag.CARROT:1},{Bag.MEAL:1}],
	[{Bag.POTATO:1,Bag.EGG:1},{Bag.MEAL:1}],
	[{Bag.STRAWBERRY:1,Bag.MILK:1},{Bag.MEAL:1}],
	[{Bag.EGG:2,Bag.MILK:1},{Bag.MEAL:1}],
	[{Bag.CABBAGE:1,Bag.DRIED:1},{Bag.MEAL:2}],
	[{Bag.RADISH:2},{Bag.PICKLES:1}],
	[{Bag.CUCUMBER:1},{Bag.PICKLES:1}],
	[{Bag.CABBAGE:1},{Bag.PICKLES:2}]]
const STOVE_RECIPES = [
	[{Bag.DRIED:1,Bag.PICKLES:1,Bag.EGG:1},{Bag.MEAL:3}],
	[{Bag.HONEY:1,Bag.MILK:1,Bag.STRAWBERRY:1},{Bag.MEAL:3}]]
const JOBS = [
	['唱片店的午饭',Bag.MEAL,1,'谢谢！店里放的那张唱片，是三浦借来的。'],
	['木廊换灯纸',Bag.GLASS,3,'旧分校的梁柱还在，等祭典那天点上灯吧。'],
	['跑步队的点心',Bag.CARROT,2,'下次一起跑到山上的鸟居吧！']]
const FAIRS = {'春':'北山春祭','夏':'纳凉灯会','秋':'丰收市集','冬':'雪夜集市'}
const UPGRADES = [Bag.HOE,Bag.CAN,Bag.RADISH_SEED,Bag.BASKET,Bag.AXE,Bag.PICK]

var pasture = Pasture.new()
var planner = preload('res://planner.gd').new()
var visits = [0,0,0]
var banquet = -1
var archive_solved = false
var completed = {}
var friendship = [0,0,0]
var last_fair := -1
var blossoms := 0

func snapshot() -> Dictionary:
	return {pasture=pasture.snapshot(),completed=completed.duplicate(),friendship=friendship.duplicate(),last_fair=last_fair,blossoms=blossoms,
		planner=planner.snapshot(),visits=visits.duplicate(),banquet=banquet,archive_solved=archive_solved}

func restore(data: Dictionary):
	pasture.restore(data.pasture)
	completed = data.completed.duplicate()
	friendship.assign(data.friendship)
	last_fair = data.last_fair
	blossoms = data.blossoms
	planner.restore(data.get('planner',{}))
	visits.assign(data.get('visits',[0,0,0]))
	banquet = data.get('banquet',-1)
	archive_solved = data.get('archive_solved',false)

func draw(art):
	pasture.draw(art)

func new_day(town):
	pasture.dawn(town.today(),town.bag.granary if 'feeder' in town.farm.facilities.built else null)

func menu(town):
	var bag = town.bag
	town.menu('鸣坂经营  ·  ¥%d  ·  %s' % [bag.coins,_fair_title(town)],{
		'田中种苗店  ·  种子 / 肥料 / 饲料':_seeds.bind(town),
		'北山木工所  ·  建材 / 家具配料':_lumber.bind(town),
		'五金店  ·  农具升级 / 背包扩容':_tools.bind(town),
		'工作台  ·  配方 / 加工 / 料理':_workbench.bind(town),
		'农协  ·  今日订单 / 卖货箱 ¥%d' % bag.sale_total():_orders.bind(town),
		'东牧场  ·  母鸡 / 奶牛 / 喂食 / 收取':pasture.menu.bind(town),
		'商店街  ·  村民委托 / 失约':_villagers.bind(town),
		'祭典  ·  参展 / 纪念家具':_fair.bind(town),
		'旧货店  ·  收藏与特殊图纸':_collection.bind(town),
		'收支账本  ·  %d 笔' % bag.ledger.size():_ledger.bind(town),
		'今日概览 · 追踪 / 天气 / 日结':planner.menu.bind(town)},menu.bind(town))

func _seeds(town):
	var choices = {}
	for i in Bag.SEEDS.size():
		var id = Bag.SEEDS[i]
		var spec = Fields.SPECIES[id]
		choices['%s  ·  %s %d天  ·  ¥%d  ·  随身%d' % [Bag.NAMES[id],spec.seasons,spec.days,SEED_PRICES[i],town.bag.items[id]]] = _quantity.bind(town,id,SEED_PRICES[i])
	for id in [Bag.FERTILIZER,Bag.FEED]:
		var price = 18 if id == Bag.FERTILIZER else 8
		choices['%s  ·  ¥%d  ·  随身%d' % [Bag.NAMES[id],price,town.bag.items[id]]] = _quantity.bind(town,id,price)
	town.menu('田中种苗  ·  %s季  ·  ¥%d' % [town.season(town.today()),town.bag.coins],choices,_seeds.bind(town))

func _quantity(town,id: int,price: int):
	var options = {}
	for n in [1,5,10,20]:
		options['购买 %s ×%d  ·  ¥%d' % [Bag.NAMES[id],n,n*price]] = _buy.bind(town.bag,{id:n},price*n)
	town.menu('%s  ·  随身%d  ·  ¥%d' % [Bag.NAMES[id],town.bag.items[id],town.bag.coins],options,_quantity.bind(town,id,price))

func _lumber(town):
	var options = {}
	for i in 3:
		var id = Bag.MATERIALS[i]
		var price = [5,7,15][i]
		options['%s  ·  ¥%d' % [Bag.NAMES[id],price]] = _quantity.bind(town,id,price)
	for kind in [Cabin.BED,Cabin.CABINET,Cabin.FRIDGE,Cabin.STOVE,Cabin.TV,Cabin.DESK,Cabin.LAMP]:
		var cost: Vector3i = Cabin.COST[kind]
		var price = cost.x*5+cost.y*7+cost.z*15
		var contents = {Bag.WOOD:cost.x,Bag.STONE:cost.y,Bag.GLASS:cost.z}
		options['%s  ·  %s  ·  ¥%d' % [Cabin.NAMES[kind],_list(contents),price]] = _buy.bind(town.bag,contents,price)
	town.menu('北山木工所  ·  ¥%d  ·  配料购入后在宅地按图施工' % town.bag.coins,options,_lumber.bind(town))

func _buy(bag,contents: Dictionary,price: int) -> String:
	if bag.coins < price: return '余额不足，还差 ¥%d' % (price-bag.coins)
	if not bag.trade({},contents): return '背包空间不足，未扣款'
	var label = '购入 '+_list(contents)
	bag.earn(-price,label)
	return label+'  ·  余额 ¥%d' % bag.coins

func _tools(town):
	var bag = town.bag
	var options = {}
	for id in UPGRADES:
		var title = '播种器' if id == Bag.RADISH_SEED else Bag.NAMES[id]
		var level: int = bag.tool_level[id]
		var effect = '采集增产' if id in [Bag.AXE,Bag.PICK] else '横向三格 → 九格'
		if id == Bag.BASKET: effect += ' / 采集增产'
		var text = '已满级' if level == 2 else '¥%d + 石材×%d' % [120*(level+1),3*(level+1)]
		options['%s +%d  ·  %s  ·  %s' % [title,level,effect,text]] = _upgrade.bind(town,id)
	var size = bag.backpack.size()
	options['背包 %d 格  ·  ' % size+('已满级' if size >= 48 else '扩容八格 ¥%d' % _expand_price(bag))] = _expand.bind(bag)
	town.menu('五金店  ·  ¥%d  ·  石材 %d' % [bag.coins,bag.available_stock().y],options,_tools.bind(town))

func _upgrade(town,id: int) -> String:
	var bag = town.bag
	var level: int = bag.tool_level[id]+1
	if level > 2: return '已经满级'
	if id in Bag.TOOLS and bag.find_slot(id) < 0: return '请先取回工具'
	if bag.coins < level*120: return '余额不足'
	if not bag.change_stock(Vector3i(0,-3*level,0)): return '未锁定石材不足'
	var title = '播种器' if id == Bag.RADISH_SEED else Bag.NAMES[id]
	bag.tool_level[id] = level
	bag.earn(-120*level,'升级'+title)
	town.refresh_farm()
	return title+'已升级至 +%d' % level

func _expand_price(bag) -> int:
	return 20*(bag.backpack.size()-16)

func _expand(bag) -> String:
	var price = _expand_price(bag)
	if bag.backpack.size() >= 48: return '背包已经满级'
	if bag.coins < price: return '余额不足'
	bag.expand()
	bag.earn(-price,'背包扩容')
	return '背包已扩至 %d 格' % bag.backpack.size()

func _list(items: Dictionary) -> String:
	var result = []
	for id in items:
		if items[id]: result.append('%s×%d' % [Bag.NAMES[id],items[id]])
	return ' + '.join(result)

func _workbench(town):
	var options = {'料理 / 腌渍  ·  灶台可调用冰箱':_recipes.bind(town,false),
		'农场设施  ·  晒制 / 堆肥 / 育苗 / 扩田':town.farm.facilities.menu.bind(town,-1)}
	for recipe in WORKSHOP:
		options[_list(recipe[0])+' → '+_list(recipe[1])] = _craft.bind(town.bag,recipe,false)
	town.menu('工作台  ·  建材可取自储物箱',options,_workbench.bind(town))

func _recipes(town,stove: bool):
	var options = {}
	for recipe in (KITCHEN+STOVE_RECIPES if stove else KITCHEN):
		options[_list(recipe[0])+' → '+_list(recipe[1])] = _craft.bind(town.bag,recipe,stove)
	town.menu('燃气灶  ·  随身 + 冰箱' if stove else '随身料理  ·  仅使用背包食材',options,_recipes.bind(town,stove))

func _craft(bag,recipe: Array,stove: bool) -> String:
	var inputs: Dictionary = recipe[0]
	var outputs: Dictionary = recipe[1]
	if Bag.GLASS in outputs:
		var delta = Vector3i(-inputs[Bag.WOOD],-inputs[Bag.STONE],outputs[Bag.GLASS])
		if not bag.change_stock(delta): return '木石不足或没有空间存放玻璃'
	else:
		var costs = {}
		for id in inputs:
			costs[id] = mini(bag.carried.available(id),inputs[id])
			var shortage = inputs[id]-costs[id]
			if shortage and (not stove or bag.fridge.available(id) < shortage): return '缺少未锁定的'+Bag.NAMES[id]
		if not bag.trade(costs,outputs): return '背包没有空间存放成品'
		for id in inputs:
			if inputs[id] > costs[id]: bag.fridge.remove(id,inputs[id]-costs[id])
	return '制成 '+_list(outputs)

func _orders(town):
	var day: int = town.today()
	var bag = town.bag
	var options = {'卖货箱明细 / 收购价  ·  到田北金扣箱确认出售':_prices.bind(town)}
	var crops = []
	for seed in Bag.SEEDS:
		var spec = Fields.SPECIES[seed]
		if town.season(day) in spec.seasons: crops.append(spec.fruit)
	var today = [crops[day%crops.size()],[Bag.MEAL,Bag.PICKLES,Bag.DRIED][day%3],[Bag.EGG,Bag.MILK,Bag.HONEY][day%3]]
	for i in today.size():
		var id = today[i]
		var n = 2 if i == 0 else 1
		var reward = Bag.PRICES[id]*n*2
		var label = ['蔬果店','食堂','咖啡馆'][i]+' · %s×%d  ·  ¥%d  ·  ' % [Bag.NAMES[id],n,reward]
		label += '已交付' if completed.get(i) == day else '交付（随身%d）' % bag.carried.available(id)
		options[label] = _deliver.bind(town,i,id,n,reward)
	for q in [1,2]:
		var fruit = crops[(day+q-1)%crops.size()]
		var price = Bag.PRICES[fruit]*(q+2)
		var label = '精选 · %s以上%s×1 · ¥%d · ' % [Bag.QUALITY[q],Bag.NAMES[fruit],price]
		label += '已交付' if completed.get(5+q) == day else '可交%d' % bag.carried.available(fruit,q)
		options[label] = _premium.bind(town,fruit,q,price)
	town.menu('农协 · 每日换单 · 精选只收达标作物',options,_orders.bind(town))

func _premium(town,id,q,price) -> String:
	if completed.get(5+q) == town.today(): return '今天已交付'
	if town.bag.carried.remove(id,1,q) < 0: return '缺少未锁定的达标作物 · 施肥或用优质种子培育'
	town.bag.sync()
	completed[5+q] = town.today()
	town.bag.earn(price,'精选 · '+Bag.NAMES[id])
	return '精选订单 +¥%d' % price

func _prices(town):
	var bag = town.bag
	var options = {}
	for id in Bag.PRICES:
		var text = '%s · 箱内可售 %d · 普通 ¥%d / 优质 ¥%d / 特级 ¥%d' % [Bag.NAMES[id],bag.shipping.available(id),Bag.Chest.price(id,0),Bag.Chest.price(id,1),Bag.Chest.price(id,2)]
		options[text] = Callable()
	town.menu('卖货箱  ·  合计 ¥%d  ·  选择任一行返回上一级' % bag.sale_total(),options)

func _deliver(town,key:int,id:int,n:int,reward:int) -> String:
	var day: int = town.today()
	if completed.get(key) == day: return '今天已交付'
	if not town.bag.take(id,n): return '随身没有足够的未锁定'+Bag.NAMES[id]
	completed[key] = day
	var label = '订单 · '+Bag.NAMES[id]
	if key >= 3:
		var who = key-3
		friendship[who] += 1
		label = Street.NAMES[who]+'委托'
	town.bag.earn(reward,label)
	if key >= 3: return '%s  「%s」  +¥%d' % [Street.NAMES[key-3],JOBS[key-3][3],reward]
	return label+'  +¥%d' % reward

func _villagers(town):
	var options = {}
	for i in JOBS.size():
		var job = JOBS[i]
		var amount = [250,75,190][i]
		var label = '%s · %s · %s×%d · ¥%d · %s%d' % [Street.NAMES[i],job[0],Bag.NAMES[job[1]],job[2],amount,stage(i),friendship[i]]
		if completed.get(3+i) == town.today(): label += ' · 已交付'
		options[label] = _deliver.bind(town,3+i,job[1],job[2],amount)
	for i in JOBS.size():
		var next = visits[i]
		var title = '已读完' if next == 2 else EVENTS[i][next][0]+' · 交情%d' % [1,3][next]
		options['个人事件 · '+Street.NAMES[i]+' · '+title] = visit.bind(town,i)
	options['调查手册 · 人物行踪与证词'] = town.story.notebook.bind(town)
	options['失约  ·  '+town.story.objective()] = _clue.bind(town)
	options['领取朱漆鸟居图纸  ·  解决失约并与三人相识'] = _gate.bind(town)
	town.menu('村民委托  ·  每人每天一次，选择即交付',options,_villagers.bind(town))

func _clue(town) -> String:
	if not town.story.clues: return '前往商店街 · '+town.story.objective()
	return '最新线索 · '+town.story.clues.back()

func _gate(town) -> String:
	if 'torii' in town.bag.unlocked: return '已收藏 · 建造时切换推门款式'
	if town.story.state != 'home': return '先去商店街调查 · '+town.story.objective()
	if 0 in friendship: return '尚未相识 · '+Street.NAMES[friendship.find(0)]
	town.bag.unlocked.append('torii')
	town.story.clues.append('源叔赠予了旧分校的朱漆鸟居图纸')
	return '源叔送来朱漆鸟居图纸 · 建造时切换推门款式'

func _fair_title(town) -> String:
	var day: int = town.today()
	var wait = posmod(7-day,28)
	return FAIRS[town.season(day+wait)]+(' · 今天' if not wait else ' · %d 天后' % wait)

func _fair(town):
	var options = {}
	var bag = town.bag
	for id in Bag.PRICES:
		if not bag.carried.available(id): continue
		var label = '%s ×1  ·  参展 ¥%d 起' % [Bag.NAMES[id],Bag.PRICES[id]*3]
		options[label] = _enter.bind(town,id)
	options['共办长桌宴 · 便当、蜂蜜各1 · 三人交情各+1'] = feast.bind(town)
	options['查看祭典纪念品 / 特殊图纸'] = _collection.bind(town)
	town.menu(_fair_title(town)+'  ·  每四周一次，交一件农产品，首展送朱提灯图纸',options,_fair.bind(town))

func _enter(town,id: int) -> String:
	var day: int = town.today()
	if day%28 != 7: return '尚未开市 · '+_fair_title(town)
	if day == last_fair: return '本届已经参展了'
	var bag = town.bag
	var quality = bag.take_one(id)
	if quality < 0: return '请携带未锁定的展品'
	last_fair = day
	var prize = Bag.Chest.price(id,quality)*3
	var fair = FAIRS[town.season(day)]
	bag.earn(prize,fair)
	var text = fair+' · '+Bag.QUALITY[quality]+Bag.NAMES[id]+'  +¥%d' % prize
	if 'lantern' not in bag.unlocked:
		bag.unlocked.append('lantern')
		text += ' · 解锁朱提灯'
	return text

func _collection(town):
	var known = town.bag.unlocked
	var options = {}
	options['朱提灯  ·  '+('已收藏 · 切换石灯笼款式' if 'lantern' in known else '首次祭典参展')] = _fair.bind(town)
	options['朱漆鸟居  ·  '+('已收藏 · 切换推门款式' if 'torii' in known else '失约与村民委托')] = _villagers.bind(town)
	options['旧分校的花押  ·  '+('已收藏 · 竹屏风前更换祭典服' if 'crest' in known else '购入祭典服 ¥380')] = _crest.bind(town.bag)
	town.menu('旧货店  ·  ¥%d  ·  北山收藏' % town.bag.coins,options,_collection.bind(town))

func _crest(bag) -> String:
	if 'crest' in bag.unlocked: return '到竹屏风或衣柜前换上祭典服'
	if bag.coins < 380: return '余额不足'
	bag.earn(-380,'祭典服')
	bag.unlocked.append('crest')
	return '取得祭典服，可在竹屏风或衣柜前换装'

func _ledger(town,offset = 0):
	var bag = town.bag
	var options = {}
	var end = bag.ledger.size()-offset
	for i in range(end-1,maxi(-1,end-41),-1):
		options['第%d笔  %s' % [i+1,bag.ledger[i]]] = Callable()
	if end > 40: options['查看更早的收支'] = _ledger.bind(town,offset+40)
	if offset: options['查看较新的收支'] = Callable()
	town.menu('收支  ·  余额 ¥%d  ·  选择任一笔返回上一级' % bag.coins,options)

func interact(town,item) -> String:
	var bag = town.bag
	match item.kind:
		Cabin.TABLE:
			var text = town.cabin.interact(town.player)
			if bag.carried.available(Bag.MEAL): town.menu(text,{'吃便当  ·  修复随身工具':_eat.bind(bag),'查看祭典':_fair.bind(town)})
			return text
		Cabin.BED: town.menu('床头的北山御守',{'睡到明早六点':town.sleep_night,'保存与读取':town.save_menu})
		Cabin.CABINET,Cabin.SCREEN: _closet(town,item.kind == Cabin.CABINET)
		Cabin.FRIDGE: return town.open_chest(bag.fridge)
		Cabin.STOVE: _recipes(town,true)
		Cabin.SINK: _sink(town)
		Cabin.DESK: town.menu('写字台',{'今日概览':planner.menu.bind(town),'经营日结':planner.ledger.bind(town),'今日订单':_orders.bind(town),'村民委托':_villagers.bind(town),'分校底片 · 冲洗旧照片':develop.bind(town),'调查手册':town.story.notebook.bind(town)})
		Cabin.TV:
			var day = town.today()
			town.menu('北山电视 · 今天%s，明天%s' % [town.weather(day),town.weather(day+1)],{'七日气象':planner.forecast.bind(town),'町内新闻  ·  '+town.story.objective():_villagers.bind(town),_fair_title(town):_fair.bind(town),'农协行情':_prices.bind(town)})
		Cabin.BOOKCASE: town.menu('鸣坂町志',{'配方簿':_workbench.bind(town),'作物图鉴':town.farm.facilities._guide.bind(town),'北山收藏':_collection.bind(town)})
		Cabin.CHAIR,Cabin.SOFA,Cabin.BENCH: town.menu('坐下休息',{'小坐一小时':town.wait_hours.bind(1),'小睡三小时':town.wait_hours.bind(3)})
		Cabin.FENCE: pasture.menu(town)
		Cabin.PLANT,Cabin.PLANTER: return _flowers(town,item)
		_: return town.cabin.interact(town.player)
	return ''

const EVENTS = [
	[['唱片套上的日期','奈绪：夹层里有一张底片，背面写着四月十三日。'],['空白曲目','奈绪：最后一首没有刻上去。那晚大家都去了分校。']],
	[['旧木廊','源叔：底片上那道裂纹不是划痕，是木廊的旧梁。'],['灯下的字','源叔：把底片放到写字台上，旁边点一盏落地灯。']],
	[['山道的脚印','秋：脚印穿过了菜田。有人背着一台相机。'],['暗房的配方','秋：拿一根优质胡萝卜换显影液，农协会替你付邮费。']]]

func stage(i):
	return '挚友' if friendship[i] >= 3 else ('相识' if friendship[i] else '初见')

func visit(town,i) -> String:
	var step = visits[i]
	if step == 2: return '回忆已记入调查手册'
	if friendship[i] < [1,3][step]: return '先完成委托，或一起参加祭典长桌宴'
	var who = Street.NAMES[i]
	if not town.mystery or town.story.target(town.player) != who: return '到商店街找'+who+' · 调查手册可查行踪'
	var note = EVENTS[i][step][1]
	town.story.clues.append(note)
	visits[i] += 1
	if visits.min() == 2: town.story.clues.append('分校底片：失约结案后，交一张精选订单，在同层点亮落地灯，用写字台和优质胡萝卜冲洗。')
	return note

func feast(town) -> String:
	if town.today()%28 != 7: return '还没开席 · '+_fair_title(town)
	if banquet == town.today(): return '本届已开席'
	if not town.bag.trade({Bag.MEAL:1,Bag.HONEY:1},{}): return '请带未锁定的便当和蜂蜜各一份'
	banquet = town.today()
	for i in friendship.size(): friendship[i] += 1
	return '奈绪摆碗，源叔挂灯，秋分蜂蜜 · 三人交情各 +1'

func develop(town) -> String:
	if archive_solved: return '照片已收入调查手册'
	if town.story.state != 'home' or visits.min() < 2: return '先解决失约，收集三人的六段回忆'
	if not completed.has(6) and not completed.has(7): return '先向农协交一次精选订单，换取显影液'
	var lit = false
	for part in town.cabin.parts:
		if part.level == town.cabin.storey and part.kind == Cabin.LAMP and not part.opened:
			lit = true
			break
	if not lit: return '请点亮写字台同层的落地灯'
	if town.bag.carried.remove(Bag.CARROT,1,1) < 0: return '还需要未锁定的优质以上胡萝卜一根'
	town.bag.sync()
	archive_solved = true
	town.story.clues.append('分校合影：三浦站在相机后的镜子里。那晚他并没有失约。')
	town.bag.earn(600,'分校合影 · 町志稿费')
	return '镜中出现了三浦 · 合影收录于町志，稿费 ¥600'

func _eat(bag) -> String:
	var worn = bag.worn_tools()
	if not worn: return '工具都完好，便当留到下次吧'
	if not bag.take(Bag.MEAL,1): return '需要一份便当'
	bag.repair_tools(worn)
	return '吃完便当，顺手修好了 %d 件工具' % worn.size()

func _closet(town,cabinet: bool):
	var options = {}
	if cabinet: options['打开衣柜  ·  存取服饰'] = town.open_chest.bind(town.bag.wardrobe)
	options['换回校服'] = _change.bind(town,0)
	options['换上工作服'] = _change.bind(town,1)
	if 'crest' in town.bag.unlocked: options['换上祭典服'] = _change.bind(town,3)
	town.menu('衣柜' if cabinet else '竹屏风',options)

func _change(town,outfit: int) -> String:
	if outfit == 1 and not town.bag.items[Bag.COAT] and not town.bag.wardrobe.counts[Bag.COAT]: return '请取回工作服'
	town.set_outfit(outfit)
	return '已更换衣着'

func _sink(town):
	var bag = town.bag
	var options = {'补满水壶':bag.repair.bind(Bag.CAN)}
	for i in bag.carried.stacks.size():
		var s = bag.carried.stacks[i]
		if s and not s.locked and s.id in Bag.CROPS and not s.quality:
			options['清洗整组%s ×%d  ·  第%d格 → 优质' % [Bag.NAMES[s.id],s.count,i+1]] = _wash.bind(s)
	town.menu('洗菜池  ·  可清洗普通作物',options)

func _wash(stack: Dictionary) -> String:
	stack.quality = 1
	return '洗净了泥土 · 优质'+Bag.NAMES[stack.id]

func _flowers(town,item) -> String:
	var day: int = town.today()
	if not item.inscription:
		if not town.bag.take(Bag.FERTILIZER,1): return '种下报春花需要肥料 ×1'
		item.inscription = str(day+3)
		return '种下了报春花，三天后可采花上市'
	var wait = int(item.inscription)-day
	if wait > 0: return '报春花还有 %d 天开放' % wait
	item.inscription = ''
	blossoms += 1
	town.bag.earn(55,'报春花')
	return '卖出第 %d 束报春花  +¥55' % blossoms
