extends RefCounted

func location(k) -> String:
	return '%s%s(%d,%d)'%['里' if k.y%2 else '表','二楼' if k.y>=2 else '',k.x,k.z]

func label(w,k) -> String:
	if k==null: return '背包'
	return w.build.storage_at(k).label()+' '+location(k)

func _boxes(w) -> Array:
	var boxes = []
	for k in w.build.data.boxes:
		if w.build.storage_at(k): boxes.append(k)
	if 'upper' in w.build.data:
		for k in w.build.data.upper.boxes:
			if w.build.storage_at(k): boxes.append(k)
	boxes.sort()
	return boxes

func _items(w,k) -> Dictionary:
	return w.items if k==null else w.build.storage_at(k).items()

func give(w,k,id,n,grade):
	if k==null: w.flora.award(w,id,n,grade)
	else:
		w.build.box_give(k,id,n,grade)
		w.known[id] = true

func move(w,src,dst,id,n,slot=-1) -> String:
	if (src!=null and not w.build.storage_at(src)) or (dst!=null and not w.build.storage_at(dst)): return '收纳设施已拆除'
	if src==dst or n<=0 or _items(w,src).get(id,0)<n: return '数量不足或目标相同'
	if src==null: return w.build._transfer(w,dst,id,n,slot)
	if dst==null: return w.build._transfer(w,src,id,-n,slot)
	if id in w.forge.tools:
		if not w.move_units(w.build.storage_at(src),w.build.storage_at(dst),id,n,slot): return '物品数量不足'
	else:
		var bins = w.build.box_take(src,id,n)
		for i in 3:
			if bins[i]: give(w,dst,id,bins[i],i)
	return '已转移 %s × %d'%[id,n]

func bulk(w,src,dst,group='',matching=false) -> String:
	var items = _items(w,src)
	var total = 0
	for id in items.keys():
		var n = items[id]
		if matching and id not in _items(w,dst): continue
		if group and w.ui.group(w,id)!=group: continue
		total += n
		move(w,src,dst,id,n)
	return '已转移 %d 件至%s'%[total,label(w,dst)]

# 指定分类优先，未指定分类则向已有同名库存合箱。
func organize(w) -> String:
	var targets = {}
	var groups = {}
	var boxes = _boxes(w)
	for k in boxes:
		var group = w.build.data.get('box_groups',{}).get(k,'')
		if group: groups.get_or_add(group,k)
		for id in _items(w,k): targets.get_or_add(id,k)
	var total = 0
	for k in boxes+[null]:
		var items = _items(w,k)
		for id in items.keys():
			var n = items[id]
			var dst = groups.get(w.ui.group(w,id),targets.get(id))
			if dst==null or k==dst: continue
			total += n
			move(w,k,dst,id,n)
	return '已归类合箱 %d 件 · 未分配且无同类库存的物品留在背包'%total

func _rename(w,k):
	var dialog = ConfirmationDialog.new()
	dialog.title = '容器命名 · 留空恢复原名'
	dialog.ok_button_text = '确定'
	dialog.cancel_button_text = '取消'
	var field = LineEdit.new()
	field.text = w.build.data.get('box_names',{}).get(k,'')
	field.max_length = 10
	field.custom_minimum_size = Vector2(290,42)
	dialog.add_child(field)
	dialog.register_text_enter(field)
	dialog.confirmed.connect(func():
		var names = w.build.data.get_or_add('box_names',{})
		var value = field.text.strip_edges()
		if value: names[k] = value
		else: names.erase(k)
		w.say('容器 · '+label(w,k))
		w.dirty())
	dialog.visibility_changed.connect(func():
		if not dialog.visible:
			w.naming = false
			dialog.queue_free())
	w.town.add_child(dialog)
	w.naming = true
	dialog.popup_centered(Vector2i(360,110))
	field.grab_focus()

func _assign(w,k,group) -> String:
	var groups = w.build.data.get_or_add('box_groups',{})
	var previous = groups.find_key(group)
	if previous!=null: groups.erase(previous)
	if group: groups[k] = group
	else: groups.erase(k)
	return '整理目标 · '+(group if group else '不指定')

func _groups(w,k):
	var opts = {'取消指定':_assign.bind(w,k,'')}
	for group in w.ui.GROUPS: opts['收纳'+group] = _assign.bind(w,k,group)
	w.menu('一键整理时优先放入 · 每类一箱',opts,_groups.bind(w,k))

func _amounts(w,src,dst,id):
	var n = _items(w,src).get(id,0)
	var opts = {}
	if id in w.forge.tools and n:
		w.unit_options(opts,'转移 ',null if src==null else w.build.storage_at(src),id,move,[w,src,dst,id,1])
		if n>1: opts['转移 %s × %d'%[id,n]] = move.bind(w,src,dst,id,n)
	else:
		for size in [1,5,10,floori(n*.5),n]:
			if size>0 and size<=n: opts['转移 %s × %d'%[id,size]] = move.bind(w,src,dst,id,size)
	opts['来源与用途'] = material.bind(w,id)
	w.menu(label(w,src)+' → '+label(w,dst),opts,_amounts.bind(w,src,dst,id))

func _grades(w,k,id) -> String:
	var g = w.flora.grades(w,id) if k==null else w.build.box_grades(k,id)
	return ' · 优%d 特%d'%[g[1],g[2]] if g[1] or g[2] else ''

func _transfer(w,src,dst,group=''):
	var opts = {'全部转移 · '+(group if group else '所有分类'):bulk.bind(w,src,dst,group)}
	var items = _items(w,src)
	if not group:
		opts['仅转移目标已有的同名物品'] = bulk.bind(w,src,dst,'',true)
		for category in w.ui.GROUPS: opts['筛选 · '+category] = _transfer.bind(w,src,dst,category)
	for id in items:
		if group and w.ui.group(w,id)!=group: continue
		opts['%s × %d%s'%[id,items[id],_grades(w,src,id)]] = _amounts.bind(w,src,dst,id)
	w.menu(label(w,src)+' → '+label(w,dst),opts,_transfer.bind(w,src,dst,group))

func _box(w,k):
	var opts = {'命名容器':_rename.bind(w,k),'整理分类 · '+w.build.data.get('box_groups',{}).get(k,'未指定'):_groups.bind(w,k),
		'存入 · 按类或选择数量':_transfer.bind(w,null,k),'取出 · 按类或选择数量':_transfer.bind(w,k,null),
		'一键存入同名物品':bulk.bind(w,null,k,'',true),'一键取空':bulk.bind(w,k,null)}
	for p in _boxes(w):
		if p!=k: opts['转移到 '+label(w,p)] = _transfer.bind(w,k,p)
	var items = _items(w,k)
	for id in items: opts['取出 %s × %d%s'%[id,items[id],_grades(w,k,id)]] = _amounts.bind(w,k,null,id)
	w.menu(label(w,k),opts,_box.bind(w,k))

func material(w,id):
	var opts = {'获取来源 · '+id:w.forge._product.bind(w,id,null)}
	for k in _boxes(w):
		var n = _items(w,k).get(id,0)
		if n: opts['取料 · %s × %d%s'%[label(w,k),n,_grades(w,k,id)]] = _amounts.bind(w,k,null,id)
	if w.count(id): opts['背包 · 使用'+id] = w.ui.describe.bind(w,id)
	w.forge.uses(w,id,opts)
	w.menu('%s · 背包 %d%s'%[id,w.count(id),_grades(w,null,id)],opts,material.bind(w,id))

func _summary(w,group=''):
	var opts = {}
	var stock = {}
	for k in _boxes(w):
		var items = _items(w,k)
		for id in items: stock[id] = stock.get(id,0)+items[id]
	if not group:
		for category in w.ui.GROUPS: opts['筛选 · '+category] = _summary.bind(w,category)
	var ids = stock.keys()
	ids.sort()
	for id in ids:
		if group and w.ui.group(w,id)!=group: continue
		opts['%s · 仓库 %d · 背包 %d'%[id,stock[id],w.count(id)]] = material.bind(w,id)
	w.menu('仓储总览 · '+(group if group else '全部'),opts,_summary.bind(w,group))

func route(w,k,side,p) -> String:
	if p!=null and p not in w.build.stores(k): return '选择三格内的箱子'
	var config = w.build.data.get_or_add('routes',{}).get_or_add(k,{})
	if p==null: config.erase(side)
	else: config[side] = p
	return '已更新 · 下批生效'

func stop(w,k) -> String:
	w.build.data.get('production',{}).erase(k)
	return '已停止追加批次，已开工的继续加工'

func _status(w,k,rule) -> String:
	var mode = '补至%d'%rule.target if rule.target else '连续'
	var status = rule.status
	if w.forge.busy(k): status = '加工中 · 余%d分'%ceili(w.forge.data[k][0].end-w.minutes)
	return '%s · %s · %s'%[rule.recipe[0],mode,status]

func routes(w,k):
	var opts = {}
	var rule = w.build.data.get('production',{}).get(k)
	if rule:
		opts[_status(w,k,rule)] = w.forge._detail.bind(w,rule.recipe,k)
		opts['停止自动生产'] = stop.bind(w,k)
	var config = w.build.data.get('routes',{}).get(k,{})
	var boxes = w.build.stores(k)
	for side in ['input','output']:
		var title = '供料' if side=='input' else '收货'
		var which = config.get(side)
		var default_name = '通用 · 近箱优先' if side=='input' else '最近箱或背包'
		opts[title+' · '+default_name+(' ✓' if which==null else '')] = route.bind(w,k,side,null)
		if which!=null and which not in boxes: opts[title+'箱已移除 · 请选择新箱'] = Callable()
		for p in boxes: opts[title+' · '+label(w,p)+(' ✓' if which==p else '')] = route.bind(w,k,side,p)
	for p in boxes: opts['管理 '+label(w,p)] = _box.bind(w,p)
	w.menu(location(k)+' · 三格内联通 · 指定供料后只用该箱',opts,routes.bind(w,k))

func menu(w):
	var boxes = _boxes(w)
	var opts = {'仓储总览 · 分类、取料与用途':_summary.bind(w),'一键整理 · 指定分类优先，其余同名合箱':organize.bind(w),
		'工房与配方 · 选择设备配方设定生产':w.forge.menu.bind(w),'加工排程 · %d 处'%w.forge.data.size():w.forge._queues.bind(w)}
	var rules = w.build.data.get('production',{})
	for k in rules: opts[location(k)+' '+_status(w,k,rules[k])] = routes.bind(w,k)
	var places = w.forge._places(w)
	for k in places: opts['附近 · '+places[k]+' '+location(k)] = w.forge.station.bind(w,k,places[k])
	for k in boxes: opts[label(w,k)+' · %d 种'%_items(w,k).size()] = _box.bind(w,k)
	if not boxes: opts['制作木箱 · 在设备三格内放置'] = w.forge._product.bind(w,'木箱',null)
	w.menu('仓储物流 · %d 箱 · %d 条自动生产线'%[boxes.size(),rules.size()],opts,menu.bind(w))
