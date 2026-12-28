extends RefCounted

# One active layer. Key codes are the command IDs understood by the gameplay models.
const Bag = preload('res://bag.gd')
const Cabin = preload('res://cabin.gd')
# Triggers arrive as axes, outside the physical button ID range.
const LT = JOY_BUTTON_MAX
const RT = JOY_BUTTON_MAX+1
const PAD = {JOY_BUTTON_A:'A',JOY_BUTTON_B:'B',JOY_BUTTON_X:'X',JOY_BUTTON_Y:'Y',JOY_BUTTON_LEFT_STICK:'L3',JOY_BUTTON_RIGHT_STICK:'R3',JOY_BUTTON_BACK:'Back',JOY_BUTTON_DPAD_UP:'方向键↑',JOY_BUTTON_DPAD_DOWN:'方向键↓',JOY_BUTTON_START:'Start',LT:'LT',RT:'RT'}
const TODAY = -5
const NOTEBOOK = -6
const PICK_TOOL = -7
const KEYS = {KEY_F:'空格',KEY_1:'空格',KEY_2:'Enter',KEY_ESCAPE:'Esc'}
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

func add(code: int, title: String, button = -1):
	titles[code] = title
	if button >= 0: buttons[button] = code
	if gamepad: shortcuts[code] = PAD.get(button,'')
	else: shortcuts[code] = KEYS.get(code,'')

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
	if town.cabin.editing:
		if town.hotbar.stage:
			var tools = town.hotbar.stage == 1
			add(KEY_F,'选定工具' if tools else '进入施工',JOY_BUTTON_A)
			primary = hint(KEY_F)
			support = '左右选格 · 上下翻页\n'+('先选下排工具' if tools else '再选上排构件')
			basics = 'Start 更多操作' if gamepad else 'Tab 更多操作'
			if not tools: basics += '   '+('B' if gamepad else 'Esc')+' 返回工具'
			if tools and not town.cabin.demolishing: add(KEY_I,'整理构件 · 分类 / 换位')
			add(KEY_B,'确认改建')
			add(KEY_ESCAPE,'放弃本轮改建')
		else:
			construction(town.cabin)
			if not gamepad: shortcuts[KEY_B] = 'Enter'
		shortcuts[KEY_ESCAPE] = ''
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
			add(KEY_J,'北山日历 · 睡眠、等待与时速')
			add(KEY_U,'农田 · 施肥、扩建与设施')
	add(KEY_F5,'保存与读取')
	add(KEY_TAB,'切换试玩',JOY_BUTTON_BACK)
	add(KEY_F3,'开启配乐' if town.music.muted else '关闭配乐')
	if town.development: town.development.commands(self)
	basics = '右摇杆 转镜头' if gamepad else 'Q/E 转镜头   Tab 操作'
	if not town.mystery or not town.story.text:
		basics = ('左摇杆 移动   按住 B 跑步' if gamepad else 'WASD 移动   按住 Shift 跑步')+'\n'+basics
	if not town.mystery: basics += '   '+('LB/RB 换物' if gamepad else '滚轮换物')

func outdoors(town):
	var bag = town.bag
	var p = town.player
	var aimed = town.farm.has_selection(p)
	var house = '' if aimed else town.cabin.hint(p)
	var landing = town.cabin.ramp and town.cabin.ramp.progress(p) > .5
	var pack_title = '随身背包'
	var info = ''
	if not aimed and town.development and town.development.near(p):
		job = 'debug'
		add(KEY_F,'调试台',JOY_BUTTON_A)
		info = '领取物资 · 修复工具 · 推进时间'
	elif house:
		job = 'house'
		add(KEY_F,house,JOY_BUTTON_A)
	else:
		resource = -1 if aimed else town.supplies.nearby(p)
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
		shortcuts[KEY_F] = 'A / X' if gamepad else '空格'
		info = '宅地 · 先铺地板，再搭墙' if empty else '宅地 · 第 %d 层' % (town.cabin.storey+1)
		if landing: info = '梯口 · 自动对准上层出口'
	elif on_site:
		add(KEY_B,'开始建造' if town.cabin.parts.is_empty() else '改建房屋',JOY_BUTTON_X)
	add(KEY_I,pack_title,JOY_BUTTON_Y)
	if KEY_F in titles: primary = hint(KEY_F)
	elif reason and resource < 0:
		primary = reason
		buttons[JOY_BUTTON_A] = KEY_F
	elif reason:
		if not gamepad: shortcuts[KEY_I] = '空格'
		primary = hint(KEY_I)
	if info: support = info+'\n'
	if reason and resource >= 0: support += reason
	elif tool >= 0 and resource < 0: support += '左右选格 · 上下翻页'
	elif job == 'site': support += '先选工具，再选构件'
	elif job == 'house' and on_site: support += hint(KEY_B)
	elif job: support += hint(KEY_I)
	if on_site and job in ['site','house'] and town.cabin.parts:
		add(KEY_X,'拆除模式',JOY_BUTTON_RIGHT_STICK)
		support += '\n'+hint(KEY_X)
	if job in ['hoe','sow','water','harvest','inspect','fertilize']:
		support += '\n'+('LT + 方向键选地' if gamepad else 'Shift + 方向键选地 · 左键点田地')
		if tool >= 0 and not reason: support += '\n按住 A 连作' if gamepad else '\n按住空格连作'
	if reason and job == 'sow' and bag.selected in Bag.SEEDS: support += '\n经营 → 田中种苗店购种'

func street(story,p: Vector2):
	if story.choice:
		var meeting = story.state == 'meeting'
		add(KEY_1,'认出钥匙' if meeting else '问源叔',JOY_BUTTON_A)
		add(KEY_2,'追问传闻' if meeting else '问秋',JOY_BUTTON_X)
		primary = hint(KEY_1)+'    '+hint(KEY_2)
	else:
		subject = '' if story.text else story.target(p)
		if story.text or subject:
			add(KEY_F,'继续' if story.text else ('调查钢琴' if subject == '钢琴' else '与%s交谈' % subject),JOY_BUTTON_A)
			primary = hint(KEY_F)
	add(KEY_J,'收起日历' if story.calendar else '奈绪日历',JOY_BUTTON_Y)
	support = hint(KEY_J)
	if story.calendar and gamepad: support += ' / B'
	if not story.text:
		add(KEY_T,'等待下一时段',JOY_BUTTON_X)
		support += '\n'+hint(KEY_T)

func construction(c):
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
		support = (c.reason if c.reason else '橙色高亮 · 整件拆除')+'\n'+('X' if gamepad else 'Esc')+' 选工具   '+hint(KEY_B)
		if not gamepad: shortcuts[PICK_TOOL] = 'Esc'
		if c.history: support += '\n'+hint(KEY_Z)
		if c.redo: support += ('   ' if c.history else '\n')+('Start 重做' if gamepad else hint(KEY_Y))
		basics = '方向键 / 左摇杆 选构件\nLB/RB 换层   右摇杆 转镜头\nStart 放弃本轮改建' if gamepad else '方向键选构件   Q/E 转镜头\n左键 拆除   Esc 切回建造\nTab 换层 / 撤销   Enter 完工'
		return
	if not c.reason:
		add(KEY_F,c.action_title(),JOY_BUTTON_A)
		primary = hint(KEY_F)
	add(KEY_R,'旋转',JOY_BUTTON_X)
	add(PICK_TOOL,'选工具',JOY_BUTTON_Y)
	if not gamepad: shortcuts[PICK_TOOL] = 'Esc'
	add(KEY_B,'确认改建')
	support = hint(KEY_R)+'   '+hint(PICK_TOOL)
	if c.kind in Cabin.FINISHES:
		add(KEY_H,'切换材质',-1 if c.kind == Cabin.WINDOW else RT)
		support += '   '+('Start 换材质' if gamepad and c.kind == Cabin.WINDOW else hint(KEY_H))
	if not c.tool and c.kind in [Cabin.STAIRS,Cabin.BOARD,Cabin.WALL,Cabin.WINDOW,Cabin.ROOF]:
		buttons[JOY_BUTTON_RIGHT_STICK] = KEY_COMMA
		support += '\nR3 调宽' if gamepad else '\n- / = 调宽'
		if c.kind == Cabin.STAIRS:
			buttons[JOY_BUTTON_LEFT_STICK] = KEY_MINUS
			if gamepad: support += '   L3 缩窄'
		elif c.kind != Cabin.WALL:
			buttons[JOY_BUTTON_LEFT_STICK] = KEY_PERIOD
			support += ('   L3' if gamepad else '   [ / ]')+(' 调高' if c.kind == Cabin.WINDOW else ' 调长')
		if c.kind == Cabin.WINDOW:
			buttons[RT] = KEY_BRACKETRIGHT
			buttons[LT] = KEY_BRACKETLEFT
			support += '\nLT / RT 窗台升降' if gamepad else '\nPgDn / PgUp 窗台升降'
	add(KEY_G,'关闭连铺' if c.repeat else '开启连铺')
	for code in [KEY_0,KEY_N]: add(code,Cabin.TOOLS[code])
	if c.tool == KEY_T: add(KEY_T,'切换户型')
	if c.tool: add(KEY_BACKSPACE,'取消选区 · 单件放置')
	if c.level < Cabin.LEVELS-1: add(KEY_PAGEUP,'上一层')
	if c.level > 0: add(KEY_PAGEDOWN,'下一层')
	if c.history: add(KEY_Z,'撤销')
	if c.redo: add(KEY_Y,'重做')
	add(KEY_ESCAPE,'放弃本轮改建')
	basics = '方向键 / 左摇杆' if gamepad else '方向键 / 鼠标'
	basics += ' 连铺' if c.repeat else ' 定位'
	if c.reason: support = '受阻 · '+c.reason+'\n'+support
	if gamepad:
		basics += '\nB 选工具   右摇杆 转镜头\nStart 换层 / 确认 / 放弃'
	else:
		basics += '   Q/E 转镜头\n左键 / 空格 操作   右键 旋转\nTab 更多操作   Enter 完工'

func inventory(pack):
	var moving = pack.moving >= 0
	var transfer = not pack.transfer.disabled
	if not moving:
		if not pack.use.disabled: add(KEY_F,'选用构件' if pack.editing else '手持',-1 if transfer else JOY_BUTTON_A)
		if transfer:
			add(TRANSFER,pack.transfer.text,JOY_BUTTON_A)
			if not gamepad:
				shortcuts[TRANSFER] = 'Enter'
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
	if moving and not gamepad: shortcuts[KEY_M] = 'Enter'
	if pack.chest: add(KEY_T,'切换栏',JOY_BUTTON_Y)
	add(KEY_Q,'上一页')
	add(KEY_E,'下一页')
	add(KEY_ESCAPE,'取消换位' if moving else '关闭',JOY_BUTTON_B)
	support = '方向键选格'
	if pack.adjustable(): support += '    LB/RB 数量' if gamepad else '    − / = 数量   Shift 十件'
	for code in [KEY_S,TRANSFER,KEY_Z,KEY_X,KEY_F,KEY_M,KEY_T,KEY_ESCAPE]:
		if shortcuts.get(code,''): support += '    '+hint(code)
	support += '    '+('Start' if gamepad else 'Tab')+' 更多操作'
	if SALE in titles: support += ' / 出售'
