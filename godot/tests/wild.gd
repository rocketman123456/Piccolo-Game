extends SceneTree

const Journal = preload('res://core/save/journal.gd')
const Wild = preload('res://wild_world.gd')
var t
var w
func _initialize(): run.call_deferred()

func close_menu():
	while t.commands.visible: t.key(KEY_ESCAPE)

func choose(part: String):
	assert(t.commands.visible)
	for i in t.commands.entries.size()+1:
		if t.commands.index<t.commands.entries.size() and part in t.commands.entries[t.commands.index]:
			t.key(KEY_ENTER)
			return
		t.key(KEY_DOWN)
	assert(false,part)

func input_key(code: int):
	var e = InputEventKey.new()
	e.pressed = true
	e.keycode = code
	root.push_input(e,true)
	e.pressed = false
	root.push_input(e,true)

func opening():
	assert(t.precinct.nearby()=='瀑见茶屋' and not w.blocked(t.player) and t.precinct.active and not w.other and not w.items)
	assert(w.blocked(Vector2(24,-2)) and w.water.pond(Vector3i(24,0,-2)))
	assert(t.commands.visible and '春日手帐' in t.commands.heading.text)
	choose('继续游戏')
	t.step(.1)
	assert('体力' in t.hud.mission.text and w.cursor.is_inside_tree() and w.patches.size()==25)
	assert(not w.available(Vector3i(0,0,4)) and not w.available(Vector3i(7,0,-4)))
	assert(w.chunk(Vector3i(-1,0,-17))==Vector2i(-1,-2))
	assert(t.camera.projection==Camera3D.PROJECTION_PERSPECTIVE and w.layer.is_inside_tree())
	var weather = t.climate.rain
	t.toggle_night_rain()
	t.present(0)
	assert(t.shower.visible and t.climate.rain and t.climate.light_minute==1200)
	t.toggle_night_rain()
	t.present(0)
	assert(t.climate.rain==weather)
	assert(w.blocked(Vector2(20.1,1.1)) and w.blocked(Vector2(16.45,-3.8)))
	for site in ['银杏井','松烟里','瀑见茶屋']:
		t.minimap.guide(site,t.precinct.VILLAGES[site])
		t.minimap.advance(300)
		assert(t.precinct.nearby()==site,str(site,t.player,t.minimap.status))
	w.energy = 0
	w.effect('耐力',5)
	w.advance(10)
	assert(is_equal_approx(w.energy,1.35) and not w.active('耐力'))
	input_key(KEY_TAB)
	var now = w.minutes
	t.step(1)
	assert(w.minutes==now and t.commands.heading.text == '鸣坂手帐')
	choose('采集与营造')
	await process_frame
	assert(t.commands.list.get_child(0).is_visible_in_tree() and t.commands.list.get_global_rect().end.y<720)
	for label in ['拾取','树木','动物','水系','制作','建造']:
		choose(label)
		assert(t.commands.visible and t.commands.heading.text != '采集与营造')
		t.key(KEY_ESCAPE)
		assert(t.commands.heading.text == '采集与营造' and label in t.commands.entries[t.commands.index])
	close_menu()
	for key in [KEY_J,KEY_C,KEY_B,KEY_I,KEY_F5]:
		input_key(key)
		assert(t.commands.visible)
		close_menu()
	t.pad.press(JOY_BUTTON_START)
	assert(t.commands.heading.text == '鸣坂手帐')
	t.pad.press(JOY_BUTTON_B)
	var start = t.player
	t.walk(Vector2.DOWN,.25)
	assert(t.player.y>start.y)
	for k in w.flora.data.drops:
		if k.y or not '苹果' in w.flora.data.drops[k]: continue
		t.player = w.pos(k)-Vector2.DOWN
		t.precinct.pos = t.player
		t.heading = Vector2.DOWN
		input_key(KEY_F)
		break
	assert(w.count('苹果')==3)
	t.pad.press(JOY_BUTTON_Y)
	choose('苹果')
	assert(w.held=='苹果')
	assert(not w.pay({'苹果':2,'石砖':9}) and w.count('苹果')==3)
	assert(w.take('苹果',3) and not w.held)
	print('Wild controls, real menus and starter pickups OK')

func handcraft(label: String):
	input_key(KEY_C)
	choose('随身手作')
	choose(label)
	choose('开始制作')
	close_menu()

func starter():
	for x in [4,5]:
		t.minimap.guide('参道东侧',Vector2(x,10))
		t.minimap.advance(20)
		assert(t.player.distance_to(Vector2(x,10))<.9,t.minimap.status)
		t.heading = Vector2.DOWN
		input_key(KEY_F)
	assert(w.count('碎石')==3 and w.count('树枝')==3)
	handcraft('木棍 ×2')
	handcraft('石斧 ×1')
	assert(w.count('石斧')==1 and w.count('碎石')==1)
	var site = Vector3i.ZERO
	for k in w.flora.data.drops:
		if not k.y and '原木' in w.flora.data.drops[k]:
			site = k
			break
	t.minimap.guide('拾原木',w.pos(site)-Vector2.DOWN)
	t.minimap.advance(20)
	t.heading = Vector2.DOWN
	assert(w.target()==site,t.minimap.status)
	input_key(KEY_F)
	handcraft('木板 ×4')
	handcraft('简易工作台 ×1')
	assert(w.count('原木')==2 and not w.count('木板'))
	input_key(KEY_B)
	choose('放置　简易工作台')
	close_menu()
	assert(w.at('简易工作台') and not w.count('简易工作台'))
	input_key(KEY_C)
	choose('简易工作台')
	choose('石铲 ×1')
	assert('石铲' in t.commands.heading.text)
	close_menu()
	assert(t.journal.save(t,'manual'))
	t.saves.load_progress('manual')
	assert(w.build.has_at(site,'简易工作台') and w.count('石斧')==1)
	w.give('咖喱饭')
	input_key(KEY_I)
	choose('食用　咖喱饭')
	close_menu()
	w.energy = 50
	assert(w.active('勤作') and w.use_tool('斧') and w.energy==49.25)
	w.advance(240)
	var energy = w.energy
	assert(not w.active('勤作') and w.use_tool('斧') and is_equal_approx(w.energy,energy-1.5))
	for name in w.mines.STOPS:
		t.minimap.guide(name,w.mines.STOPS[name])
		t.minimap.advance(120)
		assert(t.player.distance_to(w.mines.STOPS[name])<.91,name+' '+t.minimap.status)
	input_key(KEY_TAB)
	choose('采集与营造')
	choose('拾取')
	choose('山腰旧民居')
	t.minimap.advance(60)
	t.heading = Vector2.UP
	input_key(KEY_F)
	choose('取回玻璃 × 2')
	close_menu()
	assert(w.count('玻璃')==2)
	print('Wild starter: gather, craft, place, reload and meal expiry OK')

func water_camera():
	t.finish_entry()
	var start = t.feet[0]
	var distance = t.camera.camera_distance
	var rotation = t.camera.rotation
	var fov = t.camera.fov
	for x in range(-48,-11):
		var sample = Vector2(x*.25,30)
		assert(is_equal_approx(w.camera_height(sample),w.Mountain.height(sample.x,sample.y)))
	# Traverse both banks in each direction, including fractional shoreline positions.
	for center in [Vector2(-6,11),Vector2(w.Mountain.river_x(0),0)]:
		var bank = w.ground(center-Vector2(3,0))
		assert(w.ground(center)<bank-.3)
		for direction in [-1,1]:
			for i in range(-12,13):
				var p = center+Vector2(direction*i*.25,0)
				t.feet[0] = Vector3(p.x,w.ground(p),p.y)
				if i==-12: t.camera.reset_focus()
				t.camera.update_camera(t,.05)
				assert(is_equal_approx(t.camera.focus.y,bank+.83))
				assert(t.camera.rotation.is_equal_approx(rotation))
				assert(t.camera.fov==fov and t.camera.camera_distance==distance)
	t.feet[0] = start
	t.camera.reset_focus()
	t.camera.update_camera(t,0)

func shrine():
	var p = t.precinct
	p._walk(t,'松风坪')
	assert(w.at('篝火'))
	input_key(KEY_M)
	var now = w.minutes
	t.step(1)
	assert(t.atlas.visible and w.minutes==now)
	t.atlas.choose(t.atlas.labels.find('月见台'))
	assert(t.minimap.route)
	w.energy = 3
	t.minimap.advance(900)
	assert(p.nearby()=='月见台',str(t.player,t.minimap.status))
	w.energy = 100
	input_key(KEY_SPACE)
	choose('北祭坛')
	t.minimap.advance(120)
	assert(p.nearby()=='北祭坛')
	var cliff = Vector2(44,-60)
	while cliff.y < 70 and w.walkable(cliff): cliff.y+=1
	assert(not w.walkable(cliff) and w.blocked(cliff))
	var corner = Vector3i(18,0,9)
	var slope = Vector2(18.25,9.25)
	assert(w.walkable(slope))
	w.water.data.levels[corner] = w.height(corner)+2
	assert(not w.walkable(slope))
	w.water.data.levels.erase(corner)
	var pool = Vector3i(-5,0,11)
	assert(not w.water._biting(w,pool,'御神锦鲤',10))
	p._walk(t,'供奉板')
	choose('修补')
	assert(not t.shrine.stage)
	for cost in w.ui.OFFERINGS:
		for id in cost: w.give(id,cost[id])
		t.key(KEY_ENTER)
	assert(t.shrine.stage==3)
	assert(w.water._biting(w,pool,'御神锦鲤',10))
	t.key(KEY_ENTER)
	t.key(KEY_ENTER)
	assert(w.count('肥料')==1)
	close_menu()
	for i in 4:
		var cost = w.ui.ROOMS[i]
		for id in cost: w.give(id,cost[id])
		t.player = p.HALL[p.ROOMS[i]]
		p.pos = t.player
		t.step(0)
		input_key(KEY_SPACE)
		choose('修缮')
		assert(p.stage==i+1,t.notice)
		if i==1: assert(w.at('御厨房'))
	p.pos = Vector2(0,4)
	t.refresh_precinct()
	p._walk(t,'北山山道')
	input_key(KEY_SPACE)
	assert(p.active and t.cabin==p.building and not t.mystery)
	choose('山顶　·　御神镜')
	assert(p.nearby()=='御神镜')
	for id in w.ui.SANCTUARY: w.give(id,w.ui.SANCTUARY[id])
	input_key(KEY_M)
	input_key(KEY_R)
	choose('山顶奥社')
	choose('重立神龛')
	t.step(0)
	assert(w.sanctuary and w.count('灵木种子')==1)
	input_key(KEY_SPACE)
	assert(w.other and w.target().y==1 and t.player==p.GROUNDS['御神镜'])
	t.finish_entry()
	t.step(0)
	var veil = t.grade.get_shader_parameter('veil')
	assert(veil.z>0 and veil.w>0 and veil.z*t.VIEW.x*.5>1)
	var center = Vector2(veil.x,veil.y)
	t.player += Vector2.RIGHT
	t.step(0)
	veil = t.grade.get_shader_parameter('veil')
	assert(center.distance_to(Vector2(veil.x,veil.y))>1)
	t.player = p.GROUNDS['御神镜']
	input_key(KEY_M)
	input_key(KEY_TAB)
	assert(t.atlas.visible and t.atlas.world_view)
	input_key(KEY_ESCAPE)
	assert(t.atlas.visible and not t.atlas.world_view)
	input_key(KEY_R)
	for entry in t.commands.entries: assert('下山' not in entry)
	choose('山顶奥社')
	assert(w.active('护佑'))
	input_key(KEY_SPACE)
	assert(not w.other)
	t.step(0)
	assert(t.grade.get_shader_parameter('veil')==Vector4.ZERO)
	print('Wild shrine, offerings, mountain boundary and mirror OK')

func books(prefix: String):
	w.give('石斧')
	w.held = '石斧'
	assert(w.use_tool('斧'))
	var k = Vector3i(-16,0,-64)
	var elevation = w.height(k)+.5
	w.water.data.levels[k] = elevation
	w.dirty()
	t.step(0)
	assert(is_equal_approx(w.ground(w.pos(k)),elevation))
	for c in [Vector2i(-1,-4),Vector2i(-2,-5)]:
		var mesh = t.mountain.tiles[c].mesh.surface_get_arrays(0)
		var vertex = mesh[Mesh.ARRAY_VERTEX][(k.z-c.y*16)*17+k.x-c.x*16]
		assert(is_equal_approx(vertex.y,elevation))
	assert(t.journal.save(t,'manual'))
	var saved = t.journal.load_slot('manual')
	assert(Vector3i(-1,0,-4) in saved.wild.pages and Vector3i(-1,1,0) in saved.wild.pages)
	assert(not saved.wild.flora.cells and not saved.wild.water.levels)
	assert(not Journal.new(prefix).load_slot('manual'))
	assert(t.journal.save(t,'manual'))
	var damaged = FileAccess.open(prefix+'manual',FileAccess.WRITE)
	damaged.store_32(0)
	damaged.close()
	assert(t.journal.load_slot('manual').wild.held=='石斧' and '备份' in t.journal.warning)
	t.saves._start_book()
	assert(t.journal.book==2 and not w.items and not t.precinct.stage and not t.shrine.stage and k not in w.water.data.levels)
	t.saves.load_progress('manual',1)
	assert(t.journal.book==1 and w.held=='石斧' and w.durability['石斧']==59 and t.precinct.stage==4 and t.shrine.stage==3)
	assert(is_equal_approx(w.height(k),elevation))
	assert(w.sanctuary)
	assert(w.water.pond(Vector3i(-5,1,11)) and w.water.pond(Vector3i(-5,0,11)))
	var d = w.days
	t.sleep_night()
	assert(w.days==d+1 and w.hour==6 and w.energy==100)
	print('Wild multi-book saves, terrain seams and overnight progression OK')

func visit(region: String):
	input_key(KEY_M)
	assert(t.atlas.visible and not t.atlas.world_view)
	input_key(KEY_TAB)
	assert(t.atlas.world_view and region in t.atlas.labels)
	t.atlas.choose(t.atlas.labels.find(region))

func district():
	close_menu()
	t.journal.restore(t,t.first_day.duplicate(true))
	visit('旧商街')
	assert(t.mystery and not t.precinct.active and t.persistence and t.wild==w)
	assert('1996.04.06' in t.hud.clock.text and '静时' not in t.hud.clock.text)
	var now = w.minutes
	input_key(KEY_TAB)
	t.step(1)
	assert(t.commands.heading.text == '鸣坂手帐' and now==w.minutes)
	close_menu()
	input_key(KEY_M)
	input_key(KEY_PERIOD)
	assert(t.atlas.visible and t.minimap.district==0 and not t.atlas.get_node('Districts').visible)
	input_key(KEY_ESCAPE)
	var start = t.player
	input_key(KEY_J)
	t.pad.stick = Vector2.RIGHT
	t.step(.25)
	t.pad.stick = Vector2.ZERO
	assert(t.hud.book.visible and start==t.player and now==w.minutes)
	input_key(KEY_ESCAPE)
	t.step(.25)
	assert(not t.story.calendar and w.minutes>now)
	var shops = t.world.shops
	t.player = shops.homes[shops.ORDER.find(3)].address.door
	t.step(0)
	input_key(KEY_F)
	choose('买入　铁矿')
	close_menu()
	assert(w.count('铁矿')==1 and t.story.errands.cash==450)
	input_key(KEY_I)
	assert(t.commands.visible and '铁矿' in str(t.commands.entries))
	close_menu()
	w.give('苹果',2)
	t.player = t.story.point('奈绪')
	t.step(0)
	input_key(KEY_F)
	t.step(.15)
	choose('交付')
	assert(not w.count('苹果') and t.life.friendship[0]==1 and t.life.completed[3]==0)
	choose('交谈')
	assert(t.story.choice and t.journal.save(t,'manual'))
	var line = t.story.text
	input_key(KEY_ENTER)
	assert(t.story.opening=='ask')
	assert(t.saves.load_progress('manual')=='已读取存档')
	assert(t.story.choice and t.story.text==line and t.session.target=='奈绪')
	input_key(KEY_SPACE)
	input_key(KEY_F)
	assert(t.story.state=='search' and not t.story.text)
	var animal = w.beasts.data.herd.values().front()
	var age = animal.age
	var changes = []
	var midnight = func(day): changes.append([day,t.story.day,t.story.slot,animal.age])
	t.clock.day_changed.connect(midnight)
	for stop in [1010,1050,1090,2040]:
		input_key(KEY_T)
		assert(w.minutes==stop)
	t.clock.day_changed.disconnect(midnight)
	assert(changes==[[1,1,0,age+1]] and t.story.errands.cash==625)
	visit('北山')
	assert(t.precinct.active and t.player==t.precinct.SPAWN and w.count('铁矿')==1)
	visit('鸣坂本町')
	assert(t.mystery and t.player == t.Street.Plan.STATION and t.persistence)
	var station_save = t.journal.capture(t)
	t.return_mountain()
	t.journal.restore(t,station_save)
	assert(t.mystery and t.player == t.Street.Plan.STATION)
	t.return_mountain()
	visit('住宅区')
	var estate = preload('res://estate_plan.gd').START
	assert(t.mystery and t.player==estate)
	input_key(KEY_F5)
	choose('保存到手动栏')
	close_menu()
	var book = t.journal.book
	var saved = t.journal.load_slot('manual')
	assert(saved.positions[1]==estate and saved.street and saved.minutes==2040)
	for error in ['cash','date','fair','box']:
		var bad = saved.duplicate(true)
		match error:
			'cash': bad.story.errands.cash = -1
			'date': bad.community.completed[3] = 2
			'fair': bad.community.last_fair = 1
			'box': bad.wild.forge[Vector3i.ZERO] = [{end=2100.,product='木板',station='锯木台',goods={'木板':1},box=Vector3i.UP}]
		assert(not t.journal.write('manual',book,bad),error)
	t.saves._start_book()
	assert(t.journal.book!=book and t.precinct.active and t.story.state=='meeting')
	assert(t.story.errands.cash==600 and not t.life.completed and not t.life.friendship[0] and not w.count('铁矿'))
	t.saves.load_progress('manual',book)
	assert(t.mystery and t.player==estate and t.story.state=='search' and t.story.day==1)
	assert(t.story.errands.cash==625 and t.life.friendship[0]==1 and w.count('铁矿')==1)
	t.pad.press(JOY_BUTTON_BACK)
	assert(t.atlas.visible and t.atlas.world_view)
	t.pad.press(JOY_BUTTON_A)
	assert(t.precinct.active and not t.mystery)
	print('District: shared clock, wallet, jobs, dialogue, estate and journal isolation OK')

func blessings():
	t.journal.restore(t,t.first_day.duplicate(true))
	t.precinct.seals.assign(t.precinct.TRAILS.keys())
	w.give('石斧')
	for minute in [1079,1080,1799,1800]:
		t.minutes = 60*1440+minute
		var energy = w.energy
		assert(w.use_tool('斧'))
		assert(is_equal_approx(energy-w.energy,1.125 if minute in [1080,1799] else 1.5))
	t.story.sync_clock(w.minutes)
	w.give('清水',2)
	var herd = []
	for side in 2:
		var k = Vector3i(15,side,15)
		var f = w.flora
		f._put(k,f._field())
		f._water(w,k)
		assert(f.data.cells[k].water==3-side)
		k += Vector3i.RIGHT
		f._put(k,f._tree('苹果树',10))
		var expected = w.count('苹果')+3-side+int(w.beasts.pollinated(k))
		f._gather(w,k)
		assert(w.count('苹果')==expected)
		for a in w.beasts.data.herd.values():
			if a.side!=side: continue
			a.owned = true
			a.food = 90
			a.water = w.days
			herd.append(a)
			break
	w.beasts.day(w)
	assert(herd[0].food==73 and herd[1].food==68)
	print('Seals: orchard, irrigation, herd and night tools OK')

func logging_trip():
	var tree = null
	var distance := INF
	for k in w.flora.data.cells:
		var r = w.flora.data.cells[k]
		if k.y or r.type!='树' or r.age<10 or r.rest>0 or r.id in ['御神木','竹子'] or k in w.flora.data.drops: continue
		var stand = w.pos(k)-Vector2.DOWN
		if t.player.distance_squared_to(stand)>=distance or w.blocked(stand): continue
		tree = k
		distance = t.player.distance_squared_to(stand)
	assert(tree!=null)
	t.minimap.guide('标记点',w.pos(tree)-Vector2.DOWN)
	t.minimap.advance(90)
	t.heading = Vector2.DOWN
	assert(w.target()==tree,t.minimap.status)
	for hit in 4:
		if w.flora.data.cells[tree].age<0: break
		input_key(KEY_F)
		choose('挥斧')
		close_menu()
	assert(w.flora.data.cells[tree].age<0 and tree in w.flora.data.drops)
	var before = w.count('原木')
	input_key(KEY_F)
	var logs = w.count('原木')
	assert(logs>before)
	t.sleep_night()
	var day = w.days
	assert(t.journal.save(t,'manual'))
	t.sleep_night()
	assert(t.saves.load_progress('manual')=='已读取存档')
	assert(w.days==day and w.count('原木')==logs and tree not in w.flora.data.drops)
	assert(w.flora.data.cells[tree].age==-1 and w.flora.data.cells[tree].rest==1)

func trial_yard():
	var b = w.build
	var door = b.DEMO
	t.atlas.open()
	t.atlas.choose(t.atlas.labels.find('房屋试建场'))
	t.minimap.advance(300)
	assert(t.player.distance_to(b.ENTRY)<1.,str(t.player,t.minimap.status))
	for x in range(-19,-14):
		for z in range(6,11):
			assert(w.available(Vector3i(x,0,z)))
	t.key(KEY_B)
	choose('领取和风小屋构件')
	close_menu()
	assert(w.count('瓦屋顶')==9)
	t.key(KEY_B)
	choose('场地中央标出')
	close_menu()
	assert(door in b.data.plans)
	t.key(KEY_B)
	choose('试建小屋')
	choose('交付背包')
	close_menu()
	assert(b.has_at(door,'拉门') and not w.count('瓦屋顶'))
	assert(t.journal.save(t,'trial'))
	t.journal.restore(t,t.journal.load_slot('trial'))
	assert(b.has_at(door,'瓦屋顶') and b.data.kit_taken)
	b.remove(w,door,'瓦屋顶')
	assert(w.count('瓦屋顶')==1)
	b.place(w,door,'瓦屋顶')
	assert(b.has_at(door,'瓦屋顶') and not w.count('瓦屋顶'))
	print('Trial yard: map, kit, blueprint, construction, reload and reuse OK')

func grounds():
	input_key(KEY_TAB)
	choose('经营与神社实习场')
	assert(t.commands.entries.size()>=w.trials.ENTRIES.size())
	close_menu()
	for label in w.trials.ENTRIES:
		input_key(KEY_M)
		var index = t.atlas.labels.find(label)
		assert(index>=0 and t.atlas.choices[index].visible and t.atlas.choices[index].get_rect().end.y<563,label)
		t.atlas.choose(index)
		t.minimap.advance(300)
		assert(w.trials.at(w)==label,str(label,t.player,t.minimap.status))
		if label=='工坊与仓库':
			var k = Vector3i(19,0,12)
			w.give('木箱')
			w.build.place(w,k,'木箱')
			assert('腾空' in w.trials.claim(w,label) and not w.count('锯木台') and w.build.has_at(k,'木箱'))
			w.build.remove(w,k,'木箱')
		input_key(KEY_B)
		assert(label in t.commands.heading.text)
		choose('领取试用物资')
		assert(label in w.build.data.trials,str(label,t.commands.feedback.text))
		var before = w.items.duplicate()
		assert('已领取' in w.trials.claim(w,label) and w.items==before)
		if label in ['农田与果园','稻田与鱼塘']: choose('用背包物资示范')
		close_menu()
	assert(w.flora.data.cells[Vector3i(15,0,9)].id=='小麦')
	assert(w.flora.data.cells[Vector3i(-14,0,8)].id=='水稻')
	assert(w.water.data.stock[Vector3i(-12,0,8)].get('鲫鱼')==2)
	assert(w.build.has_at(Vector3i(19,0,12),'锯木台'))
	input_key(KEY_I)
	assert(t.commands.list.get_child(2).icon!=null)
	choose('分类与快捷栏')
	choose('工具')
	choose('铁锄')
	choose('登记快捷键')
	choose('1　·')
	close_menu()
	input_key(KEY_1)
	assert(w.held=='铁锄')
	t.present(0)
	assert(t.hotbar.visible and t.hotbar.selected==0 and t.hotbar.field_names[0]=='铁锄')
	w.trials.survey(w)
	choose('小麦')
	t.minimap.advance(300)
	assert(t.player.distance_to(Vector2(15,9))<1.)
	var chest = Vector3i(18,0,12)
	w.flora.award(w,'苹果',3,2)
	w.build._transfer(w,chest,'苹果',2)
	assert(w.build.box_grades(chest,'苹果')==[0,0,2])
	assert(w.market.occupied(w,Vector3i(14,0,12)) and w.blocked(Vector2(14,12)))
	assert(t.journal.save(t,'grounds'))
	var record = t.journal.load_slot('grounds')
	t.journal.restore(t,record)
	w.build._transfer(w,chest,'苹果',-2)
	assert(w.flora.grades(w,'苹果')[2]==3)
	w.build.data.trials.clear()
	w.take('铁锄')
	input_key(KEY_1)
	t.present(0)
	assert(not w.held and not t.hotbar.amounts[0])
	t.journal.restore(t,record)
	assert(w.flora.grades(w,'苹果')[2]==1 and w.build.box_grades(chest,'苹果')==[0,0,2])
	visit('旧商街')
	assert(t.mystery and not t.hotbar.visible and w.build.data.shortcuts[1]=='铁锄')
	t.return_mountain()
	assert(w.build.box_grades(chest,'苹果')==[0,0,2] and w.market.occupied(w,Vector3i(14,0,12)))
	assert(w.count('铁锄') and w.build.data.trials.size()==w.trials.ENTRIES.size())
	assert(w.build.data.shortcuts[1]=='铁锄' and w.water.pond(Vector3i(-12,0,8)))
	w.advance(1440)
	assert(w.flora.data.cells[Vector3i(-14,0,8)].age>0)
	t.journal.restore(t,t.first_day)
	assert(not w.items and not w.build.data.has('trials'))
	print('Shrine field sites: routes, menus, protected plots, supplies, crops, fish, shortcuts and journal OK')

func run():
	var prefix = 'user://wild-test-%d-%d-' % [OS.get_process_id(),Time.get_ticks_usec()]
	t = preload('res://town.tscn').instantiate()
	w = Wild.new()
	t.wild = w
	t.journal = Journal.new(prefix)
	root.add_child(t)
	t.set_process(false)
	t.set_physics_process(false)
	await opening()
	water_camera()
	var pond = preload('res://tests/wild_water.gd').new()._bank(w)
	var rim = w.height(pond)+.4
	w.water.data.levels[pond] = rim
	w.give('石铲')
	w.water._place(w,pond,'池塘')
	assert(is_equal_approx(w.camera_height(w.pos(pond)),rim))
	w.water._deepen(w,pond)
	assert(is_equal_approx(w.height(pond),rim-.45))
	assert(is_equal_approx(w.camera_height(w.pos(pond)),rim))
	t.journal.restore(t,t.first_day.duplicate(true))
	trial_yard()
	t.journal.restore(t,t.first_day.duplicate(true))
	starter()
	close_menu()
	logging_trip()
	t.journal.restore(t,t.first_day.duplicate(true))
	shrine()
	books(prefix)
	district()
	blessings()
	preload('res://tests/market.gd').new().run(w)
	preload('res://tests/workshop.gd').new().run(w)
	for id in Wild.NAMES:
		close_menu()
		t.journal.restore(t,t.first_day.duplicate(true))
		print('Wild test: ',id)
		load('res://tests/wild_'+id+'.gd').new().run(w)
	close_menu()
	t.journal.restore(t,t.first_day.duplicate(true))
	grounds()
	for id in ['build','crop','herd','industry','trade','village']:
		close_menu()
		t.journal.restore(t,t.first_day.duplicate(true))
		print('Life test: ',id)
		load('res://tests/'+id+'_life.gd').new().run(w)
	t.free()
	for file in DirAccess.get_files_at('user://'):
		if file.begins_with(prefix.get_file()): DirAccess.remove_absolute('user://'+file)
	await create_timer(.35).timeout
	print('Wild integration complete')
	quit()
