extends RefCounted

# The low bit of the key remains the world side. Upper cells are stored outside
# the terrain pages, so ground-floor machines and boxes keep their original keys.
const UP = Vector3i(0,2,0)
const RISE = 2.32
const WALLS = ['木墙','石墙','白灰墙','障子窗','格子窗','拉门','木门']
const HOME = ['室内梯','显像管电视','收音机','桧木浴桶','电风扇','被炉','庭石','长椅','微波炉']
const KIT = {'木地板':50,'木墙':32,'拉门':2,'障子窗':4,'瓦屋顶':25,'室内梯':1,'被褥':1,'显像管电视':1,'桧木浴桶':1,'双门冰箱':1,'电饭锅':1,'燃气灶':1,'微波炉':1,'收音机':1,'电风扇':1,'被炉':1,'清水':6,'大米':4,'木炭':3,'石板路':12,'草坪':25,'竹篱':20,'栅栏门':1,'长椅':1,'庭石':2,'石灯笼':2,'木铲':1}
const USES = {'卧室':['被褥'],'厨房':['燃气灶','电饭锅','料理台','微波炉','烤炉'],'浴室':['桧木浴桶'],'客厅':['座垫','矮桌','被炉','显像管电视'],'书房':['书架'],'仓库':['木箱','箪笥'],'神龛室':['神龛']}
var cut := {}
var last_cell = null

func covered(b,k) -> bool:
	return k in b.story(k).roofs or (k.y<2 and k+UP in b.upper().floors)

func room(w,k) -> Dictionary:
	var b = w.build
	var s = b.story(k)
	if s.sites.get(k) in WALLS:
		for d in b.DIR:
			if s.floors.get(k+d) in b.ROOMS and s.sites.get(k+d) not in WALLS:
				k += d
				break
	if s.floors.get(k) not in b.ROOMS or s.sites.get(k) in WALLS: return {name='户外',area=0,closed=false}
	var queue = [k]
	var seen = {k:true}
	var uses = {}
	var closed = true
	var i = 0
	while i<queue.size():
		var p = queue[i]
		i += 1
		if not covered(b,p): closed = false
		var id = s.sites.get(p)
		if id:
			for label in USES:
				if id in USES[label]: uses[label] = true
			if id in w.forge.PLACES and id not in USES['厨房']: uses['工坊'] = true
		for d in b.DIR:
			var q = p+d
			if q in seen or s.sites.get(q) in WALLS: continue
			if s.floors.get(q) not in b.ROOMS:
				closed = false
				continue
			seen[q] = true
			queue.append(q)
	var label = ' / '.join(uses.keys()) if uses else '空房'
	return {name=label if closed else '未封闭 · '+label,area=i,closed=closed}

func update_cut(w):
	var b = w.build
	var k = b.active_key(w,w.key(w.player))
	if last_cell==k: return
	var same = last_cell!=null and last_cell.y==k.y and k in cut
	last_cell = k
	if same: return
	for p in cut: w.dirty(p if p.y<2 else p-UP)
	cut.clear()
	var s = b.story(k)
	if not covered(b,k) and k.y<2: return
	var queue = [k]
	var i = 0
	cut[k] = true
	while i<queue.size():
		var p = queue[i]
		i += 1
		w.dirty(p if p.y<2 else p-UP)
		for d in b.DIR:
			var q = p+d
			if q in cut or (q not in s.floors and q not in s.roofs): continue
			if q.y<2 and not covered(b,q): continue
			cut[q] = true
			queue.append(q)

func climb(w,k) -> String:
	var b = w.build
	var down = k.y>=2
	var foot = k-UP if down else k
	if w.beasts.riding(w): return '请先下马'
	if b.sites.get(foot)!='室内梯' or foot+UP not in b.upper().floors: return '在梯子正上方铺设二楼地板再上楼'
	b.editor.stop()
	b.editor.above = false
	w.town.player = w.pos(foot)
	w.town.precinct.pos = w.town.player
	if down: b.data.erase('upper_side')
	else: b.data.upper_side = foot.y
	last_cell = null
	update_cut(w)
	w.dirty()
	return '回到一楼' if down else '来到二楼 · 在梯口调查可下楼'

func broadcast(w,k,id):
	var rows = {}
	for i in 7:
		var day = w.days+i
		var weather = w.town.weather(day)
		var date = ['今天','明天','后天'][i] if i<3 else '%d 天后'%i
		rows['%s · %s · %s　%s'%[date,w.town.season(day),weather,'雨水灌溉' if weather=='雨' else ('注意保暖' if weather=='雪' else '留意田间湿度')]] = Callable()
	rows['查看日历与节令'] = w.town.calendar_menu
	rows['收听民谣 · 休息 20 分钟' if id=='收音机' else '看一集乡间剧场 · 休息 20 分钟'] = rest.bind(w,k,id)
	w.menu(('北山广播 · FM 76.5' if id=='收音机' else '鸣坂电视 · 3 频道')+'　七日预报',rows)

func rest(w,k,id) -> String:
	if id=='桧木浴桶' and not w.pay({'清水':2,'木炭':1}): return '热水浴需要清水 ×2、木炭 ×1'
	var bath = id=='桧木浴桶'
	var warm = bath or id=='被炉'
	var indoors = room(w,k).closed
	w.advance(30 if bath else 20)
	w.energy = minf(100,w.energy+(32 if bath else 10)+(8 if indoors else 0))
	if warm: w.effect('保暖',360 if bath else 120)
	if bath or (id=='电风扇' and w.season=='夏'): w.effect('耐力',180 if indoors else 90)
	return '%s · 体力恢复至 %d%s'%[id,w.energy,'，身体暖和起来了' if warm else '']

func microwave(w):
	var rows = {}
	for id in w.items:
		if id in w.forge.FOOD: rows['加热并吃下 '+id] = heat.bind(w,id)
	if rows: w.menu('微波炉 · 加热 2 分钟，保暖一小时',rows)
	else: w.say('请先带上可以食用的食物')

func heat(w,id) -> String:
	if not w.count(id): return '请先准备食物'
	w.advance(2)
	w.effect('保暖',60)
	return w.forge.eat(w,id)

func action(w,k,id) -> Callable:
	match id:
		'室内梯': return climb.bind(w,k)
		'显像管电视','收音机': return broadcast.bind(w,k,id)
		'微波炉': return microwave.bind(w)
		'电风扇','被炉','长椅','木椅','座垫': return rest.bind(w,k,id)
		'矮桌': return w.forge._meals.bind(w)
	return Callable()
