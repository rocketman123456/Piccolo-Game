extends RefCounted

func run(w):
	var t = w.town
	var m = w.market
	var saved = t.journal.capture(t).duplicate(true)
	var wallet = t.story.errands
	var first = m._date(w,0)
	var next = m._date(w,365)
	assert(t.clock.period_label(first) == '200X 第1年 04-01')
	assert(t.clock.period_label(next) == '200X 第2年 04-01')
	assert(t.clock.period_label(first.left(7)) != t.clock.period_label(next.left(7)))
	var cash = wallet.cash
	var k = Vector3i(14,0,12)
	assert(m.install(w,k))
	assert(not m.install(w,k+Vector3i.RIGHT) and not w.available(k+Vector3i.LEFT))
	var shop = m._shops(w)[k]
	m._shift(w,k,0)
	w.flora.award(w,'苹果',2,2)
	w.flora.award(w,'苹果',1,1)
	w.give('苹果',2)
	m._put(w,null,'苹果',4)
	assert(w.flora.grades(w,'苹果')==[1,0,0])
	m._pull(w,null,'苹果')
	assert(w.flora.grades(w,'苹果')==[2,1,2])
	m._put(w,null,'苹果',5)
	assert(wallet.cash==cash and not w.count('苹果'))
	var date = m._date(w,w.days)
	w.advance((w.days+1)*1440-w.minutes)
	cash += 2*45+56+2*68
	assert(wallet.cash==cash and shop.shelf['蜂蜜'][0]==3)
	m.day(w)
	assert(wallet.cash==cash)
	var ledger = m._state(w).ledger
	assert(ledger[date].income==282 and ledger[date.left(7)].income==282)
	m._sign(w,'牛奶')
	w.give('牛奶',4)
	m._supply(w,'牛奶')
	assert(m._state(w).orders['牛奶'].done==4 and not w.count('牛奶'))
	cash += 360
	m._hire(w,k)
	m._shift(w,k,1)
	m._mark(w,k,'蜂蜜',160)
	w.advance(8*60)
	cash -= m.WAGE
	assert(wallet.cash==cash and shop.shelf['蜂蜜'][0]==3)
	m._mark(w,k,'蜂蜜',100)
	assert(t.journal.save(t,'trade'))
	var snapshot = t.journal.load_slot('trade')
	m._pull(w,k,'蜂蜜')
	t.journal.restore(t,snapshot)
	assert(not w.count('蜂蜜') and m._shops(w)[k].shelf['蜂蜜'][0]==3)
	w.advance(4*60)
	cash += 285
	assert(wallet.cash==cash and m._shops(w)[k].shelf.is_empty())
	w.give('牛奶',6)
	m._supply(w,'牛奶')
	cash += 450+200
	assert(wallet.cash==cash and w.count('牛奶')==1 and not m._state(w).orders)
	m._remove(w,k)
	assert(w.available(k))
	for id in m.STAND: w.give(id,m.STAND[id])
	m._build(w,k)
	assert(m.occupied(w,k) and m._shops(w)[k].shelf.is_empty())
	t.visit_street()
	var shops = t.world.shops
	var home = shops.homes[shops.ORDER.find(3)]
	t.player = home.lot_origin+Vector2(2.5,6.5)
	var before = w.count('铁矿')
	m._trade(w,3,'铁矿',true,5)
	assert(w.count('铁矿')==before+5 and wallet.cash==cash-750)
	w.flora.award(w,'铁矿',2,2)
	m._trade(w,3,'铁矿',false,5)
	assert(w.count('铁矿')==before+2 and wallet.cash==cash-750+420)
	m._trade(w,3,'铁矿',false,50)
	assert(w.count('铁矿')==before+2 and wallet.cash==cash-750+420)
	t.return_mountain()
	t.journal.restore(t,saved)
