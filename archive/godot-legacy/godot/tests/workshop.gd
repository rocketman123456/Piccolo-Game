extends RefCounted

func _put(w,k,id):
	w.give(id)
	w.build.place(w,k,id)
	assert(w.build.has_at(k,id),id)

func _store(w,k,id,n):
	w.give(id,n)
	w.build._transfer(w,k,id,n)
	assert(w.build.data.boxes[k][id]==n)

func _workshop(w):
	var t = w.town
	var f = w.forge
	var b = w.build
	var left = preload('res://tests/wild_water.gd').new()._bank(w)
	var d = Vector3i.RIGHT
	var supply = left+d
	var kiln = left+d*2
	var pickup = left+d*3
	var saw = left+d*4
	var wheel = left+d*5
	var gate = left+d*6
	var well = left+d*7
	t.player = w.pos(kiln)+Vector2.DOWN
	_put(w,left,'木箱')
	_put(w,supply,'箪笥')
	_put(w,kiln,'炭窑')
	_put(w,pickup,'木箱')
	_put(w,saw,'锯木台')
	for k in [wheel,gate,well]:
		var id = '水车' if k==wheel else ('水闸' if k==gate else '水井')
		w.water.data.levels[k] = w.height(wheel)
		w.give(id)
		w.water._place(w,k,id)
	assert(w.water.running(wheel))
	_store(w,supply,'原木',1)
	var burn = f.sources['木炭'][0]
	f.craft(w,burn,kiln,'原木')
	assert(not f.busy(kiln) and b.data.boxes[supply]['原木']==1)
	_store(w,pickup,'树枝',1)
	f.craft(w,burn,kiln,'树枝')
	assert(not f.busy(kiln) and b.data.boxes[pickup]['树枝']==1 and b.data.boxes[supply]['原木']==1)
	w.give('树枝')
	w.held = '树枝'
	f._detail(w,burn,kiln)
	assert('制作　·　燃料 树枝 ×2' in t.commands.entries)
	t.commands.key(KEY_ENTER)
	while t.commands.visible: t.commands.key(KEY_ESCAPE)
	assert(not w.held and not b.data.boxes[pickup] and not b.data.boxes[supply])
	w.advance(burn[4])
	assert(b.data.boxes[supply]['木炭']==4 and not w.count('木炭'))
	_store(w,left,'原木',1)
	# 同一平面坐标在里界有箱子，也不能给表界设备供料。
	var shadow = pickup+Vector3i.UP
	b._install(w,shadow,'木箱',0,w.height(shadow))
	_store(w,shadow,'原木',1)
	var cut = f.sources['木板'][1]
	f.craft(w,cut,saw)
	assert(not f.busy(saw) and b.data.boxes[left]['原木']==1 and b.data.boxes[shadow]['原木']==1)
	_store(w,supply,'原木',2)
	f.craft(w,f.sources['木板'][0])
	assert(not w.count('木板') and b.data.boxes[supply]['原木']==2)
	t.minutes = (w.days+1)*1440.-2
	for i in 2: f.craft(w,cut,saw)
	assert(not b.data.boxes[supply].has('原木') and f.data[saw].back().end==w.minutes+5)
	w.advance(1)
	w.water._toggle(w,gate)
	assert(not w.water.running(wheel) and f.data[saw][0].end==w.minutes+3 and f.data[saw][1].end==w.minutes+8)
	w.advance(1)
	w.water._toggle(w,gate)
	assert(f.data[saw][0].end==w.minutes+1 and f.data[saw][1].end==w.minutes+3.5)
	var saved = w.snapshot().duplicate(true)
	w.restore(saved)
	t.visit_street()
	assert(t.mystery)
	t.advance(1)
	assert(b.data.boxes[pickup]['木板']==6 and f.busy(saw) and w.known.has('木屑'))
	t.advance(2.25)
	assert(f.busy(saw) and b.data.boxes[pickup]['木板']==6)
	t.advance(.25)
	assert(not f.busy(saw) and b.data.boxes[pickup]['木板']==12 and b.data.boxes[pickup]['木屑']==4)
	assert(not w.count('木板') and not w.count('木屑'))
	t.return_mountain()
	t.player = w.pos(saw)+Vector2.DOWN
	for id in ['木板','木屑']: b._transfer(w,pickup,id,-b.data.boxes[pickup][id])
	# 旧作业不应被附近的新箱子截走，也不受后续通断水影响。
	f.data[saw] = [{end=w.minutes+2.,product='木板',station='锯木台',goods={'木板':6,'木屑':2}}]
	w.give('原木')
	f.craft(w,cut,saw)
	w.water._toggle(w,gate)
	assert(f.data[saw][0].end==w.minutes+2 and f.data[saw][1].end==w.minutes+7)
	w.advance(2)
	assert(w.count('木板')==18 and not b.data.boxes[pickup])
	b.remove(w,pickup)
	w.advance(5)
	assert(w.count('木板')==24 and w.count('木屑')==8 and not f.busy(saw))

func _home(w):
	var t = w.town
	var b = w.build
	var k = preload('res://tests/wild_build.gd').new()._clearing(w)
	t.player = w.pos(k)+Vector2.DOWN
	t.heading = Vector2.UP
	b._plan(w,k,false)
	var cost = b.data.plans[k].cost
	for id in cost: w.give(id,cost[id])
	b._supply(w,k)
	var bed = k+Vector3i.FORWARD
	assert(not b.sheltered(w))
	_put(w,bed,'被褥')
	assert(not b.sheltered(w))
	b._toggle(w,k,'拉门')
	t.player = w.pos(k)
	assert(b.sheltered(w))
	t.precinct.other = true
	assert(not b.sheltered(w))
	t.precinct.other = false
	b.remove(w,bed,'瓦屋顶')
	assert(not b.sheltered(w))
	b.place(w,bed,'瓦屋顶')
	b.interact(w)
	assert('安睡' in t.commands.heading.text)
	t.commands.key(KEY_ENTER)
	assert(w.hour==6 and w.active('保暖') and w.active('勤作'))
	w.advance(360)
	assert(not w.active('保暖') and not w.active('勤作'))

func run(w):
	var t = w.town
	t.journal.restore(t,t.first_day.duplicate(true))
	_workshop(w)
	t.journal.restore(t,t.first_day.duplicate(true))
	_home(w)
	print('Wild workshop logistics, hydraulic queues, street deliveries and sheltered sleep OK')
