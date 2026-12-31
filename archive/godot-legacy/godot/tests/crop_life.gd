extends RefCounted

func _ground(w,tree=false) -> Vector3i:
	for x in range(14,67):
		for z in range(6,60):
			var k = Vector3i(x,0,z)
			if not w.available(k) or w.water.paddy(k) or k==w.key(w.player): continue
			if tree:
				if w.flora._room(w,k,2): return k
			elif w.available(k+Vector3i.RIGHT) and w.available(k+Vector3i.LEFT): return k
	assert(false,'找不到试验空地')
	return Vector3i.ZERO

func _fields(w):
	var f = w.flora
	var k = _ground(w)
	w.give('胡萝卜种子'); w.give('大豆种子')
	f._hoe(w,k); f._sow(w,k,'胡萝卜'); f._feed(w,k); f._water(w,k)
	var bed = f._plot(k)
	f.day(w)
	assert(bed.age==2 and f.flowers(k))
	w.beasts.data.pollen[k] = w.days+1
	f._weed(w,k); f.day(w)
	assert(bed.poll and f._quality(bed)==2)
	f._harvest(w,k,true)
	assert(f.grade(w,'胡萝卜种子')==1 and f.grade(w,'胡萝卜')==2)
	var top = w.count('胡萝卜')
	f.award(w,'胡萝卜',2,1); w.give('胡萝卜')
	assert(f.grades(w,'胡萝卜',top+1)==[0,1,top])
	assert(not w.take('胡萝卜',top+4) and f.grade(w,'胡萝卜')==2)
	assert(w.take('胡萝卜',top+1) and f.grades(w,'胡萝卜')==[1,1,0])
	assert(w.take('胡萝卜') and f.grade(w,'胡萝卜')==0)
	f._sow(w,k,'胡萝卜')
	assert(bed.line==1 and bed.soil==2)
	f._feed(w,k); f._water(w,k)
	for i in 2:
		f._weed(w,k); f.day(w)
	f._harvest(w,k,true)
	assert(f.grade(w,'胡萝卜种子')==2)
	f._sow(w,k,'大豆')
	assert(bed.soil==4)
	for i in 5:
		f._weed(w,k); f._water(w,k); f.day(w)
	f._harvest(w,k)
	assert(not bed.id and bed.soil==4)
	f.day(w); f.day(w)
	assert(f._rotation(bed,'大豆')==0)

func _orchard(w):
	var f = w.flora
	var k = _ground(w,true)
	w.give('苹果树种子'); w.give('剪毛剪'); w.give('渔网')
	f._plant(w,k,'苹果树种子')
	for i in 10: f.day(w)
	f._prune(w,k)
	assert(w.town.session.motion=='shears')
	f._net(w,k)
	w.beasts.data.pollen[k] = w.days+1
	f.day(w)
	assert(f.data.cells[k].poll and not w.count('渔网'))
	var dest = _ground(w,true)
	f._lift(w,k); f._replant(w,dest)
	assert(w.available(k) and f.data.cells[dest].age==11 and f.data.cells[dest].net)
	w.current_season='夏'
	f.day(w); f._gather(w,dest)
	assert(f.grade(w,'苹果')==2 and not f.data.cells[dest].pruned)
	f._net(w,dest)
	assert(w.count('渔网')==1)
	w.give('绳子'); w.give('梅树种子')
	f._graft(w,dest,'梅树')
	assert(f.data.cells[dest].id=='梅树' and not f.data.cells[dest].stock)
	w.current_season='春'

func _rice_and_fish(w):
	var f = w.flora
	var water = w.water
	var well = _ground(w)
	var pond = well+Vector3i.LEFT
	var field = well+Vector3i.RIGHT
	w.town.player = w.pos(field)
	w.give('水井'); water._place(w,well,'水井')
	w.town.player = w.pos(well)
	water.data.levels[pond]=w.height(well)
	water._place(w,pond,'池塘'); water._place(w,field,'水田')
	assert(water.pond(pond) and water.wet(field))
	w.give('水稻种子',2)
	w.forge.craft(w,w.forge.sources['稻秧'][0])
	f._hoe(w,field); f._sow(w,field,'水稻'); f._feed(w,field)
	var rice = f._plot(field)
	rice.pest=true
	for i in 3: f.day(w)
	assert(rice.symbiosis and rice.age==6 and not rice.pest)
	f._harvest(w,field)
	assert(not w.count('稻束'))
	water._toggle(w,field); f._harvest(w,field)
	assert(f.grade(w,'稻束')==2 and w.count('稻草')>=2)
	w.give('活鱼桶·鲫鱼',2); w.give('鱼饵',4); w.give('杂草',3)
	for i in 2: water._release(w,pond,'鲫鱼')
	assert(w.town.session.motion=='pour')
	water._feed(w,pond); water._feed(w,pond)
	assert(w.count('鱼饵')==3)
	water.day(w)
	assert(water._size(pond)==3 and water._adults(pond,'鲫鱼')==2 and water._quality(pond)==2)
	water._care(w,pond,'换水'); water._care(w,pond,'植草'); water._care(w,pond,'备饵')
	water.day(w)
	assert(water._quality(pond)==3 and water._adults(pond,'鲫鱼')==3 and water._farm(pond).reserve==2)
	water._cast(w,pond,'渔网')
	assert(water._size(pond)==1 and f.grades(w,'鱼')==[0,0,3])
	water._bucket(w,pond,'鲫鱼')
	assert(water._size(pond)==1 and not w.count('活鱼桶·鲫鱼'))

func run(w):
	w.give('木锄'); w.give('石铲'); w.give('肥料',3); w.give('清水',12)
	w.climate_day = w.days
	w.current_season='春'; w.current_weather='晴'
	_fields(w)
	_orchard(w)
	_rice_and_fish(w)
