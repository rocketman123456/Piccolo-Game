extends RefCounted

const Housing = preload('res://wild_housing.gd')
const UP = Housing.UP
var undo_stack = []
var redo_stack = []

func reset():
	undo_stack.clear()
	redo_stack.clear()

func cell(w,k,id) -> Array:
	var b = w.build
	var s = b.story(k)
	var row = [k,id,s.turns[k][b._level(id)],s.heights[k],k in s.open,k in s.off]
	if b._level(id)==1:
		for field in b.SITE_METADATA:
			if field in b.data and k in b.data[field]:
				if row.size()==6: row.append({})
				row[6][field] = b.data[field][k]
	return row

func record(cells,remove,rotate=false):
	undo_stack.append([cells,remove,rotate])
	if undo_stack.size()>40: undo_stack.pop_front()
	redo_stack.clear()

func history(w,redo=false) -> String:
	if w.town.precinct.inside: return '请到户外施工'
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
		w.animate_tool('hammer',c[0])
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
		if c.size()>6:
			for field in c[6]: b.data.get_or_add(field,{})[k] = c[6][field]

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
		return error
	if remove:
		# Redo must restore the state at dismantling, including edits made since placement.
		for i in done.size(): cells[-i-1] = done[i]
		w.exchange({},parts)
	else: w.pay(parts)
	w.dirty()
	w.animate_tool('hammer',cells[0][0])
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

