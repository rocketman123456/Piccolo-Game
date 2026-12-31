extends RefCounted

func _next(w):
	w.town.minutes += 1440
	w.village.day(w)

func run(w):
	var v = w.village
	var s = v._state(w)
	var wallet = w.town.story.errands
	var year = v._date(w).year
	for id in w.trials.KITS['营造会所']:
		w.give(id,w.trials.KITS['营造会所'][id])
	w.give('小麦',3)
	var start = wallet.cash
	v._serve(w,'梢')
	v._serve(w,'梢')
	assert(wallet.cash==start+60 and s.people['梢'].bond==1)
	v._serve(w,'澄江')
	var corn = w.count('小麦')
	v._invite(w,'晴人')
	assert(not s.moving and w.count('小麦')==corn)
	var lot = v.SITES[v.HALL].at
	var stock = w.count('木板')
	var pos = w.town.player
	w.town.player = w.pos(lot)
	v._start(w,v.HALL,false)
	assert(not s.projects and stock==w.count('木板'))
	w.town.player = pos
	for id in v.SITES: v._start(w,id,false)
	assert(v.occupied(w,lot) and v.blocks(w,w.pos(lot)) and not v.occupied(w,lot+Vector3i.UP))
	assert(not v._open(s,v.HALL) and w.count('木板')==stock-36)
	v._hold(w)
	assert(not s.years[year].fairs)
	_next(w)
	for id in v.SITES:
		w.town.player = w.pos(v.SITES[id].at)+Vector2.DOWN
		w.tick(0)
		assert(id in v.prompt(w) and v.interact(w) and w.town.commands.visible)
		w.town.commands.dismiss()
	w.town.player = pos
	v._invite(w,'晴人'); v._invite(w,'琴')
	v._lease(w,'晴人')
	assert(not s.stores and s.moving.size()==2)
	v._hold(w)
	var cash = wallet.cash
	var honey = w.count('蜂蜜')
	v._hold(w)
	assert(s.years[year].fairs.has('春') and honey==w.count('蜂蜜') and cash==wallet.cash)
	for i in 5: v._meal(w)
	_next(w)
	assert(s.people.size()==4 and s.guests==3 and s.meals==2 and s.visitors>=6)
	assert(wallet.cash==cash+540)
	v.day(w)
	assert(wallet.cash==cash+540 and s.meals==2)
	v._lease(w,'晴人')
	v._trade(w,'晴人',false)
	var seeds = w.count('水稻种子')
	v._trade(w,'晴人',true); v._trade(w,'晴人',true)
	assert(w.count('水稻种子')==seeds+1 and wallet.cash==cash+540-65)
	var mood = s.people['晴人'].mood
	for who in ['梢','澄江','琴']: v._serve(w,who)
	assert(s.people['晴人'].mood==mood+1)
	cash = wallet.cash
	_next(w)
	assert(s.guests==2 and not s.meals and wallet.cash==cash+360+70)
	v._award(w); v._award(w)
	assert(s.stars==1 and wallet.cash==cash+360+70+500)
	w.town.precinct.other = true
	w.give('灵石')
	v._make(w)
	assert(w.active('护佑') and s.charms==2)
	w.town.precinct.other = false
	var rice = w.count('灵稻种子')
	cash = wallet.cash
	v._make(w); v._make(w)
	assert(wallet.cash==cash+490 and s.charms==1 and w.count('灵稻种子')==rice+1)
	assert(w.town.journal.save(w.town,'village'))
	w.town.journal.restore(w.town,w.town.journal.load_slot('village'))
	s = v._state(w)
	w.town.minutes += 365*1440
	v.day(w)
	v._hold(w)
	assert(s.years[year+1].fairs.has('春') and not s.years[year+1].award)
	assert(s.years[year].guests==5 and s.years[year].award and s.people.size()==4)
