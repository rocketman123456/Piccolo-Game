extends RefCounted

func _yard(w):
	for z in range(6,12):
		for x in range(13,31):
			var k = Vector3i(x,0,z)
			w.town.player = w.pos(k)+Vector2.DOWN
			if w.build._check(w,k,'锯木台') or w.build.stores(k): continue
			if w.build._check(w,k+Vector3i.LEFT,'木箱') or w.build._check(w,k+Vector3i.RIGHT,'木箱'): continue
			return k
	assert(false,'寻找工房测试空地失败')

func run(w):
	var f = w.forge
	var d = f.depot
	var b = w.build
	var k = _yard(w)
	w.town.precinct.pos = w.town.player
	var src = k+Vector3i.LEFT
	var out = k+Vector3i.RIGHT
	w.give('锯木台')
	w.give('木箱',2)
	b.place(w,k,'锯木台')
	b.place(w,src,'木箱')
	b.place(w,out,'木箱')
	w.give('原木',4)
	var hand = f.sources['木板'][0]
	var saw = f.sources['木板'][1]
	var before = w.count('木板')
	f.craft(w,hand,null,'',3)
	assert(w.count('木板')==before+12)
	d.route(w,k,'input',src)
	d.route(w,k,'output',out)
	b.box_give(src,'原木',2)
	f.craft(w,saw,k,'',3)
	assert(not f.busy(k) and b.store_map(src)[src]['原木']==2)
	f.craft(w,saw,k,'',2)
	assert(f.data[k].size()==2 and not b.store_map(src)[src])
	w.advance(10)
	var dest = b.store_map(out)[out]
	assert(dest['木板']==12 and dest['木屑']==4)
	b.box_give(src,'原木',6)
	f.automate(w,k,saw,24)
	var horse
	for animal in w.beasts.data.herd.values():
		if animal.kind=='马':
			horse = animal
			break
	w.give('驮袋')
	w.give('石斧',1,2)
	w.give('石斧',1,1)
	w.give('石斧')
	w.instances['石斧'][0].durability = 0
	w.instances['石斧'][1].durability = 23
	w.ui.equip(w,'石斧',1)
	d.move(w,null,src,'石斧',1)
	assert(b.box_grades(src,'石斧')==[0,1,0] and w.flora.grades(w,'石斧')==[1,0,1])
	d.move(w,src,out,'石斧',1)
	d.bulk(w,null,out,'工具',true)
	assert(not w.count('石斧') and not w.held and b.box_grades(out,'石斧')==[1,1,1])
	d.move(w,out,null,'石斧',1,1)
	assert(w.uses('石斧')==0)
	w.beasts._load_bag(w,horse,'石斧')
	assert(w.town.journal.save(w.town,'automation'))
	w.town.journal.restore(w.town,w.town.journal.load_slot('automation'))
	horse = w.beasts.data.herd[horse.id]
	w.beasts._unload(w,horse,'石斧',0)
	assert(w.count('石斧')==1 and w.uses('石斧')==0 and w.flora.grade(w,'石斧')==2)
	d.bulk(w,out,null,'工具')
	assert(w.count('石斧')==3 and w.uses('石斧',1)==23 and w.uses('石斧',2)==60)
	assert(w.flora.grades(w,'石斧')==[1,1,1])
	w.give('碎石')
	f.repair(w,'石斧',0)
	assert(w.uses('石斧',0)==60 and w.uses('石斧',1)==23)
	dest = b.store_map(out)[out]
	w.advance(30)
	assert(dest['木板']==24 and not f.busy(k))
	d.move(w,out,null,'木板',6)
	f.update(w)
	assert(f.busy(k))
	w.advance(5)
	assert(dest['木板']==24)
	f.automate(w,k,saw)
	w.advance(30)
	assert(not f.busy(k) and dest['木板']==42 and dest['木屑']==16)
	d.stop(w,k)
	w.flora.award(w,'水稻种子',2,2)
	w.give('清水')
	f.craft(w,f.sources['稻秧'][0])
	assert(w.flora.grades(w,'稻秧')[2]==3)
	d.bulk(w,null,src,'种苗')
	d.move(w,src,out,'稻秧',2)
	assert(b.box_grades(out,'稻秧')[2]==2 and b.box_grades(src,'稻秧')[2]==1)
	d._assign(w,out,'种苗')
	d.move(w,null,src,'石斧',1,0)
	d.organize(w)
	assert(not w.count('石斧') and b.storage_at(src).instances()['石斧'][1].durability==23)
	d.bulk(w,src,null,'工具')
	assert(b.box_grades(out,'稻秧')[2]==3)
	d.bulk(w,out,null,'种苗')
	assert(w.flora.grades(w,'稻秧')[2]==3)
	b.remove(w,k,'锯木台')
	w.give('晒架')
	b.place(w,k,'晒架')
	d.route(w,k,'input',src)
	d.route(w,k,'output',out)
	b.box_give(src,'稻束',2,1)
	var dry = f.sources['水稻'][0]
	f.craft(w,dry,k,'',2)
	w.advance(2*dry[4])
	assert(b.box_grades(out,'水稻')==[0,6,0])
	d.move(w,out,src,'水稻',6)
	var grain = f.sources['稻谷'][0]
	f.craft(w,grain,k,'',3)
	w.advance(3*grain[4])
	assert(b.box_grades(out,'稻谷')==[0,6,0])
	d.move(w,out,src,'稻谷',6)
	b.remove(w,k,'晒架')
	w.give('磨坊')
	b.place(w,k,'磨坊')
	d.route(w,k,'input',src)
	d.route(w,k,'output',out)
	var rice = f.sources['稻米'][0]
	f.craft(w,rice,k,'',6)
	w.advance(6*rice[4])
	assert(b.box_grades(out,'稻米')==[0,12,0])
