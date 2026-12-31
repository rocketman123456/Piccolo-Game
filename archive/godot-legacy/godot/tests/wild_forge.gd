extends RefCounted

# External sources are gathered in the field, not inferred from the absence of
# a recipe. Include their tool/room gates in the same closure as crafts.
func _reachable(w):
	var f = w.forge
	var reached = {'':true}
	for raw in ['原木','树枝','碎石','藤蔓','杂草','清水','花瓣','树皮','松脂','梅子','柿子','红叶','香菇','竹笋','蕨菜','御神木','灵木','牧草','水稻种子','灵稻种子','蚯蚓','蜂蜜','百花蜜']:
		reached[raw] = true
	var gates = {
		'竹材':['木斧'],'石材':['木镐'],'黏土':['石铲'],'细沙':['木铲'],'砂砾':['石铲'],
		'泥土':['木铲'],'青石':['石镐'],'花岗岩':['石镐'],
		'铁矿':['石镐'],'铜矿':['石镐'],'煤炭':['石镐'],'金矿':['铁镐'],'灵石':['铁镐'],
		'御厨房':['木板','石材','玻璃'],'稻束':['稻秧','木锄','木铲'],'灵稻束':['灵稻秧','木锄','木铲'],
		'稻草':['木镰刀'],'鱼':['木钓竿'],'月露':['灵钓竿'],'生肉':['饲料'],'皮革':['饲料'],'粪肥':['饲料'],
		'鸡蛋':['饲料'],'鸭蛋':['饲料'],'牛奶':['奶桶'],'羊奶':['奶桶'],'羊毛':['剪毛剪'],'兔毛':['剪毛剪']}
	for crop in w.flora.CROPS:
		if crop not in ['水稻','灵稻']: gates[crop] = ['木锄']
	var last = -1
	while reached.size()!=last:
		last = reached.size()
		for raw in gates:
			if reached.has_all(gates[raw]): reached[raw] = true
		for r in f.recipes:
			if not reached.has(r[3]) or not reached.has_all(r[2].keys()): continue
			reached[r[0]] = true
			for id in f.BONUS.get(r[3]+r[0],{}): reached[id] = true
	for r in f.recipes:
		assert(reached.has(r[3]) and reached.has_all(r[2].keys()),'制作链不通：'+str(r))
		assert(f.sources[r[0]].count(r)==1,'配方重复或无法查询：'+str(r))
		for id in f.BONUS.get(r[3]+r[0],{}): assert(f.sources[id].count(r)==1,'无法查询副产物：'+id)
		for id in r[2]:
			assert(id in f.sources or f._gather_hint(w,id),'缺少获取提示：'+id)
	for id in w.build.catalog: assert(reached.has(id),'无法制作：'+id)
	for id in w.water.WORKS: assert(reached.has(id),'无法制作：'+id)
	for id in f.FUELS: assert(reached.has(id),'无法获取燃料：'+id)
	for id in ['杂草','粪肥','稻壳','陶罐','陶碗','草木染料','干香菇','菜籽油']:
		var options = {}
		f.uses(w,id,options)
		assert(not options.is_empty(),'没有用途：'+id)
		var choices = []
		for choice in options.values(): choices.append(choice.get_bound_arguments()[1])
		for r in f.recipes:
			if id in r[2]: assert(r in choices,'用途页漏列配方：'+str(r))
	for id in ['神馔','稻米','饭团','山菜荞麦面','咖喱饭','祭典便当','铁镐','灵钓竿','铁锭','米糠','木屑']:
		assert(reached.has(id),id)

func _place(w,id):
	for z in range(12,40):
		for x in range(12,60):
			var k = Vector3i(x,0,z)
			w.town.player = w.pos(k)-Vector2.DOWN
			# These jobs test delivery to the backpack, not linked storage.
			if w.build._check(w,k,id) or w.build.stores(k): continue
			w.build.place(w,k,id)
			assert(w.build.has_at(k,id))
			return k
	assert(false,'未找到建造点')

func run(w):
	_reachable(w)
	var f = w.forge
	var board = f.sources['木板'][0]
	assert(not f._known(w,board))
	w.give('原木',2)
	assert(f._known(w,board))
	for i in 2: f.craft(w,board)
	assert(w.count('木板')==8 and not w.count('原木') and f._known(w,board))
	f.craft(w,f.sources['简易工作台'][0])
	w.give('树枝')
	f.craft(w,f.sources['木棍'][0])
	w.give('碎石',5)
	f.craft(w,f.sources['石镐'][0])
	assert(w.tool('镐')==1 and w.use_tool('镐'))
	f.repair(w,'石镐')
	assert(w.uses('石镐')==60 and w.count('碎石')==2)
	var saw = f.sources['锯木台'][0]
	w.give('碎石')
	f.craft(w,saw)
	assert(w.count('木板')==4 and w.count('碎石')==3 and not f.data)
	var bench = _place(w,'简易工作台')
	f.craft(w,saw)
	assert(f.busy(bench) and not w.count('木板') and not w.count('锯木台'))
	w.build.remove(w,bench)
	assert(w.build.has_at(bench,'简易工作台'))
	w.advance(8)
	assert(w.count('锯木台')==1 and not f.busy(bench))
	var first = _place(w,'锯木台')
	w.give('原木',3)
	var cut = f.sources['木板'][1]
	f.craft(w,cut,first)
	f.craft(w,cut,first)
	w.give('锯木台')
	var second = _place(w,'锯木台')
	f.craft(w,cut,second)
	var saved = w.snapshot().duplicate(true)
	f.data.clear()
	w.restore(saved)
	w.town.player = Vector2(0,4)
	w.advance(5)
	assert(w.count('木板')==12 and f.busy(first) and not f.busy(second))
	w.advance(120)
	assert(w.count('木板')==18 and w.count('木屑')==6 and not f.data)
	f.craft(w,f.sources['木地板'][0])
	assert(w.count('木地板')==4 and w.count('木板')==15)
	w.take('木屑',6)
	w.give('炭窑')
	var kiln = _place(w,'炭窑')
	var charcoal = f.sources['木炭'][0]
	w.give('原木')
	f.craft(w,charcoal)
	assert(w.count('原木')==1 and not f.busy(kiln))
	w.give('原木')
	f.craft(w,charcoal)
	assert(not w.count('原木') and f.busy(kiln))
	w.advance(15)
	assert(w.count('木炭')==4)
	w.give('神匠工作台')
	var advanced = _place(w,'神匠工作台')
	w.give('石材',6)
	w.give('黏土',2)
	f.craft(w,f.sources['熔炉'][0],advanced)
	assert(f.busy(advanced))
	w.advance(12)
	assert(w.count('熔炉')==1)
	_place(w,'熔炉')
	w.give('铁矿')
	f.craft(w,f.sources['铁锭'][0])
	w.advance(10)
	assert(w.count('铁锭')==1 and w.count('木炭')==3)
	w.give('米饭')
	f.craft(w,f.sources['饭团'][0])
	w.food = 10
	w.energy = 10
	f.eat(w,'饭团')
	assert(w.count('饭团')==1 and w.food==21 and w.energy==15)
	w.give('咖喱饭')
	f.eat(w,'咖喱饭')
	assert(w.active('勤作') and not w.count('咖喱饭'))
	w.advance(240)
	assert(not w.active('勤作'))
	var sacred = f.sources['神馔'][0]
	for id in sacred[2]: w.give(id,sacred[2][id])
	f.craft(w,sacred)
	assert(w.has(sacred[2]) and not f.data)
	var p = w.town.precinct
	p.stage = 2
	p.inside = true
	p.pos = p.HALL['御厨房']
	w.town.player = p.pos
	f.craft(w,sacred)
	assert(not w.has(sacred[2]) and not w.count('神馔'))
	w.advance(sacred[4])
	f.eat(w,'神馔')
	assert(w.active('护佑'))
