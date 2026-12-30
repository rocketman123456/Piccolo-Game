extends RefCounted

const Housing = preload('res://wild_housing.gd')
const UP = Housing.UP
const Art = preload('res://art.gd')
const SHAPES = ['直线','铺满','围墙','自动屋顶','整栋','双层','回收','抄图']
var undo_stack = []
var redo_stack = []
var mode = ''
var material = ''
var first = null
var dragging = false
var last = null
var ghost
var above = false

func reset():
	stop()
	undo_stack.clear()
	redo_stack.clear()
	above = false

func stop():
	mode = ''
	first = null
	dragging = false
	clear_preview()

func clear_preview():
	if is_instance_valid(ghost): ghost.queue_free()
	ghost = null
	last = null

func cell(w,k,id) -> Array:
	var b = w.build
	var s = b.story(k)
	return [k,id,s.turns[k][b._level(id)],s.heights[k],k in s.open,k in s.off]

func record(cells,remove,rotate=false):
	undo_stack.append([cells,remove,rotate])
	if undo_stack.size()>40: undo_stack.pop_front()
	redo_stack.clear()

func history(w,redo=false) -> String:
	var stack = redo_stack if redo else undo_stack
	if not stack: return '没有可恢复的操作'
	var entry = stack.back()
	if entry[2]:
		var c = entry[0][0]
		var b = w.build
		if c[0].y%2!=int(w.other) or not b.has_at(c[0],c[1]): return '原构件已经改变或不在这一界'
		if c[1] in b.DOORS and b.active_key(w,w.key(w.player))==c[0]: return '请先走出门口'
		b.story(c[0]).turns[c[0]][b._level(c[1])] = (c[2]+int(redo))%4
		w.dirty()
	else:
		var error = transact(w,entry[0],entry[1]==redo)
		if error: return error
	stack.pop_back()
	if redo: undo_stack.append(entry)
	else: redo_stack.append(entry)
	return '已重做' if redo else '已撤销'

func cost(cells) -> Dictionary:
	var result = {}
	for c in cells: result[c[1]] = result.get(c[1],0)+1
	return result

func _put(w,c):
	var b = w.build
	var k = c[0]
	var id = c[1]
	b._install(w,k,id,c[2],c[3])
	if c.size()>4:
		if c[4] and id in b.DOORS: b.story(k).open[k] = true
		if c[5] and id in b.LIGHTS: b.story(k).off[k] = true

func _can_remove(w,k,id) -> String:
	var b = w.build
	var s = b.story(k)
	if not b.has_at(k,id): return '原构件已经改变'
	if id in b.CHESTS and s.boxes[k]: return '请先取出收纳物品'
	if id in w.forge.PLACES and w.forge.busy(k): return '请先等待加工完成'
	if id in b.FLOORS:
		if b.active_key(w,w.key(w.player))==k: return '请先离开脚下的地板'
		if k in s.sites or k in s.roofs or (k.y<2 and k+UP in b.upper().floors): return '请先收走上方物件'
	if id in b.POSTS:
		for x in range(-2,3):
			for z in range(-2,3):
				var p = k+Vector3i(x,0,z)
				if p not in s.roofs and (p.y>=2 or p+UP not in b.upper().floors): continue
				if not b._support(p,s.heights[p],k): return '请先拆下失去支撑的屋顶或楼板'
	return ''

func _exit(w) -> bool:
	var b = w.build
	var k = b.active_key(w,w.key(w.player))
	var seen = {k:true}
	var queue = [k]
	var i = 0
	while i<queue.size():
		var p = queue[i]
		i += 1
		if b._landing(p): return true
		for d in b.DIR:
			var q = p+d
			if q in seen or q not in b.upper().floors: continue
			if absf(b.upper().heights[p]-b.upper().heights[q])>.35: continue
			var id = b.upper().sites.get(q)
			if id and id not in b.OPEN and id not in b.DOORS: continue
			seen[q] = true
			queue.append(q)
	return false

# Rows are ordered by storey and slot. Dismantle in reverse so all the
# dependents are already gone when checking a support. Only touched cells
# are journalled; never rewind the player's inventory or any production job.
func transact(w,cells,remove=false) -> String:
	if not cells: return '选区内没有构件'
	if w.town.precinct.inside: return '请到户外施工'
	var b = w.build
	var parts = cost(cells)
	if not remove and not w.has(parts): return '构件不足 · '+w.text(parts)
	var done = []
	var metadata = {}
	var error = ''
	var facing = b.data.rotation
	for i in cells.size():
		var c = cells[-i-1] if remove else cells[i]
		var k = c[0]
		var id = c[1]
		if k.y%2!=int(w.other):
			error = '请回到施工所在的世界'
			break
		if id in w.beasts.PLACES:
			error = '请单独处理蓄有饲料或产物的牧场设施'
			break
		b.data.rotation = c[2]
		error = _can_remove(w,k,id) if remove else b._check(w,k,id)
		if error:
			error += ' · %s（%d，%d）'%[id,k.x,k.z]
			break
		if remove:
			done.append(cell(w,k,id))
			if b._level(id)==1:
				for field in b.SITE_METADATA:
					if field in b.data and k in b.data[field]: metadata.get_or_add(field,{})[k] = b.data[field][k]
			b.erase(k,id)
		else:
			var s = b.story(k)
			if k in s.heights: c[3] = s.heights[k]
			elif c[3]==null or k.y>=2: c[3] = b._base(w,k,id)
			elif c[3]<w.height(k)-.05 and id not in b.STAIRS:
				error = '地形已变，请重画地基'
				break
			_put(w,c)
			done.append(c)
	b.data.rotation = facing
	if not error and b.upstairs(w) and not _exit(w): error = '请保留通往下楼梯的通路'
	if error:
		for i in done.size():
			var c = done[-i-1]
			if remove: _put(w,c)
			else: b.erase(c[0],c[1])
		for field in metadata: b.data[field].merge(metadata[field])
		return error
	if remove:
		for id in parts: w.give(id,parts[id])
	else: w.pay(parts)
	w.dirty()
	return ''

func apply(w,cells,remove=false) -> String:
	var error = transact(w,cells,remove)
	if error: return error
	record(cells,remove)
	return ('已收回' if remove else '已建造')+w.text(cost(cells))

func selection(w,a,b,both=false) -> Array:
	var rows = []
	for floor_index in (2 if both and a.y<2 else 1):
		var corner = a+UP*floor_index
		var s = w.build.story(corner)
		for layer in [s.floors,s.sites,s.roofs]:
			for z in range(mini(a.z,b.z),maxi(a.z,b.z)+1):
				for x in range(mini(a.x,b.x),maxi(a.x,b.x)+1):
					var k = Vector3i(x,corner.y,z)
					if k in layer: rows.append(cell(w,k,layer[k]))
	return rows

func save_print(w,a,b) -> String:
	var rows = selection(w,a,b,true)
	if not rows: return '选区内没有构件'
	var shapes = []
	for c in rows: shapes.append([c[0]-a,c[1],c[2]])
	var book = w.build.data.get_or_add('prints',[])
	book.append(shapes)
	return '已收录图纸 %d · 不复制箱中物品或生产进度'%book.size()

func stamp(shapes,origin,turn,mirror) -> Array:
	var rows = []
	for c in shapes:
		var delta = c[0]
		if mirror: delta.x = -delta.x
		for i in turn: delta = Vector3i(delta.z,delta.y,-delta.x)
		rows.append([origin+delta,c[1],posmod((-c[2] if mirror else c[2])+turn,4),null])
	return rows

func design(w,a,b,shape,id='') -> Array:
	var builder = w.build
	var turn = builder.data.rotation
	if shape=='回收': return selection(w,a,b,true)
	var rows = []
	var lo = a.min(b)
	var hi = a.max(b)
	if shape=='直线':
		var length = maxi(hi.x-lo.x,hi.z-lo.z)
		for i in length+1:
			var p = Vector3i(Vector3(a).lerp(Vector3(b),i/float(maxi(1,length))).round())
			rows.append([p,id,turn,null])
		return rows
	var building = shape in ['整栋','双层']
	if building and (hi.x-lo.x<2 or hi.z-lo.z<2 or (shape=='双层' and a.y>=2)): return []
	var top = -INF
	var bottom = INF
	if building and a.y<2:
		for x in range(lo.x,hi.x+1):
			for z in range(lo.z,hi.z+1):
				var limits = builder._limits(w,Vector3i(x,a.y,z))
				top = maxf(top,limits.y)
				bottom = minf(bottom,limits.x)
		if top-bottom>1.15: return []
	var base = top+.15 if building and a.y<2 else null
	var cx = floori((lo.x+hi.x)*.5)
	var cz = floori((lo.z+hi.z)*.5)
	for level in (2 if shape=='双层' else 1):
		var walls = []
		var roofs = []
		for z in range(lo.z,hi.z+1):
			for x in range(lo.x,hi.x+1):
				var k = Vector3i(x,a.y+level*2,z)
				var edge = z==hi.z or z==lo.z or x==hi.x or x==lo.x
				if building or shape=='铺满': rows.append([k,'木地板' if building else id,turn,base])
				if (building or shape=='围墙') and edge:
					var side = 0 if z==hi.z else (2 if z==lo.z else (1 if x==hi.x else 3))
					var wall = id
					if building:
						wall = '木墙'
						if x==cx and z==hi.z and not level: wall = '拉门'
						elif x==cx and z==lo.z or (z==cz and x==hi.x): wall = '障子窗'
					walls.append([k,wall,side,null])
				elif shape=='双层' and not level and x==lo.x+1 and z==lo.z+1: walls.append([k,'室内梯',0,null])
				if shape=='自动屋顶' or shape=='整栋' or level:
					roofs.append([k,'瓦屋顶' if building else id,0 if z>=cz else 2,null])
		rows.append_array(walls)
		rows.append_array(roofs)
	return rows

func trial(w): confirm(w,design(w,Vector3i(-19,0,6),Vector3i(-15,0,10),'双层'))

func confirm(w,cells,remove=false):
	if not cells:
		w.say('请选择有构件的区域；整栋需至少 3 × 3、地基高差不超过 1.15 米')
		return
	var rows = {('全部回收' if remove else '确认施工')+' · %d 件'%cells.size():apply.bind(w,cells,remove)}
	var parts = cost(cells)
	for id in parts: rows['%s ×%d　持有 %d%s'%[id,parts[id],w.count(id),' · 缺料' if not remove and w.count(id)<parts[id] else '']] = Callable()
	w.menu('核对构件 · 整批施工，材料不足不扣除',rows)

func _target(w):
	return w.target()+UP if above or w.build.upstairs(w) else w.target()

func hint() -> String:
	return mode+' '+material+(' · F 标起点 / 鼠标左键拖选' if first==null else ' · F 确认终点')+' · B 结束'

func start(w,shape,id=''):
	stop()
	mode = shape
	material = id
	w.say(hint())

func point(w):
	var p = _target(w)
	if first==null:
		first = p
		w.say(hint())
	else: _finish(w,p)

func _finish(w,p):
	var origin = first
	first = null
	dragging = false
	clear_preview()
	if maxi(absi(origin.x-p.x),absi(origin.z-p.z))>=24 or origin.y!=p.y:
		w.say('单次绘制请控制在同一层 24 × 24 内')
		return
	if mode=='抄图': w.say(save_print(w,origin,p))
	else: confirm(w,design(w,origin,p,mode,material),mode=='回收')

func tick(w):
	if not mode: return
	if Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT):
		stop()
		return
	var p = _target(w)
	var down = Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT)
	if down or dragging:
		var pixel = w.town.get_viewport().get_mouse_position()
		var camera = w.town.camera
		var plane = Plane(Vector3.UP,w.town.cabin.ground+w.ground(w.player)+(Housing.RISE if above and not w.build.upstairs(w) else 0.))
		var hit = plane.intersects_ray(camera.project_ray_origin(pixel),camera.project_ray_normal(pixel))
		if hit==null: return
		p.x = roundi(hit.x)
		p.z = roundi(hit.z)
		if not down:
			_finish(w,p)
			return
		dragging = true
		if first==null: first = p
	if first==null or p==last: return
	clear_preview()
	last = p
	if maxi(absi(first.x-p.x),absi(first.z-p.z))>=24: return
	ghost = Art.new()
	w.layer.add_child(ghost)
	ghost.begin_volume()
	if mode in ['抄图','回收']:
		var low = first.min(p)
		var high = first.max(p)
		ghost.box((low.x+high.x)*.5,w.ground(w.player)+.16,(low.z+high.z)*.5,high.x-low.x+1,.08,high.z-low.z+1,'f8d358')
	var cells = selection(w,first,p,true) if mode=='抄图' else design(w,first,p,mode,material)
	var tint = 'ff966b' if mode=='回收' else '6fe6eb'
	for c in cells:
		var k = c[0]
		var y = w.height(Vector3i(k.x,k.y%2,k.z))+.18+(Housing.RISE if k.y>=2 else 0.)
		var slot = w.build._level(c[1])
		ghost.box(k.x,y+slot*.94,k.z,.97,1.72 if slot==1 else .13,.97,tint)
	ghost.finish()

func _materials(w,shape):
	var b = w.build
	var rows = {}
	var ids = b.FLOORS if shape=='铺满' else (b.ROOFS if shape=='自动屋顶' else b.POSTS+['竹篱','木栅栏','木栏杆','朱栏杆'])
	if shape=='直线': ids = b.FLOORS+ids+b.LIGHTS+['庭石','长椅']
	for id in ids: rows['%s · %d'%[id,w.count(id)]] = start.bind(w,shape,id)
	w.menu(shape+' · 选择构件',rows)

func _prints(w,index,turn=0,mirror=false):
	var book = w.build.data.prints
	if index>=book.size():
		menu(w)
		return
	var cells = stamp(book[index],_target(w),turn,mirror)
	var rows = {'以面前格为原点 · 核对构件':confirm.bind(w,cells),'旋转 90°':_prints.bind(w,index,(turn+1)%4,mirror),'左右镜像':_prints.bind(w,index,turn,not mirror),'删除此图纸':_delete.bind(w,book[index])}
	var lo = cells[0][0]
	var hi = lo
	for c in cells:
		lo = lo.min(c[0])
		hi = hi.max(c[0])
	rows['施工范围 · （%d，%d）至（%d，%d）'%[lo.x,lo.z,hi.x,hi.z]] = Callable()
	w.menu('图纸 %d · %d°%s · %d 件'%[index+1,turn*90,' 镜像' if mirror else '',cells.size()],rows)

func _delete(w,shapes):
	w.build.data.prints.erase(shapes)
	w.town.commands.dismiss()
	menu(w)

func _switch(w):
	stop()
	above = not above
	menu(w)

func menu(w):
	var b = w.build
	var rows = {}
	if mode:
		rows[hint()] = point.bind(w)
		rows['停止绘制'] = stop
	rows['撤销 · %d'%undo_stack.size()] = history.bind(w)
	rows['重做 · %d'%redo_stack.size()] = history.bind(w,true)
	if not b.upstairs(w): rows['切至一楼施工' if above else '切至二楼施工 · 先铺楼板'] = _switch.bind(w)
	if above and not b.upstairs(w):
		var k = _target(w)
		for layer in [b.upper().sites,b.upper().roofs,b.upper().floors]:
			if k in layer: rows['收回面前二楼的'+layer[k]] = b.remove.bind(w,k,layer[k])
	for shape in SHAPES:
		rows[shape+(' · 含上层' if shape in ['回收','抄图'] else '')] = _materials.bind(w,shape) if shape in ['直线','铺满','围墙','自动屋顶'] else start.bind(w,shape)
	if _target(w).y<2:
		rows['庭院 · 铲土与取石'] = w.mines.menu.bind(w)
		rows['庭院 · 整平与池塘'] = w.water.menu.bind(w)
		rows['安装室内梯 · 面前一格'] = b.place.bind(w,w.target(),'室内梯')
	var book = b.data.get('prints',[])
	for i in book.size(): rows['自建图纸 %d · %d 件 · 旋转 / 镜像'%[i+1,book[i].size()]] = _prints.bind(w,i)
	var info = b.housing.room(w,b.active_key(w,w.key(w.player)))
	w.menu('%s施工 · 所在 %s %d 格 · 左拖或 F 两点'%['二楼' if _target(w).y>=2 else '一楼',info.name,info.area],rows,menu.bind(w))
