extends RefCounted

func _choose(t,label: String):
	var menu = t.commands
	for i in menu.entries.size():
		if label in menu.entries[i]:
			menu.select(i-menu.index)
			t.key(KEY_ENTER)
			return
	assert(false,label)

# A furnished two-storey prefab exercises the metre-grid workshop and storage APIs.
func _prefab(w,a) -> Array:
	var rows = []
	var base = -INF
	for z in 5:
		for x in 5: base = maxf(base,w.build._limits(w,a+Vector3i(x,0,z)).y+.15)
	for level in 2:
		var origin = a+w.build.UP*level
		for z in 5:
			for x in 5: rows.append([origin+Vector3i(x,0,z),'木地板',0,base if not level else null])
		for z in 5:
			for x in 5:
				var k = origin+Vector3i(x,0,z)
				if x in [0,4] or z in [0,4]:
					var wall = '木墙'
					if x==2 and z==4 and not level: wall = '拉门'
					elif x==2 and z==0 or x==4 and z==2: wall = '障子窗'
					rows.append([k,wall,0 if z==4 else (2 if z==0 else (1 if x==4 else 3)),null])
				elif not level and x==1 and z==1: rows.append([k,'室内梯',0,null])
		if level:
			for z in 5:
				for x in 5: rows.append([origin+Vector3i(x,0,z),'瓦屋顶',0 if z>=2 else 2,null])
	return rows

func run(w):
	var b = w.build
	var e = b.editor
	var a = Vector3i(-19,0,6)
	var end = Vector3i(-15,0,10)
	var ladder = a+Vector3i(1,0,1)
	var center = a+Vector3i(2,0,2)
	var top = center+b.UP
	w.town.player = b.ENTRY
	w.town.heading = Vector2.UP
	var rows = _prefab(w,a)
	assert(rows and not w.has(e.cost(rows)))
	w.give('木棍')
	w.give('碎石',2)
	w.forge.craft(w,w.forge.sources['建造锤'][0])
	assert(w.count('建造锤')==1 and not w.count('碎石'))
	var before = w.items.duplicate()
	w.ui.equip(w,b.HAMMER)
	assert(w.town.cabin==b.lot(w) and w.town.cabin.editing)
	w.town.build(KEY_B)
	assert(not w.town.cabin.editing and w.items==before and not b.data.plans)
	w.ui.equip(w,'')
	w.town.key(KEY_B)
	_choose(w.town,'场地中央标出山间小社')
	while w.town.commands.visible: w.town.key(KEY_ESCAPE)
	assert(b.data.plans[b.DEMO].name=='山间小社' and not w.available(b.DEMO))
	b._cancel(w,b.DEMO)
	var marked = b.DEMO+Vector3i.RIGHT
	b._plan(w,marked,false,1)
	assert(b.data.plans[marked].turn==1 and b.data.reserved[marked+Vector3i.LEFT*2]==marked)
	assert(w.items==before and not b.has_at(marked,'拉门'))
	b._cancel(w,marked)
	e.apply(w,rows)
	assert(w.items==before and not b.occupied(w,a))
	b.home_kit(w)
	var boards = w.count('木地板')
	b.home_kit(w)
	assert(w.count('木地板')==boards)
	e.apply(w,rows)
	assert(b.has_at(ladder,'室内梯') and b.has_at(top,'瓦屋顶'))
	assert(b.housing.room(w,center).closed and b.housing.room(w,top).closed)
	assert(w.count('木地板')==boards-50)
	w.town.key(KEY_B)
	_choose(w.town,'撤销')
	assert(w.count('木地板')==boards and w.available(a) and not b.has_at(top,'瓦屋顶'))
	_choose(w.town,'重做')
	while w.town.commands.visible: w.town.key(KEY_ESCAPE)
	assert(b.has_at(top,'瓦屋顶') and b.has_at(center,'木地板'))
	b.remove(w,center,'木地板')
	assert(b.has_at(center,'木地板'))
	var north = a+Vector3i(2,0,0)
	b.remove(w,north,'障子窗')
	assert(not b.housing.room(w,center).closed)
	e.history(w)
	assert(b.housing.room(w,center).closed)
	var cook = center+Vector3i.FORWARD
	w.town.player = w.pos(center)
	b.place(w,cook,'电饭锅')
	var rice = w.count('米饭')
	for recipe in w.forge.recipes:
		if recipe[0]=='米饭' and recipe[3]=='电饭锅':
			w.forge.craft(w,recipe,cook)
			break
	w.advance(15)
	assert(w.count('米饭')>rice)
	w.town.player = b.ENTRY
	b.place(w,center,'双门冰箱')
	w.flora.award(w,'苹果',2,2)
	b._transfer(w,center,'苹果',2)
	assert(b.box_grades(center,'苹果')==[0,0,2])
	e.apply(w,e.selection(w,a,end,true),true)
	assert(b.has_at(top,'瓦屋顶') and b.has_at(center,'双门冰箱') and w.count('木地板')==boards-50)
	b._transfer(w,center,'苹果',-1)
	assert(w.flora.grade(w,'苹果')==2 and b.box_grades(center,'苹果')==[0,0,1])
	w.town.player = w.pos(ladder)
	b.housing.climb(w,ladder)
	assert(b.upstairs(w) and not b.blocks(w,w.pos(ladder)))
	assert(b.blocks(w,w.pos(ladder)+Vector2.LEFT*.91))
	assert(is_equal_approx(b.ground(w.pos(ladder),false),b.data.heights[ladder]+b.Housing.RISE))
	b.remove(w,ladder,'室内梯')
	assert(b.has_at(ladder,'室内梯'))
	b.place(w,top,'被褥')
	assert(b.has_at(center,'双门冰箱') and b.has_at(top,'被褥'))
	w.town.player = w.pos(center)
	assert(b.sheltered(w) and '卧室' in b.housing.room(w,top).name)
	w.town.sleep_night()
	assert(w.energy==100 and w.effects['勤作']>w.minutes)
	var bath = top+Vector3i.RIGHT
	b.place(w,bath,'桧木浴桶')
	w.energy = 20
	var water = w.count('清水')
	b.housing.rest(w,bath,'桧木浴桶')
	assert(w.energy>50 and w.count('清水')==water-2 and w.effects['保暖']>w.minutes)
	b.place(w,top+Vector3i.LEFT,'显像管电视')
	b._action(w,top+Vector3i.LEFT,'显像管电视').call()
	assert(w.town.commands.visible)
	w.town.commands.dismiss()
	e.save_print(w,a,end)
	var save = w.snapshot().duplicate(true)
	b.leave_upper(w)
	w.restore(save)
	assert(b.upstairs(w) and b.has_at(bath,'桧木浴桶') and b.box_grades(center,'苹果')==[0,0,1])
	var rotated = e.stamp(b.data.prints.back(),a,1,true)
	assert(rotated.any(func(c): return c[0]==a+Vector3i(4,0,2) and c[1]=='拉门' and c[2]==1))
	var art = b.Art.new()
	b.draw(w,art,w.chunk(center))
	art.finish()
	art.free()
	assert(b.housing.room(w,top).closed)
	w.town.player = w.pos(ladder)
	b.housing.climb(w,ladder+b.UP)
	assert(not b.upstairs(w))
	w.town.player = b.ENTRY
	b._transfer(w,center,'苹果',-1)
	e.apply(w,e.selection(w,a,end,true),true)
	assert(w.available(a) and w.available(center) and w.count('木地板')==boards)
	var path = []
	for x in 4: path.append([a+Vector3i.RIGHT*x,'石板路',0,null])
	e.apply(w,path)
	assert(b.has_at(a+Vector3i.RIGHT*2,'石板路'))
	e.history(w)
	assert(w.available(a+Vector3i.RIGHT*2))
	e.apply(w,rotated)
	assert(b.has_at(a+Vector3i(4,0,2),'拉门') and b.data.boxes[center].is_empty())
