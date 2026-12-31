extends RefCounted

func run(w):
	var ranch = w.beasts
	var occupied = {}
	for side in 2:
		var counts = {}
		for a in ranch.data.herd.values():
			if a.side!=side or not a.kind in ranch.HOMES: continue
			var k = Vector3i(a.p.x,side,a.p.y)
			assert(k not in occupied and w.available(k) and w.walkable(a.p,bool(side)))
			occupied[k] = true
			counts[a.kind] = counts.get(a.kind,0)+1
		for kind in ranch.HOMES: assert(counts.get(kind,0)==2,kind)
	var flock = []
	var horse
	var dog
	for a in ranch.data.herd.values():
		if a.side!=0: continue
		match a.kind:
			'鸡': flock.append(a)
			'马': horse = a
			'狗': dog = a
	var hen = flock[0]
	var partner = flock[1]
	w.give('小麦种子',6)
	w.held = '小麦种子'
	assert(ranch._lure(w,hen) and not ranch._lure(w,horse))
	for bird in flock:
		for i in 3: ranch._feed(w,bird,'小麦种子')
	assert(hen.owned and partner.owned and not w.count('小麦种子'))
	var trust = hen.trust
	ranch._feed(w,hen,'小麦种子')
	assert(hen.trust==trust)
	partner.p = hen.p+Vector2.RIGHT
	w.give('饲料',2)
	ranch._breed(w,hen)
	assert(hen.due>w.days and not w.count('饲料'))
	var due = hen.due
	ranch._breed(w,partner)
	assert(partner.due==-1)
	w.town.minutes = due*1440.
	ranch.day(w)
	var kid = ranch.data.herd[ranch.data.serial]
	assert(kid.age==0 and kid.mother==hen.id and kid.owned)
	assert(kid.gene in [hen.gene,partner.gene] and kid.pace in [hen.pace,partner.pace])
	assert(kid.stock.is_empty() and hen.stock.has('粪肥'))
	ranch._milk_or_shear(w,hen,'粪肥')
	assert(w.count('粪肥')==1 and not hen.stock.has('粪肥'))
	w.give('牵引绳')
	ranch._command(w,hen,'牵引')
	assert(hen.lead and w.count('牵引绳')==0)
	ranch._command(w,hen,'等待')
	assert(not hen.lead and w.count('牵引绳')==1)
	w.give('苹果',3)
	for i in 3: ranch._feed(w,horse,'苹果')
	ranch._ride(w,horse)
	assert(not ranch.riding(w))
	w.give('驮袋')
	w.give('石斧')
	assert(w.use_tool('斧'))
	ranch._load_bag(w,horse,'石斧')
	assert(not w.count('石斧') and horse.cargo['石斧']==1)
	ranch._unload(w,horse,'石斧')
	assert(w.count('石斧')==1 and not horse.cargo and w.uses('石斧')==59)
	ranch._rename(w,horse)
	var dialog = w.town.get_child(-1)
	assert(w.naming and dialog is ConfirmationDialog)
	var now = w.minutes
	w.town.key(KEY_I)
	w.town.step(1.)
	assert(w.minutes==now and not w.town.commands.visible)
	for field in dialog.get_children():
		if field is LineEdit: field.text = ' 松风 '
	dialog.confirmed.emit()
	dialog.hide()
	assert(not w.naming and horse.name=='松风')
	w.give('马鞍')
	ranch._ride(w,horse)
	assert(ranch.riding(w))
	ranch._off()
	assert(not ranch.riding(w))
	w.give('鱼',3)
	for i in 3: ranch._feed(w,dog,'鱼')
	assert(ranch.protected_crop(ranch._key(dog)))
	var k = w.key(w.player)
	var bug = ranch._insect('蚯蚓',k)
	w.give('捕虫网')
	ranch._catch(w,bug)
	ranch._catch(w,bug)
	assert(w.count('蚯蚓')==1 and ranch.data.album['蚯蚓']==1)
	assert(w.town.session.motion=='bug_net')
	w.give('昆虫箱')
	ranch._store_bug(w,'蚯蚓',1)
	assert(w.count('蚯蚓')==0 and ranch.data.box['蚯蚓']==1)
	ranch._store_bug(w,'蚯蚓',-1)
	assert(w.count('蚯蚓')==1 and ranch.data.box['蚯蚓']==0)
	var hive_key = null
	for p in ranch.data.hives:
		if p.y==0:
			hive_key = p
			break
	assert(hive_key!=null)
	var hive = ranch.data.hives[hive_key]
	var flower = w.flora.habitat(hive_key,'花',60.)
	assert(flower!=null)
	hive.last = -1
	hive.flights = 0
	var previous = hive.honey
	for i in 4: ranch._deposit(w,hive_key,hive,flower)
	assert(hive.honey==previous+1)
	ranch._honey(w,hive_key)
	ranch._honey(w,hive_key)
	assert(w.count('蜂蜜')==previous+1 and hive.honey==0)
