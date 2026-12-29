extends 'res://core/save/schema.gd'

const Pages = preload('res://core/save/pages.gd')
const Flora = preload('res://wild_flora.gd')
const Mines = preload('res://wild_mines.gd')
const Water = preload('res://wild_water.gd')
const Herd = preload('res://wild_herd.gd')
const ANIMAL = {home=TYPE_VECTOR2,name=TYPE_STRING,age=TYPE_INT,health=TYPE_INT,food=TYPE_INT,trust=TYPE_INT,owned=TYPE_BOOL,
	mode=TYPE_STRING,radius=TYPE_FLOAT,fear=TYPE_FLOAT,fatigue=TYPE_FLOAT,pet=TYPE_INT,water=TYPE_INT,meal=TYPE_INT,
	mate=TYPE_INT,due=TYPE_INT,cooldown=TYPE_INT,mother=TYPE_INT,build=TYPE_INT,pace=TYPE_INT,yielding=TYPE_INT,
	temper=TYPE_INT,lead=TYPE_BOOL,raided=TYPE_INT,rest=TYPE_FLOAT}
const CREATURE = {kind=TYPE_STRING,id=TYPE_INT,side=TYPE_INT,p=TYPE_VECTOR2,face=TYPE_VECTOR2,goal=TYPE_VECTOR2,
	state=TYPE_STRING,gene=TYPE_INT,marks=TYPE_INT,think=TYPE_FLOAT}
const TREE = {health=TYPE_INT,stock=TYPE_INT,rest=TYPE_INT}
const CROP = {water=TYPE_INT,fert=TYPE_INT,idle=TYPE_INT,rack=TYPE_BOOL,pest=TYPE_BOOL,poll=TYPE_BOOL}

static func valid(state) -> bool:
	if not fields(state,{held=TYPE_STRING,food=TYPE_FLOAT,energy=TYPE_FLOAT,sanctuary=TYPE_BOOL,forge=TYPE_DICTIONARY}): return false
	if not _stock(state.get('items')) or not _stock(state.get('durability')): return false
	if not mapping(state.get('known'),TYPE_STRING,TYPE_BOOL) or not mapping(state.get('effects'),TYPE_STRING,TYPE_FLOAT): return false
	for k in state.forge:
		var queue = state.forge[k]
		if not k is Vector3i or not queue is Array or queue.is_empty(): return false
		for job in queue:
			if not fields(job,{'end':TYPE_FLOAT,'product':TYPE_STRING,'station':TYPE_STRING}) or not _stock(job.get('goods')) or job.product not in job.goods: return false
			if job.has('box') and (not job.box is Vector3i or job.box.y!=k.y or job.box.distance_squared_to(k)>9): return false
			if job.has('powered') and not job.powered is bool: return false
	var groups = Pages.unpack(state)
	return groups and _water(groups.water) and _mines(groups.mines) and _flora(groups.flora) and _build(groups.build) and _beasts(groups.beasts)

static func _stock(record) -> bool:
	return mapping(record,TYPE_STRING,TYPE_INT)

static func _water(w) -> bool:
	if not _stock(w.get('record')) or not mapping(w.levels,TYPE_VECTOR3I,TYPE_FLOAT) or not mapping(w.storage,TYPE_VECTOR3I,TYPE_INT): return false
	for field in ['flow','irrigated','closed','fed','deep']:
		if not mapping(w[field],TYPE_VECTOR3I,TYPE_BOOL): return false
	for k in w.tiles:
		var id = w.tiles[k]
		if not id is String or (id not in Water.WILD and id not in Water.WORKS and id not in Water.BASINS): return false
		if id=='蓄水池' and k not in w.storage: return false
	for k in w.stock:
		if not _stock(w.stock[k]): return false
		for fish in w.stock[k]:
			if fish not in Water.FISH: return false
	for k in w.traps:
		var catch_id = w.traps[k]
		if not catch_id is String or (catch_id and catch_id not in Water.FISH): return false
	return true

static func _mines(m) -> bool:
	if not mapping(m.get('seen'),TYPE_STRING,TYPE_BOOL): return false
	for field in ['floor','walls','pits']:
		if not mapping(m[field],TYPE_VECTOR3I,TYPE_BOOL): return false
	for field in ['nodes','spent']:
		var key = 'left' if field=='nodes' else 'due'
		for k in m[field]:
			var r = m[field][k]
			if not r is Dictionary or not r.get('id') is String or not r.get(key) is int: return false
			if r.id not in Mines.VEINS and r.id not in Mines.BEDS and r.id not in Mines.LOOSE: return false
	return true

static func _flora(f) -> bool:
	if not mapping(f.cleared,TYPE_VECTOR3I,TYPE_BOOL): return false
	for k in f.drops:
		if not _stock(f.drops[k]): return false
	for k in f.cells:
		var r = f.cells[k]
		if not r is Dictionary or not r.get('age') is int or not r.get('id') is String: return false
		match r.get('type'):
			'树':
				if r.id not in Flora.TREES or not fields(r,TREE): return false
			'田':
				if (r.id and r.id not in Flora.CROPS) or not fields(r,CROP): return false
			'草':
				if not r.id: return false
			_: return false
	return true

static func _build(b) -> bool:
	if not index(b.get('rotation'),4) or not mapping(b.heights,TYPE_VECTOR3I,TYPE_FLOAT): return false
	for field in ['open','off']:
		if not mapping(b[field],TYPE_VECTOR3I,TYPE_BOOL): return false
	for field in ['sites','floors','roofs']:
		for k in b[field]:
			if not b[field][k] is String or k not in b.turns or k not in b.heights: return false
	for k in b.turns:
		var turns = b.turns[k]
		if not sequence(turns,TYPE_INT,3) or turns.min()<0 or turns.max()>3: return false
	for k in b.boxes:
		if not _stock(b.boxes[k]): return false
	for k in b.plans:
		var p = b.plans[k]
		if not fields(p,{name=TYPE_STRING,cells=TYPE_DICTIONARY,y=TYPE_FLOAT}) or not index(p.get('turn'),4): return false
		if not _stock(p.get('cost')) or not _stock(p.get('paid')): return false
		for cell in p.cells:
			var layers = p.cells[cell]
			if not cell is Vector3i or not layers is Array or layers.size()!=4 or not index(layers[3],4): return false
			if not b.reserved.get(cell) is Vector3i or b.reserved[cell]!=k: return false
			for i in 3:
				if not layers[i] is String: return false
	for k in b.reserved:
		var anchor = b.reserved[k]
		if not anchor is Vector3i or anchor not in b.plans or k not in b.plans[anchor].cells: return false
	return true

static func _beasts(b) -> bool:
	if not fields(b,{serial=TYPE_INT,herd=TYPE_DICTIONARY,bugs=TYPE_DICTIONARY,ride=TYPE_INT}): return false
	if b.ride and b.ride not in b.herd: return false
	if not _stock(b.get('album')) or not _stock(b.get('box')) or not mapping(b.pollen,TYPE_VECTOR3I,TYPE_INT): return false
	for k in b.stations:
		if not fields(b.stations[k],{kind=TYPE_STRING,amount=TYPE_INT}): return false
	for k in b.hives:
		var h = b.hives[k]
		if not fields(h,{wild=TYPE_BOOL,honey=TYPE_INT,bee=TYPE_INT,flights=TYPE_INT,last=TYPE_INT}) or not mapping(h.get('flowers'),TYPE_STRING,TYPE_BOOL): return false
		if h.bee not in b.bugs: return false
	for group in ['bugs','herd']:
		for id in b[group]:
			var a = b[group][id]
			if not id is int or id<=0 or id>b.serial or not fields(a,CREATURE) or a.id!=id or not index(a.side,2): return false
			if group=='bugs':
				if a.kind not in Herd.BUG_SEASONS or not fields(a,{home=TYPE_VECTOR3I,caught=TYPE_INT,released=TYPE_BOOL}): return false
				if not a.has('nectar') or (a.nectar!=null and not a.nectar is Vector3i): return false
				if a.kind=='蜜蜂' and not a.released and a.home not in b.hives: return false
			else:
				if a.kind not in Herd.FOOD or not fields(a,ANIMAL) or not _stock(a.get('stock')) or not _stock(a.get('cargo')): return false
				if not a.has('shelter') or (a.shelter!=null and not a.shelter is Vector3i): return false
				if not index(a.temper,Herd.TEMPER.size()) or (a.due>=0 and a.mate not in b.herd): return false
	return true
