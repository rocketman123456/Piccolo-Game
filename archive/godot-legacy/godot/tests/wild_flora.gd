extends RefCounted

func run(w):
	var f=w.flora
	var start=Vector3i(0,0,0)
	for k in f.data.drops.keys():
		if k.y==0 and k.x>=5 and k.x<=11 and k.z>=10 and k.z<=16:
			f._collect(w,k)
			start=k
	assert(w.count('树枝')>=3 and w.count('原木')>=2 and w.count('苹果')>0)
	assert(w.available(start))
	w.give('木锄'); w.give('清水',5); w.give('粪肥')
	f._hoe(w,start)
	var field=f.data.cells[start]
	w.give('葡萄种子')
	f._sow(w,start,'葡萄')
	assert(field.id=='' and w.count('葡萄种子')==1)
	f._sow(w,start,'胡萝卜')
	var before=w.count('胡萝卜种子')
	f._sow(w,start,'胡萝卜')
	assert(field.id=='胡萝卜' and w.count('胡萝卜种子')==before)
	f._feed(w,start); f._water(w,start)
	f.day(w)
	assert(field.age==2)
	f._harvest(w,start)
	assert(w.count('胡萝卜')==0)
	f._weed(w,start); f.day(w); f._harvest(w,start)
	assert(w.count('胡萝卜')>=2 and w.count('胡萝卜种子')>before and field.id=='')
	f._clear(w,start)
	assert(w.available(start))
	var grass=f.habitat(start,'草地',74)
	assert(grass!=null and f.graze(grass))
	assert(f.habitat(grass,'草地',0)==null)
	f.day(w); f.day(w)
	assert(f.habitat(grass,'草地',0)==grass)
	w.give('木镰刀')
	f._cut(w,grass)
	assert(w.town.session.motion=='sickle' and not grass in f.data.cells)
	var oak=null
	for k in f.data.cells:
		if k.y==0 and f.data.cells[k].id=='橡树' and f._room(w,k,2): oak=k; break
	assert(oak!=null)
	w.give('灵斧'); w.give('木铲')
	var logs=w.count('原木')
	f._chop(w,oak)
	assert(f.data.cells[oak].age<0 and w.count('原木')==logs)
	assert(w.town.session.motion=='axe')
	f._collect(w,oak)
	assert(w.count('原木')>logs)
	for age in [-1,2,2,5,5,10]:
		f.day(w)
		assert(f.data.cells[oak].age==age)
		if age==5:
			f._chop(w,oak)
			assert(f.data.cells[oak].health==4 and f.data.cells[oak].age==5)
	f._chop(w,oak)
	f._collect(w,oak)
	f._dig(w,oak)
	var state=w.snapshot().duplicate(true)
	w.restore(state)
	f.reset(w)
	for i in 7: f.day(w)
	assert(oak in f.data.cleared and not f.bury(oak))
	var add={}
	for k in f.data.cells:
		if f.data.cells[k].id!='杉树': continue
		for direction in 4: f._spread(w,k,'杉树',direction,add)
		if add.size()>=12: break
	assert(not add.is_empty())
	for p in add:
		assert(f._room(w,p,2) and not f.Mountain.trail(p.x,p.z,3.2))
		var trees=0
		for cell in f.chunks.get(f._sector(p),{}):
			if cell in f.data.cells and f.data.cells[cell].type=='树': trees+=1
		for q in add:
			if f._sector(q)==f._sector(p): trees+=1
			assert(p==q or p.y!=q.y or p.distance_squared_to(q)>=9)
		assert(trees<=9)
	var candidate=add.keys()[0]
	var sector=f._sector(candidate)
	var count=0
	for cell in f.chunks.get(sector,{}):
		if cell in f.data.cells and f.data.cells[cell].type=='树': count+=1
	assert(f._seed_space(w,candidate,{}))
	for x in 16:
		for z in 16:
			var k=Vector3i(sector.x*16+x,sector.y,sector.z*16+z)
			if k in f.data.cells or k.distance_squared_to(candidate)<16: continue
			f._put(k,f._tree('杉树',-1))
			count+=1
			if count==9: break
		if count==9: break
	assert(count==9 and not f._seed_space(w,candidate,{}) and not f.bury(candidate))
	var beds=[]
	for x in range(14,32):
		for z in range(5,14):
			var k=Vector3i(x,0,z)
			if w.available(k) and w.available(k+Vector3i.RIGHT):
				beds=[k,k+Vector3i.RIGHT]
				break
		if beds: break
	assert(beds)
	w.give('铁锄'); w.instances['铁锄'][0].durability=1
	var size=f.data.cells.size()
	f._batch(w,beds[0],false)
	assert(f.data.cells.size()==size+1 and w.tool('锄')==0)
	w.give('铁锄')
	f._batch(w,beds[0],false)
	for k in beds:
		var plot=f._plot(k)
		plot.id='胡萝卜'
		plot.age=0 if k==beds[0] else f.CROPS[plot.id][1]
	w.give('铁镰刀')
	f._batch(w,beds[0],true)
	assert(f._plot(beds[0]).id=='胡萝卜' and not f._plot(beds[1]).id and w.uses('铁镰刀')==59)
	var rice=f._plot(beds[1])
	rice.id='水稻'; rice.age=f.CROPS['水稻'][1]
	w.water.data.tiles[beds[1]]='水田'
	w.water.data.flow[beds[1]]=true
	w.give('灵镰刀')
	f._batch(w,beds[1]+Vector3i.RIGHT*2,true)
	assert(rice.id=='水稻' and w.uses('灵镰刀')==w.TOOL_USES)
	w.water.data.flow.erase(beds[1])
	f._batch(w,beds[1]+Vector3i.RIGHT*2,true)
	assert(not rice.id and w.count('稻束')==2 and w.uses('灵镰刀')==59)
	w.give('灵木种子',2)
	for x in range(-80,80):
		for z in range(-80,80):
			var k=Vector3i(x,0,z)
			var mirror=k+Vector3i.UP
			if not w.available(k) or not w.available(mirror) or not f._room(w,k,2) or not f._room(w,mirror,2): continue
			var occupied=w.count('灵木种子')==1
			if occupied: f._put(mirror,f._field())
			f._plant(w,k,'灵木种子')
			assert(f.data.cells[k].id=='御神木')
			if occupied:
				assert(f.data.cells[mirror].type=='田')
				return
			assert(f.data.cells[mirror].id=='御神木')
	assert(false,'未找到两处双界空地')
