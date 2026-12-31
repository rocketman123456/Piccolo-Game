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
		t.key(KEY_RIGHT if t.commands.list==t.commands.grid else KEY_DOWN)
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
	assert(t.hotbar.visible and t.hotbar.field_names.size()==8 and t.hotbar.field_names.count('')==8 and t.hotbar.selected==-1)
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
	assert(not t.hotbar.visible)
	await process_frame
	assert(not t.commands.pager.visible)
	var rects = []
	for button in t.commands.list.get_children():
		var rect = button.get_global_rect()
		assert(button.is_visible_in_tree() and t.commands.sheet.encloses(rect))
		for other in rects: assert(not rect.intersects(other))
		rects.append(rect)
	assert('北山' in t.commands.feedback.text)
	t.pad.press(JOY_BUTTON_A)
	assert('今日' in t.commands.heading.text and '体力' in t.commands.heading.text)
	choose('农田')
	assert('山林与田畴' in t.commands.heading.text)
	t.pad.press(JOY_BUTTON_B)
	assert('农田' in t.commands.entries[t.commands.index])
	t.pad.press(JOY_BUTTON_B)
	assert(t.commands.list.get_child(0).is_visible_in_tree() and t.commands.list.get_global_rect().end.y<720)
	var pages = {'今日':['采矿','树木','动物','水利'],'制作':['制作、加工','住宅平面图与设施','工坊排程'],
		'经营':['七日供货','日账'],'图鉴':['山川鱼谱','采掘笔记','昆虫箱与图鉴']}
	for section in pages:
		choose(section)
		var heading = t.commands.heading.text
		for label in pages[section]:
			choose(label)
			assert(t.commands.visible and t.commands.heading.text != heading)
			t.key(KEY_ESCAPE)
			assert(t.commands.heading.text == heading and label in t.commands.entries[t.commands.index])
		t.key(KEY_ESCAPE)
		assert(t.commands.heading.text == '鸣坂手帐' and section == t.commands.entries[t.commands.index])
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
	t.present(0)
	assert(t.hotbar.visible and t.hotbar.field_names[0]=='苹果' and t.hotbar.amounts[0]==3)
	var click = InputEventMouseButton.new()
	click.position = Vector2(30,50)
	click.button_index = MOUSE_BUTTON_LEFT
	click.pressed = true
	t.hotbar._gui_input(click)
	t.present(0)
	assert(w.held=='苹果' and t.hotbar.selected==0)
	input_key(KEY_LEFT)
	assert(not w.held)
	t.pad.press(JOY_BUTTON_Y)
	choose('苹果')
	assert(w.held=='苹果')
	assert(not w.pay({'苹果':2,'石砖':9}) and w.count('苹果')==3)
	assert(w.take('苹果',3) and not w.held)
	t.present(0)
	assert(not t.hotbar.field_names.has('苹果') and t.hotbar.selected==-1)
	assert(t.hotbar.field_names[0]=='小麦种子' and t.hotbar.amounts[0]==3)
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
	w.ui.equip(w,'简易工作台')
	input_key(KEY_F)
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
	choose('今日')
	choose('采矿挖掘')
	choose('山腰旧民居')
	t.minimap.advance(60)
	t.heading = Vector2.UP
	input_key(KEY_F)
	choose('取回玻璃 × 2')
	close_menu()
	assert(w.count('玻璃')==2)
	print('Wild starter: gather, craft, place, reload and meal expiry OK')

func click_control(button):
	click_at(button.get_global_rect().get_center())

func click_at(point,mouse_button=MOUSE_BUTTON_LEFT):
	var event = InputEventMouseButton.new()
	event.position = point
	event.button_index = mouse_button
	event.pressed = true
	root.push_input(event,true)
	event.pressed = false
	root.push_input(event,true)

func pad_tap(button):
	var event = InputEventJoypadButton.new()
	event.button_index = button
	for pressed in [true,false]:
		event.pressed = pressed
		root.push_input(event,true)

func check_remapping():
	var keys = {&'slot_1':KEY_P,&'secondary':KEY_H,&'use_held':KEY_U,&'debug_tools':KEY_F10}
	var original = {}
	for action in keys:
		original[action] = InputMap.action_get_events(action)
		InputMap.action_erase_events(action)
		var event = InputEventKey.new()
		event.keycode = keys[action]
		InputMap.action_add_event(action,event)
	var pad = InputEventJoypadButton.new()
	pad.button_index = JOY_BUTTON_GUIDE
	InputMap.action_add_event(&'secondary',pad)
	w.give('苹果',2)
	w.food = 20
	t.present(0)
	input_key(KEY_1)
	input_key(KEY_F12)
	assert(not w.held and not t.commands.visible)
	input_key(KEY_P)
	t.present(0)
	assert(w.held=='苹果' and t.hud.secondary.text.begins_with('H') and w.ui.Bindings.slot_label(0)=='P')
	input_key(KEY_DOWN)
	input_key(KEY_UP)
	pad_tap(JOY_BUTTON_DPAD_DOWN)
	assert(not t.commands.visible and w.count('苹果')==2)
	pad_tap(JOY_BUTTON_GUIDE)
	assert(t.commands.visible and '食用' in t.commands.entries[0])
	input_key(KEY_DOWN)
	input_key(KEY_U)
	assert(t.commands.index==1 and w.count('苹果')==2)
	input_key(KEY_ESCAPE)
	input_key(KEY_H)
	assert(t.commands.visible)
	click_at(Vector2(640,360),MOUSE_BUTTON_RIGHT)
	assert(not t.commands.visible)
	input_key(KEY_U)
	var repeat = InputEventKey.new()
	repeat.keycode = KEY_U
	repeat.pressed = true
	repeat.echo = true
	root.push_input(repeat,true)
	assert(w.count('苹果')==1 and w.food>20)
	input_key(KEY_F10)
	assert(t.commands.visible and '调试台' in t.commands.heading.text)
	w.give('铁镐')
	w.give('木斧')
	w.instances['铁镐'][0].durability = 0
	w.instances['木斧'][0].durability = 31
	assert(t.bag.wear(t.bag.HAMMER))
	var before_repair = w.items.duplicate()
	var last_repair = t.precinct.last_repair
	choose('修理工作台')
	choose('修理 铁镐 · 耐久 0/60')
	assert(w.tool('镐')>=2 and w.uses('木斧')==31)
	choose('全部修复')
	assert(not w.worn_tools() and w.items==before_repair and t.precinct.last_repair==last_repair)
	assert(not t.bag.worn_tools())
	choose('全部修复')
	assert('满耐久' in t.commands.feedback.text)
	choose('补充清水')
	assert(w.count('清水')==before_repair.get('清水',0)+8)
	input_key(KEY_ESCAPE)
	choose('领取物品')
	choose('原材料')
	choose('物料')
	assert('原木　持有 %d'%w.count('原木') in t.commands.entries)
	for id in ['木板','木屑','活鱼桶·月光鱼']: assert('%s　持有 %d'%[id,w.count(id)] not in t.commands.entries)
	input_key(KEY_ESCAPE)
	input_key(KEY_ESCAPE)
	choose('加工制作品')
	choose('物料')
	for id in ['木板','木屑']: assert('%s　持有 %d'%[id,w.count(id)] in t.commands.entries)
	input_key(KEY_ESCAPE)
	choose('设施')
	assert('木地板　持有 %d'%w.count('木地板') in t.commands.entries)
	close_menu()
	for action in original:
		InputMap.action_erase_events(action)
		for event in original[action]: InputMap.action_add_event(action,event)
	for id in w.forge.tools: w.give(id)
	for id in w.flora.seed_crops: w.give(id)
	input_key(KEY_I)
	var menu = t.commands
	assert(menu.list==menu.grid and menu.pager.visible and menu.sheet.encloses(menu.grid.get_rect()))
	for i in menu.grid.CAPACITY:
		assert(menu.grid.get_child(i).size==menu.grid.SLOT)
	pad_tap(JOY_BUTTON_RIGHT_SHOULDER)
	assert(menu.page==1 and menu.list.get_child(menu.index).visible)
	pad_tap(JOY_BUTTON_LEFT_SHOULDER)
	assert(menu.page==0 and menu.index==0)
	close_menu()
	print('InputMap: keyboard, controller, menu isolation and grid paging OK')

func field_actions():
	var k = preload('res://tests/wild_water.gd').new()._bank(w)
	t.player = w.pos(k)+Vector2.RIGHT
	t.precinct.pos = t.player
	t.heading = Vector2.LEFT
	for item in ['木锄','胡萝卜种子','粪肥','肥料','清水','水壶','苹果']: w.give(item)
	w.ui.equip(w,'胡萝卜种子')
	input_key(KEY_F)
	assert(w.count('胡萝卜种子')==1 and not t.commands.visible)
	assert(not t.session.motion)
	input_key(KEY_1)
	t.present(0)
	await process_frame
	assert(t.hud.primary.is_visible_in_tree() and '开垦' in t.hud.primary.text,str([w.held,t.hud.primary.text,t.controls.job,t.hud.visible]))
	click_control(t.hud.primary)
	var bed = w.flora._plot(k)
	assert(bed and not bed.id)
	assert(t.session.motion=='hoe' and not t.session.pending.is_valid())
	t.simulate(.3)
	assert(t.session.frame()==2 and t.heading==Vector2.LEFT)
	t.simulate(.3)
	assert(not t.session.motion and w.uses('木锄')==59)
	input_key(KEY_2)
	t.pad.press(JOY_BUTTON_A)
	assert(bed.id=='胡萝卜' and not w.held and not t.commands.visible)
	assert(t.session.motion=='sow')
	w.ui.equip(w,'粪肥')
	input_key(KEY_F)
	assert(bed.fert==3 and w.count('肥料')==1 and not w.count('粪肥'))
	w.ui.equip(w,'水壶')
	input_key(KEY_F)
	assert(bed.water and not w.count('清水'))
	assert(t.session.motion=='water')
	input_key(KEY_DOWN)
	t.present(0)
	assert('胡萝卜' in t.commands.heading.text and not t.hud.shortcuts.visible)
	close_menu()
	bed.age = w.flora.CROPS[bed.id][1]
	w.ui.equip(w,'')
	input_key(KEY_F)
	assert(not bed.id and w.count('胡萝卜')>0)
	assert(t.session.motion=='harvest')
	w.ui.equip(w,'苹果')
	w.food = 30
	t.present(0)
	await process_frame
	assert(t.hud.secondary.is_visible_in_tree() and '食用' in t.hud.secondary.text)
	assert(not t.hud.primary.get_global_rect().intersects(t.hud.secondary.get_global_rect()))
	click_control(t.hud.secondary)
	choose('食用')
	assert(w.food>30 and not w.count('苹果'))
	close_menu()
	t.present(0)
	click_control(t.hud.more)
	choose('制作')
	choose('现在可做')
	assert(t.commands.visible and '现在可做' in t.commands.heading.text)
	close_menu()
	var well = k+Vector3i.RIGHT*2
	w.give('水井')
	w.water._place(w,well,'水井')
	t.heading = Vector2.RIGHT
	w.ui.equip(w,'水壶')
	input_key(KEY_F)
	assert(w.count('清水')==8 and not t.commands.visible)
	assert(t.session.motion=='refill')
	var bar = t.hotbar
	for id in ['石镐','鱼饵','小麦种子','铁锄','渔网','苹果','水桶','奶桶','剪毛剪']: w.give(id)
	t.present(0)
	await process_frame
	assert(not bar.filters.visible and bar.filter_toggle.is_visible_in_tree())
	click_control(bar.filter_toggle)
	await process_frame
	assert(bar.filters.is_visible_in_tree() and bar.filters.size.x<=bar.size.x)
	click_control(bar.filters.get_child(2))
	assert('小麦种子' in bar.field_names and '石镐' not in bar.field_names)
	var point = bar.global_position+Vector2(bar.field_names.find('小麦种子')*bar.CELL+36,55)
	click_at(point)
	assert(w.held=='小麦种子' and not t.commands.visible)
	click_at(point)
	assert(not w.held)
	click_at(point,MOUSE_BUTTON_RIGHT)
	assert(t.commands.visible and '登记快捷键' in t.commands.entries)
	close_menu()
	t.present(0)
	click_control(bar.filters.get_child(7))
	click_control(bar.forward)
	assert(bar.page_index==1)
	input_key(KEY_1)
	assert(w.held==bar.field_names[0])
	click_control(bar.filters.get_child(0))
	click_control(bar.filter_toggle)
	assert(not bar.filters.visible)
	w.ui.equip(w,'')
	var plant = well+Vector3i.RIGHT
	w.flora._put(plant,w.flora._tree('苹果树',12))
	t.player = w.pos(well)
	t.precinct.pos = t.player
	t.present(0)
	click_at(t.camera.unproject_position(Vector3(plant.x,w.ground(w.pos(plant))+.09,plant.z)))
	assert(not w.flora.data.cells[plant].stock)
	for water in w.water.data.tiles:
		if water.y or not w.water.pond(water) or not w.valid(water): continue
		t.player = w.pos(water)-Vector2.RIGHT
		t.precinct.pos = t.player
		w.ui.equip(w,'渔网')
		var before = w.minutes
		input_key(KEY_F)
		assert(w.minutes==before+12 and not t.commands.visible)
		assert(t.session.motion=='net')
		break
	var animal = w.beasts.data.herd.values()[0]
	animal.side = 0
	animal.p = w.pos(k+Vector3i.RIGHT*4)
	w.beasts.near_ids.assign([animal.id])
	t.player = animal.p-Vector2.RIGHT
	t.precinct.pos = t.player
	var food = w.beasts.FOOD[animal.kind][0]
	w.give(food)
	w.ui.equip(w,food)
	var count = w.count(food)
	input_key(KEY_F)
	assert(animal.meal==w.days and w.count(food)==count-1 and not t.commands.visible)
	print('Field actions: hotbar filters, paging, harvest, eat, craft, well, fishing and feeding OK')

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
		assert(p.inside and t.hotbar.visible and t.hotbar.field_world==w)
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
	assert(t.journal.book==1 and w.held=='石斧' and w.uses('石斧')==59 and t.precinct.stage==4 and t.shrine.stage==3)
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
	assert('200X.04.01' in t.hud.clock.text and '静时' not in t.hud.clock.text)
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
	assert(not t.hotbar.visible)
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
	input_key(KEY_1)
	t.present(0)
	assert(t.hotbar.visible and t.hotbar.selected==0 and w.held=='铁矿' and t.hotbar.amounts[0]==1)
	input_key(KEY_LEFT)
	assert(not w.held)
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
	t.present(0)
	assert(not t.hotbar.visible)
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
	w.ui.equip(w,'石斧')
	for hit in 4:
		if w.flora.data.cells[tree].age<0: break
		input_key(KEY_F)
		assert(not t.commands.visible)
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
	t.atlas.open()
	t.atlas.choose(t.atlas.labels.find('房屋试建场'))
	t.minimap.advance(300)
	assert(t.player.distance_to(b.ENTRY)<1.,str(t.player,t.minimap.status))
	for x in range(-19,-14):
		for z in range(6,11):
			assert(w.available(Vector3i(x,0,z)))
	t.key(KEY_B)
	choose('住宅平面图')
	assert(t.cabin == b.lot(w) and t.hotbar.stage == 1)
	input_key(KEY_B)
	assert(t.cabin == t.precinct.building and not t.cabin.editing)
	pad_tap(JOY_BUTTON_X)
	choose('住宅平面图')
	pad_tap(JOY_BUTTON_A)
	assert(t.cabin.editing and t.hotbar.stage != 1)
	t.build(KEY_ESCAPE)
	w.give('木地板')
	w.ui.equip(w,'木地板')
	assert(t.cabin == b.lot(w) and t.hotbar.stage == 0 and t.cabin.kind == t.Cabin.BOARD)
	t.cabin.point(t.cabin.cell_at(Vector2(-18.5,6.5)))
	t.cabin.refresh(t.player)
	assert('木地板×1' in t.cabin.status,t.cabin.status)
	t.build(KEY_F)
	assert(not w.count('木地板') and not w.held)
	t.build(KEY_B)
	w.give('木板')
	var wood = t.bag.available_stock().x
	t.build_supplies()
	assert('木%d'%(wood+4) in t.commands.heading.text)
	close_menu()
	assert(t.journal.save(t,'trial'))
	t.journal.restore(t,t.journal.load_slot('trial'))
	assert(t.bag.available_stock().x == wood and w.count('木板') == 1)
	var lot = b.lot(w)
	assert(lot.commit(lot.demolition(lot.parts[0],t.player)) == '')
	assert(w.count('木地板') == 1 and t.bag.available_stock().x == wood)
	print('Trial yard: held part, preview, supply, reload and recovery OK')

func grounds():
	input_key(KEY_TAB)
	choose('地图')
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
	assert(t.hotbar.field_names.count('铁锄')==1 and not t.hotbar.field_names.has(''))
	var auto_item = t.hotbar.field_names[7]
	input_key(KEY_8)
	assert(w.held==auto_item)
	input_key(KEY_1)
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
	assert(not w.held and not t.hotbar.amounts[0] and t.hotbar.field_names[0]=='铁锄')
	t.journal.restore(t,record)
	assert(w.flora.grades(w,'苹果')[2]==1 and w.build.box_grades(chest,'苹果')==[0,0,2])
	visit('旧商街')
	t.present(0)
	assert(t.mystery and t.hotbar.visible and w.build.data.shortcuts[1]=='铁锄')
	input_key(KEY_8)
	assert(w.held==t.hotbar.field_names[7])
	input_key(KEY_1)
	t.present(0)
	assert(w.held=='铁锄' and t.hotbar.selected==0)
	t.return_mountain()
	assert(w.build.box_grades(chest,'苹果')==[0,0,2] and w.market.occupied(w,Vector3i(14,0,12)))
	assert(w.count('铁锄') and w.build.data.trials.size()==w.trials.ENTRIES.size())
	assert(w.build.data.shortcuts[1]=='铁锄' and w.water.pond(Vector3i(-12,0,8)))
	w.advance(1440)
	assert(w.flora.data.cells[Vector3i(-14,0,8)].age>0)
	t.journal.restore(t,t.first_day)
	assert(not w.items and not w.build.data.has('trials'))
	print('Shrine field sites: routes, menus, protected plots, supplies, crops, fish, shortcuts and journal OK')

func tool_slots():
	w.give('石斧',2)
	w.give('原木',99)
	var old = w.snapshot()
	old.erase('selected_tools')
	old.erase('instances')
	old.durability = {'石斧':{0:0,1:23}}
	w.restore(old)
	assert(w.uses('石斧',0)==0 and w.uses('石斧',1)==23)
	old.durability = {'石斧':1}
	w.restore(old)
	assert(w.uses('石斧',0)==1 and w.uses('石斧',1)==60)
	input_key(KEY_I)
	var cards = t.commands.grid.cards
	assert(cards.size()==3 and cards['物料　原木 ×99'].count==99)
	assert(cards['工具　石斧 #1 · 耐久 1 / 60'].count==1)
	choose('石斧 #2')
	assert(w.held=='石斧' and w.use_tool('斧') and w.uses('石斧',1)==59 and w.uses('石斧',0)==1)
	var saved = w.snapshot()
	w.restore(saved)
	assert(w.selected('石斧')==1 and w.uses('石斧')==59)
	w.ui.equip(w,'石斧',0)
	assert(w.use_tool('斧') and w.uses('石斧',0)==0 and w.count('石斧')==2)
	w.give('石斧')
	assert(w.count('石斧')==3 and w.uses('石斧',2)==60)
	input_key(KEY_F12)
	choose('修理工作台')
	choose('修理 石斧 #1')
	assert(w.uses('石斧',0)==60 and w.uses('石斧',1)==59)
	close_menu()
	var k = preload('res://tests/industry_life.gd').new()._yard(w)+Vector3i.LEFT
	w.give('箪笥')
	w.build.place(w,k,'箪笥')
	w.ui.equip(w,'石斧',1)
	w.build._storage(w,k)
	choose('存入石斧 #1 · 耐久 60/60')
	assert(w.selected('石斧')==0 and w.uses('石斧')==59)
	choose('存入石斧 #1 · 耐久 59/60')
	assert(w.count('石斧')==1 and w.uses('石斧')==60)
	choose('取回石斧 #2 · 耐久 59/60')
	close_menu()
	assert(w.count('石斧')==2 and w.uses('石斧',1)==59)
	assert(w.take('石斧') and w.count('石斧')==1 and w.uses('石斧')==59)
	w.give('驮袋')
	for animal in w.beasts.data.herd.values():
		if animal.kind!='马': continue
		w.beasts._cargo(w,animal)
		choose('装上石斧 · 耐久 59/60')
		assert(not w.count('石斧'))
		choose('卸下石斧 · 耐久 59/60')
		close_menu()
		assert(w.count('石斧')==1 and w.uses('石斧')==59)
		break

func settlement_edges():
	var item = '稻束'
	var plain = w.count(item)+2
	w.give(item,2)
	w.give(item,3,1)
	w.give(item,2,2)
	w.held = item
	var revision = w.inventory_revision
	var cash = t.story.errands.cash
	var credit = func(delta): t.story.errands.cash += delta
	assert(not w.exchange({item:2,'清水':w.count('清水')+1},{'木板':3},20,credit))
	assert(not w.exchange({item:2},{'木板':-1},20,credit))
	assert(not w.exchange({item:2},{},-cash-1,credit))
	assert(not w.pay({item:-1}) and not w.pay({item:1.5}))
	assert(w.inventory_revision==revision and t.story.errands.cash==cash)
	assert(w.flora.grades(w,item)==[plain,3,2] and w.held==item)
	assert(w.exchange({item:4},{},20,credit))
	assert(w.flora.grades(w,item)==[plain,1,0] and t.story.errands.cash==cash+20)
	assert(w.take(item,plain+1) and not w.held and not w.flora.data.quality.has(item))
	var first = t.journal.capture(t)
	for split in [false,true]:
		if split: t.journal.restore(t,first)
		t.minutes = 1420.
		w.climate_day = 0
		w.current_season = '冬'
		w.food = .4
		w.energy = 0.
		w.effect('保暖',10)
		if split:
			for i in 4: t.advance(10.)
		else: w.advance(40.)
		assert(t.minutes==1460. and w.food==0. and is_equal_approx(w.energy,1.65))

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
	t.journal.restore(t,t.first_day.duplicate(true))
	settlement_edges()
	t.journal.restore(t,t.first_day.duplicate(true))
	tool_slots()
	t.journal.restore(t,t.first_day.duplicate(true))
	check_remapping()
	t.journal.restore(t,t.first_day.duplicate(true))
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
	await field_actions()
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
	for test in [preload('res://tests/mountain_lot.gd'),preload('res://tests/build_depth.gd')]:
		close_menu()
		t.journal.restore(t,t.first_day.duplicate(true))
		test.new().run(w)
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
