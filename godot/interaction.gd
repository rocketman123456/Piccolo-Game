extends RefCounted

# One active layer. Key codes are the command IDs understood by the gameplay models.
const Bag = preload('res://bag.gd')
const Cabin = preload('res://cabin.gd')
# Triggers arrive as axes, outside the physical button ID range.
const LT = JOY_BUTTON_MAX
const RT = JOY_BUTTON_MAX+1
const PAD = {JOY_BUTTON_A:'A',JOY_BUTTON_B:'B',JOY_BUTTON_X:'X',JOY_BUTTON_Y:'Y',JOY_BUTTON_LEFT_STICK:'L3',JOY_BUTTON_RIGHT_STICK:'R3',JOY_BUTTON_BACK:'Back',JOY_BUTTON_DPAD_UP:'方向键↑',JOY_BUTTON_DPAD_DOWN:'方向键↓',JOY_BUTTON_START:'Start',LT:'LT',RT:'RT'}
const KEYS = {KEY_COMMA:',',KEY_PERIOD:'.',KEY_MINUS:'-',KEY_BRACKETLEFT:'[',KEY_BRACKETRIGHT:']',KEY_PAGEUP:'PgUp',KEY_PAGEDOWN:'PgDn',KEY_ESCAPE:'Esc',KEY_TAB:'Tab',KEY_ENTER:'Enter'}
const SORT = -1
const REFILL = -2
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
var resource = -1
var tool = -1
var reason = ''

func add(code: int, title: String, button = -1):
	titles[code] = title
	if button >= 0: buttons[button] = code
	if gamepad: shortcuts[code] = PAD.get(button,'')
	elif code > 0: shortcuts[code] = KEYS[code] if code in KEYS else OS.get_keycode_string(code)
	else: shortcuts[code] = ''

func hint(code: int) -> String:
	return shortcuts[code]+'  '+titles[code]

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
	if town.pending.is_valid():
		add(KEY_ESCAPE,'中断动作',JOY_BUTTON_B)
		support = hint(KEY_ESCAPE)
		return
	if town.pack.visible:
		inventory(town.pack)
		return
	if town.cabin.editing:
		construction(town.cabin)
		return
	if town.mystery: street(town.story,town.player)
	else: outdoors(town)
	if not town.mystery or not town.story.text:
		add(KEY_M,'区域地图与全局大地图',JOY_BUTTON_LEFT_STICK)
	add(KEY_TAB,'切换试玩',JOY_BUTTON_BACK)
	if town.development: town.development.commands(self)
	basics = '右摇杆 转镜头' if gamepad else 'Q / E 转镜头'
	if not town.mystery or not town.story.text:
		basics = ('左摇杆 移动   按住 B 跑步' if gamepad else 'WASD 移动   按住 Shift 跑步')+'\n'+basics
	if not town.mystery: basics += '   '+('LB/RB 换物' if gamepad else '1–8 换物')

func outdoors(town):
	var bag = town.bag
	var p = town.player
	var house = town.cabin.hint(p)
	var landing = town.cabin.ramp and town.cabin.ramp.progress(p) > .5
	var pack_title = '随身背包'
	var info = ''
	if house:
		job = 'house'
		add(KEY_F,house,JOY_BUTTON_A)
	else:
		resource = town.supplies.nearby(p)
		job = 'gather' if resource >= 0 else town.farm.action(p)
		tool = Bag.GATHER_TOOLS[resource] if resource >= 0 else Bag.REQUIRED.get(job,-1)
		if job == 'sow': tool = bag.seed_choice
		if tool >= 0:
			reason = bag.requirement(job,resource,tool)
			info = Bag.NAMES[tool]+(' × %d' % bag.items[tool] if job == 'sow' else '  耐久 %d/%d' % [bag.items[tool],Bag.USES])
		if reason:
			pack_title = '查看种子' if job == 'sow' else '修理'+Bag.NAMES[tool]
		elif job:
			var title = '采集'+Bag.NAMES[Bag.WOOD+resource] if resource >= 0 else town.farm.hint(p)
			if job == 'sow': title = '播'+Bag.NAMES[tool].trim_suffix('种')
			add(KEY_F,title,JOY_BUTTON_A)
		if job == 'chest': info = '存取作物 · 出售 · 补种' if town.farm.chest_at(p) == bag.shipping else '存取物品 · 整理 · 修理'
	# A specific target wins over the surrounding plot, including at its edge.
	if not job and (landing or town.cabin.near_site(p)):
		job = 'site'
		var empty = town.cabin.parts.is_empty()
		var title = '开始建造' if empty else '改建房屋'
		if landing: title = '铺设梯口平台'
		add(KEY_F,title,JOY_BUTTON_A)
		buttons[JOY_BUTTON_X] = KEY_F
		shortcuts[KEY_F] = 'A / X' if gamepad else 'F / B'
		info = '宅地 · 先铺地板，再搭墙' if empty else '宅地 · 第 %d 层' % (town.cabin.storey+1)
		if landing: info = '梯口 · 自动对准上层出口'
	else:
		add(KEY_B,'开始建造' if town.cabin.parts.is_empty() else '改建房屋',JOY_BUTTON_X)
	add(KEY_I,pack_title,JOY_BUTTON_Y)
	add(KEY_C,'切换种子',JOY_BUTTON_DPAD_UP)
	if KEY_F in titles: primary = hint(KEY_F)
	elif reason: primary = hint(KEY_I)
	if info: support = info+'\n'
	if reason and job != 'sow': support += '选中工具 → '+('Start' if gamepad else 'R')+' 修理'
	elif job in ['hoe','sow']:
		support += hint(KEY_C)+' · '+Bag.NAMES[bag.seed_choice].trim_suffix('种')
	elif job == 'site': support += '施工后 '+('Y' if gamepad else 'I')+' 选构件'
	elif job == 'house': support += hint(KEY_B)
	elif job: support += hint(KEY_I)
	if job in ['site','house'] and town.cabin.parts:
		add(KEY_X,'拆除模式',JOY_BUTTON_RIGHT_STICK)
		support += '\n'+hint(KEY_X)
	if not gamepad and KEY_F in titles: support += '\n空格 / 左键 同样可用'
	if reason and job == 'sow': support += '\n北侧卖货箱可补种'

func street(story,p: Vector2):
	if story.choice:
		var meeting = story.state == 'meeting'
		add(KEY_1,'认出钥匙' if meeting else '问源叔',JOY_BUTTON_A)
		add(KEY_2,'追问传闻' if meeting else '问秋',JOY_BUTTON_X)
		primary = hint(KEY_1)+'    '+hint(KEY_2)
	else:
		var who = story.target(p)
		if story.text or who:
			add(KEY_F,'继续' if story.text else ('调查钢琴' if who == '钢琴' else '与%s交谈' % who),JOY_BUTTON_A)
			primary = hint(KEY_F)
	add(KEY_J,'收起日历' if story.calendar else '日历与手册',JOY_BUTTON_Y)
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
		add(KEY_DELETE,'切回建造',JOY_BUTTON_X)
		add(KEY_B,'确认改建',JOY_BUTTON_Y)
		if c.level < Cabin.LEVELS-1: add(KEY_PAGEUP,'上一层')
		if c.level > 0: add(KEY_PAGEDOWN,'下一层')
		if c.history: add(KEY_Z,'撤销',JOY_BUTTON_RIGHT_STICK)
		if c.redo: add(KEY_Y,'重做')
		add(KEY_ESCAPE,'放弃本轮改建')
		support = (c.reason if c.reason else '橙色高亮 · 整件拆除')+'\n'+hint(KEY_DELETE)+'   '+hint(KEY_B)
		if c.history: support += '\n'+hint(KEY_Z)
		if c.redo: support += ('   ' if c.history else '\n')+('Start 重做' if gamepad else hint(KEY_Y))
		basics = '方向键 / 左摇杆 选构件\nLB/RB 换层   右摇杆 转镜头\nStart 放弃本轮改建' if gamepad else '方向键 / 鼠标 选构件\n左键 拆除   右键 切回建造\nPgUp/PgDn 换层   Q/E 镜头\nEsc 放弃本轮改建'
		return
	if not c.reason:
		add(KEY_F,'放置'+Cabin.NAMES[c.kind],JOY_BUTTON_A)
		primary = hint(KEY_F)
	add(KEY_R,'旋转',JOY_BUTTON_X)
	add(KEY_I,'建造背包',JOY_BUTTON_Y)
	add(KEY_B,'确认改建')
	support = hint(KEY_R)+'   '+hint(KEY_I)
	if c.kind in Cabin.FINISHES:
		add(KEY_H,'切换材质',RT)
		support += '   '+hint(KEY_H)
	if c.kind in [Cabin.STAIRS,Cabin.BOARD,Cabin.WALL,Cabin.WINDOW,Cabin.ROOF]:
		add(KEY_COMMA,'调整宽度',JOY_BUTTON_RIGHT_STICK)
		support += '\n'+hint(KEY_COMMA)
	if c.kind == Cabin.STAIRS:
		add(KEY_MINUS,'减小宽度',JOY_BUTTON_LEFT_STICK)
		support += '   '+('L3 缩窄' if gamepad else hint(KEY_MINUS))
	if c.kind in [Cabin.BOARD,Cabin.ROOF,Cabin.WINDOW]:
		add(KEY_PERIOD,'调整高度' if c.kind == Cabin.WINDOW else '调整长度',JOY_BUTTON_LEFT_STICK)
		support += '   '+hint(KEY_PERIOD)
	if c.kind == Cabin.WINDOW:
		add(KEY_BRACKETRIGHT,'抬高窗台',RT)
		add(KEY_BRACKETLEFT,'降低窗台',LT)
		support += '\n'+hint(KEY_BRACKETLEFT)+'   '+hint(KEY_BRACKETRIGHT)
	add(KEY_G,'关闭连铺' if c.repeat else '开启连铺')
	if c.level < Cabin.LEVELS-1: add(KEY_PAGEUP,'上一层')
	if c.level > 0: add(KEY_PAGEDOWN,'下一层')
	add(KEY_DELETE,'拆除模式')
	if c.removal_target(): add(KEY_X,'直接拆除')
	if c.history: add(KEY_Z,'撤销')
	if c.redo: add(KEY_Y,'重做')
	add(KEY_ESCAPE,'放弃本轮改建')
	basics = '方向键 / 左摇杆' if gamepad else '方向键 / 鼠标'
	basics += ' 连铺' if c.repeat else ' 定位'
	if c.reason: support = '受阻 · '+c.reason+'\n'+support
	if gamepad:
		basics += '\nLB/RB 构件   右摇杆 转镜头\nStart 连铺 / 换层 / 拆除\nStart 确认 / 放弃改建'
	else:
		basics += '\n左键 / 空格 放置   右键 旋转\nQ/E 镜头   PgUp/PgDn 换层\nG 连铺   Delete 拆除模式'
		if KEY_X in titles: basics += '   X 快拆'
		if c.history or c.redo: basics += '\n'
		if c.history: basics += '   Z 撤销'
		if c.redo: basics += '   Y 重做'
		basics += '\nB 确认   Esc 放弃'

func inventory(pack):
	var moving = pack.moving >= 0
	var transfer = pack.amount.editable and not moving
	if not moving:
		if not pack.use.disabled: add(KEY_F,pack.use.text,-1 if transfer else JOY_BUTTON_A)
		if not pack.repair.disabled and not pack.editing: add(KEY_R,'修理工具')
		if transfer:
			add(TRANSFER,pack.transfer.text,JOY_BUTTON_A)
			add(KEY_X,pack.all.text,JOY_BUTTON_X)
			add(KEY_Z,'取回一个' if pack.cursor >= pack.PAGE else '放入一个')
		add(SORT,'整理当前栏')
		if pack.shipping:
			add(REFILL,'免费补种')
			if not pack.sale.disabled: add(SALE,pack.sale.text)
	add(KEY_M,'完成换位' if moving else '移动 / 换位',JOY_BUTTON_A if moving else (JOY_BUTTON_Y if pack.editing else -1))
	if not pack.editing: add(KEY_T,'切换栏',JOY_BUTTON_Y)
	add(KEY_ESCAPE,'取消换位' if moving else '关闭',JOY_BUTTON_B)
	support = '方向键选格' if gamepad else '方向键选格 / 1–8 快捷栏'
	for code in titles:
		if shortcuts[code]: support += '    '+hint(code)
	if gamepad and transfer: support += '    LB/RB 数量'
	support += '    '+('Start' if gamepad else 'V')+' 更多操作'
	if pack.shipping and not moving: support += ' / 补种'+(' / 出售' if SALE in titles else '')
