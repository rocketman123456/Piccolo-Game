extends RefCounted

# One active layer. Key codes are the command IDs understood by the gameplay models.
const Bag = preload('res://bag.gd')
const Cabin = preload('res://cabin.gd')
const Bindings = preload('res://core/input/bindings.gd')
const LT = Bindings.LT
const RT = Bindings.RT
const KEYS = {KEY_F:&'interact',KEY_1:&'interact',KEY_2:&'confirm',KEY_ESCAPE:&'cancel'}
const TODAY = -5
const NOTEBOOK = -6
const PICK_TOOL = -7
const CRAFT = -8
const RETURN_TITLE = -9
const QUALITY = -10

const SORT = -1
const SALE = -3
const TRANSFER = -4
var titles = {}
var shortcuts = {}
var buttons = {}
var primary = ''
var support = ''
var basics = ''
var gamepad = false
var job = ''
var subject := ''
var resource = -1
var tool = -1
var reason = ''

func label(action: StringName,pad: bool) -> String:
	return Bindings.label(action,pad)

func binding(action: StringName) -> String:
	return label(action,gamepad)

func add(code: int, title: String, button = -1,action: StringName = &''):
	titles[code] = title
	if button >= 0: buttons[button] = code
	if gamepad and button >= 0: action = Bindings.PAD_ACTIONS[button]
	elif not gamepad and not action: action = KEYS.get(code,&'')
	shortcuts[code] = binding(action) if action else ''

func hint(code: int) -> String:
	return (shortcuts[code]+'  ' if shortcuts[code] else '')+titles[code]

func resolve(town):
	titles.clear()
	buttons.clear()
	shortcuts.clear()
	primary = ''
	support = ''
	basics = ''
	gamepad = town.pad.active
	job = ''
	resource = -1
	tool = -1
	reason = ''
	if town.session.pending.is_valid():
		add(KEY_ESCAPE,'中断动作',JOY_BUTTON_B)
		support = hint(KEY_ESCAPE)
		return
	if town.pack.visible:
		inventory(town.pack)
		return
	if town.wild:
		if town.mystery: _district(town)
		else: town.wild.ui.resolve(town.wild,self)
		return
	if town.precinct.active and not town.cabin.editing:
		var place = town.precinct.nearby()
		var on_site = town.cabin.lot_bounds.has_point(town.player)
		var house = town.cabin.hint(town.player)
		if house and place in ['','正殿','正门']:
			job = 'house'
			add(KEY_F,house,JOY_BUTTON_A)
			primary = hint(KEY_F)
		elif place:
			var action = place
			if place == '供奉板': action = town.shrine.hint()
			elif place == '松风坪': action += ' · 野餐料理'
			elif place == '月见台': action += ' · 眺望四方'
			add(KEY_F,action,JOY_BUTTON_A)
			primary = hint(KEY_F)
		add(KEY_M,'殿内步行路引' if town.precinct.inside else '神社地图与路引',JOY_BUTTON_LEFT_STICK)
		if on_site:
			add(KEY_B,'改建神社',JOY_BUTTON_X)
			housing(town.cabin)
		add(CRAFT,'配方簿 · 制作与烹饪')
		add(KEY_I,'随身背包',JOY_BUTTON_Y)
		add(KEY_F5,'保存与读取')
		support = hint(KEY_M)+('　'+hint(KEY_B) if on_site else '')
		basics = Bindings.movement(gamepad)+' 移动　'+('' if gamepad else binding(&'run')+' 跑步　')+binding(&'notebook')+' 操作'
		return
	if town.cabin.editing:
		if town.hotbar.stage:
			var tools = town.hotbar.stage == 1
			var furniture = not tools and town.hotbar.tool == Cabin.FURNISH
			add(KEY_F,'选定工具' if tools else ('选定家具' if furniture else '进入施工'),JOY_BUTTON_A)
			primary = hint(KEY_F)
			support = '左右选格 · 上下翻页\n'+('先选下排工具' if tools else ('选择上排家具' if furniture else '再选上排构件'))
			basics = binding(&'notebook')+' 更多操作'
			if not tools: basics += '   '+binding(&'cancel')+' 返回工具'
			if tools and not town.cabin.demolishing: add(KEY_I,'整理构件 · 分类 / 换位')
			add(KEY_B,'确认改建')
			if town.cabin.history: add(KEY_Z,'撤销')
			if town.cabin.redo: add(KEY_Y,'重做')
			add(KEY_ESCAPE,'放弃本轮改建')
		else:
			construction(town.cabin)
			if not gamepad: shortcuts[KEY_B] = binding(&'confirm')
		housing(town.cabin)
		shortcuts[KEY_ESCAPE] = ''
		return
	if town.street_visit:
		if town.story.text or town.story.calendar:
			street(town.story,town.player)
			return
		if not town.session.preparing:
			add(KEY_TAB,'全局大地图　·　切换地区',JOY_BUTTON_BACK)
			add(KEY_M,'街区地图　·　步行导航',JOY_BUTTON_LEFT_STICK,&'map')
		add(KEY_R,'恢复晴天' if town.night_rain else '预览雨夜',-1,&'toggle_weather')
		add(KEY_F3,'开启配乐' if town.music.muted else '关闭配乐')
		add(QUALITY,'画质设置')
		add(RETURN_TITLE,'返回春日手帐')
		if town.session.preparing: add(KEY_ESCAPE,'取消交互',JOY_BUTTON_B)
		else: street(town.story,town.player)
		basics = Bindings.movement(gamepad)+' 移动　'+Bindings.pair(&'rotate_left',&'rotate_right',gamepad)+' 转镜头　'+binding(&'notebook')+' 手帐与全图'
		if shortcuts[KEY_R]: basics += '　'+hint(KEY_R)
		if gamepad and KEY_TAB in titles: basics += '　'+binding(&'switch_area')+' 全图'
		return
	if town.session.preparing:
		add(KEY_ESCAPE,'取消交互',JOY_BUTTON_B)
		add(KEY_TAB,'切换试玩',JOY_BUTTON_BACK)
		support = hint(KEY_ESCAPE)
		return
	if town.mystery: street(town.story,town.player)
	else: outdoors(town)
	if not town.mystery or not town.story.text:
		add(TODAY,'今日概览 · 追踪 / 天气 / 日结')
		add(KEY_M,'区域地图与全局大地图',JOY_BUTTON_LEFT_STICK)
		add(KEY_N,'经营 · 商店、订单与村民')
		add(NOTEBOOK,'调查手册 · 线索与回访')
		if not town.mystery:
			add(CRAFT,'配方簿 · 制作与烹饪')
			add(KEY_J,'北山日历 · 睡眠、等待与时速')
			add(KEY_U,'农田 · 施肥、扩建与设施')
	add(KEY_F5,'保存与读取')
	add(KEY_TAB,'切换试玩',JOY_BUTTON_BACK)
	add(KEY_F3,'开启配乐' if town.music.muted else '关闭配乐')
	basics = Bindings.pair(&'rotate_left',&'rotate_right',gamepad)+' 转镜头   '+binding(&'notebook')+' 操作'
	if not town.mystery or not town.story.text:
		basics = Bindings.movement(gamepad)+' 移动   按住 '+binding(&'run')+' 跑步'+'\n'+basics
	if not town.mystery: basics += '   '+(Bindings.pair(&'previous_item',&'next_item',true)+' 换物' if gamepad else '滚轮换物')

func housing(c,on_site = true):
	if on_site:
		add(Cabin.HOUSE,'整屋落成 · 带门窗和屋顶')
		add(Cabin.FURNISH,'摆家具')
	var next = (c.wall_view+1)%Cabin.WALL_VIEWS.size()
	add(Cabin.WALL_VIEW,'住宅视角 · '+Cabin.WALL_VIEWS[c.wall_view]+' → '+Cabin.WALL_VIEWS[next])

func outdoors(town):
	var bag = town.bag
	var p = town.player
	var aimed = town.farm.has_selection(p)
	var house = '' if aimed else town.cabin.hint(p)
	var landing = town.cabin.ramp and town.cabin.ramp.progress(p) > .5
	var pack_title = '随身背包'
	var info = ''
	if not aimed and (p.distance_squared_to(town.shrine.GATE) < .85 or town.shrine.near(p)):
		job = 'gate'
		add(KEY_F,'进入神社 · 登山口',JOY_BUTTON_A)
		info = '南麓山门 → 正殿 → 山顶'
	elif not aimed and town.life.crafting.near(town):
		job = 'craft'
		add(KEY_F,'工作台 · 配方簿',JOY_BUTTON_A)
		info = town.life.crafting.title()
	elif not aimed and p.y >= 3 and town.life.kitchen.near_ferment(town):
		job = 'ferment'
		add(KEY_F,'发酵缸 · 投料与领取',JOY_BUTTON_A)
	elif house:
		job = 'house'
		add(KEY_F,house,JOY_BUTTON_A)
	else:
		resource = -1 if aimed else town.supplies.nearby(p)
		if not aimed and resource < 0: resource = town.supplies.root_nearby(p)
		job = 'gather' if resource >= 0 else town.farm.action(p)
		var kind = town.supplies.type_at(resource) if resource >= 0 else -1
		tool = Bag.GATHER_TOOLS[kind] if resource >= 0 else Bag.REQUIRED.get(job,-1)
		if job == 'sow': tool = bag.seed_choice
		if tool >= 0:
			reason = bag.requirement(job,kind,tool) if resource >= 0 else bag.requirement(job)
			info = Bag.NAMES[tool]+(' × %d' % bag.carried.available(tool) if job == 'sow' else '  耐久 %d/%d' % [bag.items[tool],Bag.USES])
		if reason and resource >= 0: pack_title = '查看'+Bag.NAMES[tool]
		elif job and not reason:
			var title = town.supplies.title(resource) if resource >= 0 else town.farm.hint(p)
			add(KEY_F,title,JOY_BUTTON_A)
		if job == 'chest': info = '存取作物 · 出售' if town.farm.chest_at(p) == bag.shipping else '存取物品 · 整理'
	# A specific target wins over the surrounding plot, including at its edge.
	var on_site = Cabin.SITE_BOUNDS.has_point(p)
	if on_site and not job:
		job = 'site'
		var empty = town.cabin.parts.is_empty()
		var title = '开始建造' if empty else '改建房屋'
		if landing: title = '铺设梯口平台'
		add(KEY_F,title,JOY_BUTTON_A)
		buttons[JOY_BUTTON_X] = KEY_F
		shortcuts[KEY_F] = Bindings.pair(&'interact',&'build',true,' / ') if gamepad else binding(&'interact')
		info = '宅地 · 先铺地板，再搭墙' if empty else '宅地 · 第 %d 层' % (town.cabin.storey+1)
		if landing: info = '梯口 · 自动对准上层出口'
	elif on_site:
		add(KEY_B,'开始建造' if town.cabin.parts.is_empty() else '改建房屋',JOY_BUTTON_X)
	if on_site or town.cabin.parts: housing(town.cabin,on_site)
	add(KEY_I,pack_title,JOY_BUTTON_Y)
	if KEY_F in titles: primary = hint(KEY_F)
	elif reason and resource < 0:
		primary = reason
		buttons[JOY_BUTTON_A] = KEY_F
	elif reason:
		if not gamepad: shortcuts[KEY_I] = binding(&'interact')
		primary = hint(KEY_I)
	if info: support = info+'\n'
	if reason and resource >= 0: support += reason
	elif tool >= 0 and resource < 0: support += '左右选格 · 上下翻页'
	elif job == 'site' and landing: support += '先选工具，再选构件'
	elif job == 'house' and on_site: support += hint(KEY_B)
	elif job and job != 'site': support += hint(KEY_I)
	if on_site and job in ['site','house'] and not landing:
		if support and not support.ends_with('\n'): support += '\n'
		if town.cabin.parts: support += binding(&'notebook')+' 摆家具 / 住宅视角' if gamepad else binding(&'furnish')+' 摆家具 · '+binding(&'wall_view')+' 住宅视角'
		else: support += binding(&'notebook' if gamepad else &'place_house')+' 整屋落成 · 一次建好'
	if on_site and job in ['site','house'] and town.cabin.parts:
		add(KEY_X,'拆除模式',JOY_BUTTON_RIGHT_STICK)
		support += '\n'+hint(KEY_X)
	if job in ['hoe','sow','water','harvest','inspect','fertilize']:
		support += '\n'+binding(&'aim' if gamepad else &'run')+' + 方向键选地'+('' if gamepad else ' · 左键点田地')
		if tool >= 0 and not reason: support += '\n按住'+binding(&'interact')+'连作'
	if reason and job == 'sow' and bag.selected in Bag.SEEDS: support += '\n经营 → 田中种苗店购种'

func _district(town):
	if town.session.preparing:
		add(KEY_ESCAPE,'取消交互',JOY_BUTTON_B)
		support = hint(KEY_ESCAPE)
		return
	street(town.story,town.player,true)
	if town.story.text or town.story.calendar: return
	var shop = town.wild.market.shop_name(town.wild)
	if shop and not subject:
		job = 'shop'
		add(KEY_F,shop+' · 交易',JOY_BUTTON_A)
		primary = hint(KEY_F)
	add(KEY_M,'街区地图',JOY_BUTTON_LEFT_STICK,&'map')
	add(KEY_TAB,'全局大地图',JOY_BUTTON_BACK)
	add(KEY_I,'随身物品',JOY_BUTTON_Y,&'inventory')
	add(KEY_F5,'保存与读取',-1,&'save_menu')
	basics = hint(KEY_M)+'　'+(hint(KEY_TAB) if gamepad else hint(KEY_I))+'\n'+binding(&'notebook')+' 手帐、委托与全图'

func street(story,p: Vector2,has_inventory := false):
	if story.calendar:
		add(KEY_J,'收起日历',JOY_BUTTON_Y,&'calendar')
		support = hint(KEY_J)+' / '+binding(&'cancel')
		return
	if story.choice:
		var meeting = story.state == 'meeting'
		add(KEY_1,'认出钥匙' if meeting else '问源叔',JOY_BUTTON_A)
		add(KEY_2,'追问传闻' if meeting else '问秋',JOY_BUTTON_X)
		primary = hint(KEY_1)+'    '+hint(KEY_2)
	else:
		subject = '' if story.text else story.target(p)
		if story.text or subject:
			var action = '与%s交谈' % subject if subject in story.NAMES or subject in story.neighbors.NAMES else '调查'+subject
			add(KEY_F,'继续' if story.text else action,JOY_BUTTON_A)
			primary = hint(KEY_F)
	add(KEY_J,'奈绪日历',-1 if has_inventory and not story.text else JOY_BUTTON_Y,&'calendar')
	support = binding(&'notebook')+' 日历' if gamepad and has_inventory and not story.text else hint(KEY_J)
	if not story.text:
		add(KEY_T,'等待下一时段',JOY_BUTTON_X,&'street_wait')
		support += '\n'+hint(KEY_T)

func construction(c):
	var camera = Bindings.pair(&'rotate_left',&'rotate_right',gamepad)+' 转镜头'
	var menu = binding(&'notebook')
	var aim = '方向键 / '+Bindings.movement(true) if gamepad else '方向键 / 鼠标'
	var done = binding(&'confirm')+' 完工' if not gamepad else ''
	if c.demolishing:
		if not c.reason:
			add(KEY_F,'拆除'+Cabin.NAMES[c.removal.kind],JOY_BUTTON_A)
			primary = hint(KEY_F)
		add(PICK_TOOL,'选工具',JOY_BUTTON_X)
		add(KEY_B,'确认改建',JOY_BUTTON_Y)
		if c.level < Cabin.LEVELS-1: add(KEY_PAGEUP,'上一层')
		if c.level > 0: add(KEY_PAGEDOWN,'下一层')
		if c.history: add(KEY_Z,'撤销',JOY_BUTTON_RIGHT_STICK)
		if c.redo: add(KEY_Y,'重做')
		add(KEY_ESCAPE,'放弃本轮改建')
		support = (c.reason if c.reason else '橙色高亮 · 整件拆除')+'\n'+binding(&'build' if gamepad else &'cancel')+' 选工具   '+hint(KEY_B)
		if not gamepad: shortcuts[PICK_TOOL] = binding(&'cancel')
		if c.history: support += '\n'+hint(KEY_Z)
		if c.redo: support += ('   ' if c.history else '\n')+(binding(&'notebook')+' 重做' if gamepad else hint(KEY_Y))
		if gamepad: basics = aim+' 选构件\n'+Bindings.pair(&'previous_item',&'next_item',true)+' 换层   '+camera+'\n'+menu+' 放弃本轮改建'
		else: basics = '方向键选构件   '+camera+'\n左键 拆除   '+binding(&'cancel')+' 切回建造\n'+menu+' 换层 / 撤销   '+done
		return
	if not c.reason:
		add(KEY_F,c.action_title(),JOY_BUTTON_A)
		primary = hint(KEY_F)
	add(KEY_R,'旋转',JOY_BUTTON_X,&'rotate_piece')
	add(PICK_TOOL,'选工具',JOY_BUTTON_Y)
	if not gamepad: shortcuts[PICK_TOOL] = binding(&'cancel')
	add(KEY_B,'确认改建')
	support = hint(KEY_R)+'   '+hint(PICK_TOOL)
	if c.tool != Cabin.HOUSE and c.kind in Cabin.FINISHES:
		add(KEY_H,'切换材质',-1 if c.kind == Cabin.WINDOW else RT)
		support += '   '+(binding(&'notebook')+' 换材质' if gamepad and c.kind == Cabin.WINDOW else hint(KEY_H))
	if not c.tool and c.kind in [Cabin.STAIRS,Cabin.BOARD,Cabin.WALL,Cabin.WINDOW,Cabin.ROOF]:
		buttons[JOY_BUTTON_RIGHT_STICK] = KEY_COMMA
		support += '\n'+(binding(&'adjust_width') if gamepad else Bindings.pair(&'decrease',&'increase',false,' / '))+' 调宽'
		if c.kind == Cabin.STAIRS:
			buttons[JOY_BUTTON_LEFT_STICK] = KEY_MINUS
			if gamepad: support += '   '+binding(&'map')+' 缩窄'
		elif c.kind != Cabin.WALL:
			buttons[JOY_BUTTON_LEFT_STICK] = KEY_PERIOD
			support += '   '+(binding(&'map') if gamepad else Bindings.pair(&'shorten',&'lengthen',false,' / '))+(' 调高' if c.kind == Cabin.WINDOW else ' 调长')
		if c.kind == Cabin.WINDOW:
			buttons[RT] = KEY_BRACKETRIGHT
			buttons[LT] = KEY_BRACKETLEFT
			support += '\n'+Bindings.pair(&'aim',&'finish',true,' / ')+' 窗台升降' if gamepad else '\n'+binding(&'lower_sill')+' 降低窗台   '+binding(&'raise_sill')+' 抬高窗台'
	if c.tool != Cabin.HOUSE: add(KEY_G,'关闭连铺' if c.repeat else '开启连铺')
	for code in [KEY_0,KEY_N]: add(code,Cabin.TOOLS[code])
	if c.tool == KEY_T: add(KEY_T,'切换户型')
	if c.tool: add(KEY_BACKSPACE,'取消选区 · 单件放置')
	if c.level < Cabin.LEVELS-1: add(KEY_PAGEUP,'上一层')
	if c.level > 0: add(KEY_PAGEDOWN,'下一层')
	if c.history: add(KEY_Z,'撤销')
	if c.redo: add(KEY_Y,'重做')
	add(KEY_ESCAPE,'放弃本轮改建')
	basics = aim
	basics += ' 连铺' if c.repeat else ' 定位'
	if c.reason: support = '受阻 · '+c.reason+'\n'+support
	if gamepad:
		basics += '\n'+binding(&'cancel')+' 选工具   '+camera+'\n'+menu+' 换层 / 确认 / 放弃'
	else:
		basics += '   '+camera+'\n左键 / '+binding(&'interact')+' 操作   右键 旋转\n'+menu+' 更多操作   '+done

func inventory(pack):
	var moving = pack.moving >= 0
	var transfer = not pack.transfer.disabled
	if not moving:
		if not pack.use.disabled: add(KEY_F,'选用构件' if pack.editing else '手持',-1 if transfer else JOY_BUTTON_A)
		if transfer:
			add(TRANSFER,pack.transfer.text,JOY_BUTTON_A)
			if not gamepad:
				shortcuts[TRANSFER] = binding(&'confirm')
				shortcuts[KEY_F] = ''
			add(KEY_X,pack.all.text,JOY_BUTTON_X)
			add(KEY_Z,'取回一个' if pack.cursor >= pack.PAGE else '放入一个')
		add(SORT,'重置构件顺序' if pack.editing else '整理当前栏 · '+pack.sort_label())
		add(KEY_C,'切换分类')
		if not pack.editing:
			add(KEY_O,'切换排序依据')
			if not pack.split.disabled: add(KEY_S,'拆分物品 × %d' % int(pack.amount.value))
			if not pack.lock.disabled: add(KEY_L,'解锁' if pack.stack_at(pack.cursor).locked else '锁定')
			if pack.chest:
				add(KEY_G,'存入同类')
				add(KEY_B,'存入建材')
				add(KEY_H,'存入作物')
		if pack.shipping and not pack.sale.disabled: add(SALE,pack.sale.text)
	if not pack.move_button.disabled: add(KEY_M,'完成换位' if moving else '移动 / 换位',JOY_BUTTON_A if moving else (JOY_BUTTON_Y if pack.editing else -1))
	if moving and not gamepad: shortcuts[KEY_M] = binding(&'confirm')
	if pack.chest: add(KEY_T,'切换栏',JOY_BUTTON_Y)
	add(KEY_Q,'上一页')
	add(KEY_E,'下一页')
	add(KEY_ESCAPE,'取消换位' if moving else '关闭',JOY_BUTTON_B)
	support = '方向键选格'
	if pack.adjustable(): support += '    '+Bindings.pair(&'previous_item',&'next_item',true)+' 数量' if gamepad else '    '+Bindings.pair(&'decrease',&'increase',false,' / ')+' 数量   '+binding(&'run')+' 十件'
	for code in [KEY_S,TRANSFER,KEY_Z,KEY_X,KEY_F,KEY_M,KEY_T,KEY_ESCAPE]:
		if shortcuts.get(code,''): support += '    '+hint(code)
	support += '    '+binding(&'notebook')+' 更多操作'
	if SALE in titles: support += ' / 出售'
