extends RefCounted

func _choose(t,label: String):
	var menu = t.commands
	for i in menu.entries.size():
		if label in menu.entries[i]:
			menu.select(i-menu.index)
			t.key(KEY_ENTER)
			return
	assert(false,label)

func _close(t):
	while t.commands.visible: t.key(KEY_ESCAPE)

func _shops(w):
	var t = w.town
	var m = w.market
	var wallet = t.story.errands
	var cash = wallet.cash
	w.give('蜂蜜')
	m.board(w)
	_choose(t,'鱼获与牧蜂')
	_choose(t,'卖出　蜂蜜')
	_close(t)
	assert(wallet.cash == cash and w.count('蜂蜜') == 1)
	t.visit_street()
	var shops = t.world.shops
	for i in shops.ORDER.size():
		var home = shops.homes[i]
		t.player = home.lot_origin+Vector2(2.5,6.5)
		assert(m.shop_name(w) == home.design.title)
		home.storey = 1
		assert(m.shop_name(w).is_empty())
		home.storey = 0
		if home.shop_id == 2:
			m.shop(w)
			_choose(t,'卖出　蜂蜜')
			_choose(t,'卖出　蜂蜜')
			_close(t)
			assert(not w.count('蜂蜜') and wallet.cash == cash+m.ORDERS[2]['蜂蜜'])
		if home.shop_id == 3:
			cash = wallet.cash
			m.shop(w)
			_choose(t,'买入　铁矿')
			_choose(t,'买入　铁矿')
			assert(w.count('铁矿') == 2 and wallet.cash == cash-2*m.STOCK[3]['铁矿'])
			cash = wallet.cash
			t.player = Vector2.ZERO
			_choose(t,'买入　铁矿')
			_close(t)
			assert(w.count('铁矿') == 2 and wallet.cash == cash)
			t.player = home.lot_origin+Vector2(2.5,6.5)
			wallet.cash = 0
			m._trade(w,3,'铁矿',true)
			assert(w.count('铁矿') == 2 and wallet.cash == 0)
			wallet.cash = cash

func _estate(w):
	var t = w.town
	var wallet = t.story.errands
	var saved = t.journal.capture(t).duplicate(true)
	for lot in t.story.Plan.lots():
		var stall = lot.stall
		if not stall: continue
		t.player = lot.door
		var item = stall.item
		var price = stall.price
		var before = w.count(item)
		wallet.cash = 0
		if stall.kind != 1:
			w.market._stall_trade(w,stall)
			assert(wallet.cash == 0 and w.count(item) == before)
		wallet.cash = price
		if stall.kind == 1: w.give(item)
		if stall.kind == 2: w.give(stall.cost)
		var stock = w.count(stall.get('cost',''))
		if stall.kind == 3:
			w.energy = 65
			w.food = 65
			w.give('木斧')
			w.instances['木斧'][0].durability = 1
		w.market._stall_trade(w,stall)
		assert(wallet.cash == (price*2 if stall.kind == 1 else 0),lot.title)
		match stall.kind:
			0: assert(w.count(item) == before+1)
			1: assert(w.count(item) == before)
			2: assert(w.count(stall.cost) == stock-1 and w.count(item) == before+1)
			3:
				match item:
					'体力': assert(w.energy == 100)
					'饱食': assert(w.food == 100)
					'保暖': assert(w.active(item))
					'工具修理': assert(w.uses('木斧')==w.TOOL_USES)
				wallet.cash = price
				w.market._stall_trade(w,stall)
				assert(wallet.cash == price)
	var mill = t.minimap.addresses['朝雾饭釜']
	t.player = mill.door
	if w.count('大米'): w.take('大米',w.count('大米'))
	var rice = w.count('米饭')
	wallet.cash = 300
	w.market._stall_trade(w,mill.stall)
	assert(wallet.cash == 300 and w.count('米饭') == rice)
	var shop = t.minimap.addresses['五点半粥铺']
	t.player = shop.door
	var bowls = w.count('粥')
	t.key(KEY_F)
	_choose(t,'买入 粥')
	_choose(t,'买入 粥')
	t.player = mill.door
	_choose(t,'买入 粥')
	_close(t)
	t.player = shop.door
	var receipt = t.journal.capture(t).duplicate(true)
	w.take('粥')
	t.journal.restore(t,receipt)
	assert(t.world.shops.active.address.title == shop.title and w.count('粥') == bowls+2 and wallet.cash == 130)
	t.journal.restore(t,saved)

func _delivery(w):
	var t = w.town
	var e = t.story.errands
	var cash = e.cash
	t.player = t.story.point('麦子')
	t.step(0)
	e.visit(t,'麦子')
	_choose(t,'软吐司')
	_choose(t,'软吐司')
	_close(t)
	assert(w.count('面包') == 1 and e.cash == cash-120)
	e.trade('千代婆婆',t)
	assert(not e.delivered and w.count('面包') == 1)
	w.take('面包')
	t.player = t.story.point('千代婆婆')
	t.step(0)
	e.trade('千代婆婆',t)
	assert(not e.delivered and e.cash == cash-120)
	w.give('面包',2)
	e.trade('千代婆婆',t)
	e.trade('千代婆婆',t)
	assert(e.delivered and e.cash == cash+80 and w.count('面包') == 1)
	w.advance(1440)
	assert(not e.delivered and e.bought.is_empty() and e.cash == cash+80)
	t.step(0)
	t.player = t.story.point('千代婆婆')
	e.trade('千代婆婆',t)
	assert(e.delivered and e.cash == cash+280 and not w.count('面包'))

func _jobs(w):
	var t = w.town
	var m = w.market
	var wallet = t.story.errands
	var cash = wallet.cash
	var job = m._job(w,0)
	w.give(job[0],job[1]*2)
	m._deliver(w,0)
	assert(wallet.cash == cash and w.count(job[0]) == job[1]*2)
	t.player = t.story.point('奈绪')
	t.story.state = 'home'
	t.shrine.stage = 3
	t.precinct.stage = 4
	t.precinct.seals = t.precinct.TRAILS.keys()
	t.life.friendship[0] = 2
	m.resident(w,'奈绪')
	_choose(t,'交付')
	_choose(t,'交付')
	_close(t)
	assert(wallet.cash == cash+job[2]+220 and t.life.friendship[0] == 3)
	assert(w.count(job[0]) == job[1] and w.count('饼干') == 1 and w.count('御守') == 1)
	w.advance(1440)
	t.player = t.story.point('奈绪')
	job = m._job(w,0)
	w.give(job[0],job[1])
	m._deliver(w,0)
	assert(t.life.friendship[0] == 4 and w.count('饼干') == 2)

func _fair(w):
	var t = w.town
	var m = w.market
	var cash = t.story.errands.cash
	t.player = t.world.shops.homes[t.world.shops.ORDER.find(0)].lot_origin+Vector2(2.5,6.5)
	w.give('花瓣',2)
	m._enter(w,'花瓣')
	assert(w.count('花瓣') == 2 and t.life.last_fair == -1)
	t.minutes = 7*1440+600
	t.story.sync_clock(t.minutes)
	w.give('白菜')
	m._enter(w,'白菜')
	assert(w.count('白菜') == 1 and t.life.last_fair == -1)
	m.shop(w)
	_choose(t,'北山春祭')
	_choose(t,'花瓣')
	_close(t)
	m._enter(w,'花瓣')
	assert(w.count('花瓣') == 1 and t.life.last_fair == 7)
	assert(t.story.errands.cash == cash+450 and t.life.friendship == [5,1,1])

func run(w):
	var t = w.town
	_close(t)
	t.journal.restore(t,t.first_day.duplicate(true))
	_shops(w)
	_estate(w)
	_delivery(w)
	_jobs(w)
	_fair(w)
	t.return_mountain()
	assert(w.count('花瓣') == 1 and t.life.last_fair == 7 and not w.market.shop_name(w))
	var saved = t.journal.capture(t).duplicate(true)
	var cash = t.story.errands.cash
	t.life.friendship[0] = 0
	t.life.completed.clear()
	t.life.last_fair = -1
	t.story.errands.cash = 0
	t.journal.restore(t,saved)
	assert(t.life.friendship == [5,1,1] and t.life.completed[3] == 2 and t.life.last_fair == 7)
	assert(t.story.errands.cash == cash and w.count('花瓣') == 1)
	t.journal.restore(t,t.first_day.duplicate(true))
