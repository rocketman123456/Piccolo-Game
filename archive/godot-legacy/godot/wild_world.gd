extends RefCounted

const Mountain = preload('res://mountain.gd')
const Art = preload('res://art.gd')
const Detail = preload('res://mountain_detail.gd')
const GRADES = ['木','石','铁','灵']
const NAMES = ['water','mines','flora','build','beasts','forge']
const Pages = preload('res://core/save/pages.gd')
var _pages = Pages.new()
var town
var water = preload('res://wild_water.gd').new()
var mines = preload('res://wild_mines.gd').new()
var flora = preload('res://wild_flora.gd').new()
var build = preload('res://wild_build.gd').new()
var beasts = preload('res://wild_beasts.gd').new()
var forge = preload('res://wild_forge.gd').new()
var trials = preload('res://trial_grounds.gd').new()
var village = preload('res://village_life.gd').new()
var market = preload('res://market.gd').new()
const Stock = preload('res://core/simulation/stock.gd')
const Transaction = preload('res://core/simulation/transaction.gd')
var space = preload('res://core/simulation/space.gd').new()
var ui = preload('res://wild_ui.gd').new()
var player: Vector2:
	get: return town.player
var other: bool:
	get: return town.precinct.other
var minutes: float:
	get: return town.minutes
var days: int:
	get: return town.today()
var hour: int:
	get: return int(minutes/60)%24
var season: String:
	get:
		_climate()
		return current_season
var weather: String:
	get:
		_climate()
		return current_weather
var items := {}
var inventory_revision := 0
var instances := {}
var selected_tools := {}
var known := {}
var effects := {}
var held := ''
var food := 100.0
var energy := 100.0
var layer: Node3D
var cursor: Node3D
var patches := {}
var center := Vector2i.MAX
var redraw := true
var hint_in := 0.0
var naming := false
var sanctuary := false
var changed_chunks := {}
var climate_day := -1
var current_season := ''
var current_weather := ''

func _climate():
	if climate_day == days: return
	climate_day = days
	current_season = town.season(climate_day)
	current_weather = town.weather(climate_day)

func start(scene):
	town = scene
	town.story.sync_clock(minutes)
	build.seed(self)
	water.seed(self)
	mines.seed(self)
	flora.seed(self)
	beasts.seed(self)
	forge.seed(self)
	village.seed(self)
	market.seed(self)

func snapshot() -> Dictionary:
	var state = {items=items.duplicate(),known=known.duplicate(),instances=instances.duplicate(true),selected_tools=selected_tools.duplicate(),held=held,food=food,energy=energy,effects=effects.duplicate(),sanctuary=sanctuary}
	state.forge = forge.data.duplicate(true)
	build.save_lots()
	state.pages = _pages.pack(self,state)
	return state

func restore(state: Dictionary):
	var groups = Pages.unpack(state)
	if not groups: return
	inventory_revision += 1
	sanctuary = state.sanctuary
	for id in groups: get(id).data = groups[id]
	for side in build.data.lots: build.lot(self,side)
	redraw = true
	forge.data = state.forge.duplicate(true)
	for id in ['items','known','effects']: set(id,state[id].duplicate())
	selected_tools = state.get('selected_tools',{}).duplicate()
	instances = state.instances.duplicate(true) if 'instances' in state else preload('res://core/save/wilderness.gd').migrate_instances(state,groups)
	for id in ['held','food','energy']: set(id,state[id])

func count(id: String) -> int: return items.get(id,0)

func give(id: String,n: int = 1,grade: int = 0):
	if n<=0 or grade<0 or grade>2: return
	if id not in items: inventory_revision += 1
	Stock.give(items,flora.data.get_or_add('quality',{}) if grade else EMPTY,id,n,grade)
	if id in Stock.DURABLE: Stock.create(instances,id,n,grade)
	known[id] = true

func take(id: String,n: int = 1) -> bool:
	if n <= 0 or count(id) < n: return false
	var quality = flora.data.get('quality',EMPTY)
	if id in instances: Stock.remove(items,quality,instances,id,n)
	else: Stock.take(items,quality,id,n)
	_after_take(id,0,n)
	return true

func _after_take(id,slot,n):
	if id in selected_tools:
		var active_slot = selected(id)
		if active_slot>=slot+n: active_slot -= n
		elif active_slot>=slot: active_slot = mini(slot,count(id)-1)
		if active_slot>0: selected_tools[id] = active_slot
		else: selected_tools.erase(id)
	if id not in items:
		inventory_revision += 1
		if held == id: held = ''

const EMPTY = {}

func has(cost: Dictionary) -> bool:
	return Transaction.can_pay(cost,count)

func pay(cost: Dictionary) -> bool:
	return exchange(cost,EMPTY)

func exchange(cost: Dictionary,output: Dictionary,delta: int=0,settle: Callable=Callable()) -> bool:
	if delta and (not settle.is_valid() or town.story.errands.cash+delta<0): return false
	if not Transaction.exchange(cost,output,count,take,give): return false
	if delta: settle.call(delta)
	return true

func text(cost: Dictionary) -> String:
	var parts = PackedStringArray()
	for id in cost: parts.append('%s %d/%d' % [id,count(id),cost[id]])
	return '　'.join(parts)

const TOOL_USES = Stock.USES

func selected(id) -> int:
	return selected_tools.get(id,0)

func uses(id,slot = -1) -> int:
	if slot<0: slot = selected(id)
	return instances[id][slot].durability if id in instances and slot<count(id) else TOOL_USES

func tool_name(id,slot) -> String:
	return '%s #%d'%[id,slot+1] if count(id)>1 else id

# null is the backpack, a site is a chest, and an animal owns its saddlebags.
func _stock_at(container) -> Dictionary:
	if container==null: return {items=items,quality=flora.data.get_or_add('quality',{}),instances=instances}
	if container is Dictionary: return {items=container.cargo,quality=null,instances=container.get_or_add('instances',{})}
	return {items=container.items(),quality=container.quality(true),instances=container.instances(true)}

func move_units(src,dst,id,n,slot=-1) -> bool:
	if slot<0: slot = selected(id) if src==null and n==1 else 0
	if not Stock.move(_stock_at(src),_stock_at(dst),id,n,slot): return false
	if src==null: _after_take(id,slot,n)
	if dst==null and count(id)==n: inventory_revision += 1
	known[id] = true
	return true

func unit_options(options,verb,container,id,action,args):
	var copies = instances if container==null else (container.instances if container is Dictionary else container.instances())
	var units = copies[id]
	for slot in units.size():
		var name = '%s #%d'%[id,slot+1] if units.size()>1 else id
		var label = '%s%s · 耐久 %d/%d'%[verb,name,units[slot].durability,TOOL_USES]
		if units[slot].quality: label += ' · '+preload('res://bag.gd').QUALITY[units[slot].quality]
		options[label] = action.bindv(args+[slot])

func worn_tools() -> Array:
	var worn = []
	for id in instances:
		for slot in instances[id].size():
			if uses(id,slot)<TOOL_USES: worn.append({id=id,slot=slot})
	return worn

func repair_tools(worn: Array):
	for tool in worn: instances[tool.id][tool.slot].durability = TOOL_USES

func usable_slot(id) -> int:
	if uses(id)>0: return selected(id)
	for slot in count(id):
		if uses(id,slot)>0: return slot
	return -1

func tool(kind: String) -> int:
	if held in forge.tools and held.ends_with(kind) and uses(held)>0: return forge.tools[held]
	for level in range(3,-1,-1):
		var id = GRADES[level]+kind
		if count(id) and usable_slot(id)>=0: return level
	return -1

const TOOL_MOTION = {'斧':'axe','镐':'pick','铲':'shovel','锄':'hoe','镰刀':'sickle','钓竿':'rod'}

# Field actions have already settled. Face the work without moving the aiming cursor.
func animate_tool(clip: String,k: Vector3i):
	var offset = pos(k)-player
	var seconds = .36 if clip=='hammer' else (.84 if clip in ['rod','net'] else .56)
	town.session.tool(clip,offset if offset else town.heading,seconds)

func use_tool(kind: String,level: int = 1,k: Vector3i = target()) -> bool:
	var grade = tool(kind)
	if grade < level: return false
	var id = GRADES[grade]+kind
	var slot = usable_slot(id)
	if slot!=selected(id): selected_tools[id] = slot
	instances[id][slot].durability -= 1
	var cost = .75 if active('勤作') else 1.5
	if other and not active('护佑'): cost *= 1.25
	if not other and (hour >= 18 or hour < 6) and '南石灯' in town.precinct.seals: cost *= .75
	energy = maxf(0,energy-cost)
	animate_tool(TOOL_MOTION[kind],k)
	return true

func effect(id: String,duration: int): effects[id] = maxf(effects.get(id,0),minutes+duration)
func active(id: String) -> bool: return effects.get(id,0)>minutes
func say(message: String): town.tell(message)
func menu(title: String,options: Dictionary,refresh = Callable()): town.menu(title,options,refresh)
func key(p: Vector2) -> Vector3i: return Vector3i(roundi(p.x),int(other),roundi(p.y))
func pos(k: Vector3i) -> Vector2: return Vector2(k.x,k.z)
func chunk(k: Vector3i) -> Vector2i: return Vector2i(k.x>>4,k.z>>4)

func target() -> Vector3i:
	var v: Vector2 = town.heading
	return key(player)+ (Vector3i(signi(roundi(v.x)),0,0) if absf(v.x)>absf(v.y) else Vector3i(0,0,signi(roundi(v.y))))

func valid(k: Vector3i) -> bool:
	if absi(k.x)>74 or absi(k.z)>74 or Mountain.trail(k.x,k.z): return false
	if absi(k.x)<=11 and k.z>=-15 and k.z<=10: return false
	if Mountain.reserved(k.x,k.z): return false
	for site in town.precinct.GROUNDS:
		if pos(k).distance_squared_to(town.precinct.GROUNDS[site]) < 9: return false
	return true

func available(k: Vector3i,for_house = false) -> bool:
	return valid(k) and not space.occupied(self,k,null,for_house)

func blocked(p: Vector2) -> bool:
	return space.blocked(self,p)

func height(k: Vector3i) -> float:
	if water.data.has('levels') and k in water.data.levels: return water.data.levels[k]
	return Mountain.height(k.x,k.z)

func walkable(p: Vector2,side = other,allow_upper = true) -> bool:
	var k = Vector3i(floori(p.x),int(side),floori(p.y))
	var cell = Vector3i(roundi(p.x),int(side),roundi(p.y))
	if water.pond(cell) and not water.paddy(cell): return build.ground(p,side,allow_upper)>=water.surface(self,cell)
	var d = p-p.floor()
	var h = height(k if d.x+d.y<=1 else k+Vector3i(1,0,1))
	var dx = height(k+Vector3i.RIGHT)-h
	var dz = height(k+Vector3i.BACK)-h
	return dx*dx+dz*dz <= .81 or build.ground(p,side,allow_upper)>=terrain_height(p,side)

func ground(p: Vector2) -> float:
	return maxf(terrain_height(p),build.ground(p,other))

# Follow the undug bank across pools, not the actor's feet on the bottom.
# Interpolate vertices rather than switching modes at a rounded cell boundary.
func _sample_height(k: Vector3i,view: bool) -> float:
	if view:
		var kind = water.data.tiles.get(k)
		if kind in water.RIVER:
			return Mountain.height(Mountain.river_x(k.z)-3,k.z)
		if kind in water.WILD: return Mountain.height(k.x,k.z)
		if kind=='池塘': return height(k)+(.45 if k in water.data.deep else .2)
	return height(k)

func camera_height(p: Vector2) -> float:
	return maxf(terrain_height(p,other,true),build.ground(p,other))

func terrain_height(p: Vector2,side = other,view = false) -> float:
	var k = Vector3i(floori(p.x),int(side),floori(p.y))
	var d = p-p.floor()
	var x = Vector3i.RIGHT
	var z = Vector3i.BACK
	var h: float
	if d.x+d.y <= 1: h = (1-d.x-d.y)*_sample_height(k,view)+d.x*_sample_height(k+x,view)+d.y*_sample_height(k+z,view)
	else: h = (d.x+d.y-1)*_sample_height(k+x+z,view)+(1-d.y)*_sample_height(k+x,view)+(1-d.x)*_sample_height(k+z,view)
	return h

func near(dict: Dictionary,radius: float = 2.5):
	var found = null
	var best = radius*radius
	var p = player
	var k = key(p)
	for z in range(ceili(p.y-radius),floori(p.y+radius)+1):
		k.z = z
		for x in range(ceili(p.x-radius),floori(p.x+radius)+1):
			k.x = x
			if not k in dict: continue
			var distance = p.distance_squared_to(pos(k))
			if distance <= best:
				best = distance
				found = k
	return found

func at(id: String,radius: float = 2.8) -> bool:
	if not town.precinct.active: return false
	if id == '御厨房' and town.precinct.inside and town.precinct.stage>=2 and player.distance_to(town.precinct.HALL[id])<=radius: return true
	if id == '磨坊' and water.milling(self): return true
	if id == '篝火' and player.distance_to(town.precinct.GROUNDS['松风坪']) <= radius: return true
	return build.near(key(player),id,radius)

func advance(amount: float):
	preload('res://core/simulation/timeline.gd').advance(town,amount,self)

func dirty(k = null):
	if k == null: redraw = true
	elif k.y==int(other): changed_chunks[chunk(k)] = true
	town.controls_dirty = true
	town.save_in = minf(town.save_in,5)

func mount():
	patches.clear()
	changed_chunks.clear()
	center = Vector2i.MAX
	layer = Node3D.new()
	town.world.add_child(layer)
	cursor = Art.new()
	cursor.sight = town.world.sight
	cursor.cube = town.world.cube
	layer.add_child(cursor)
	for i in [-1,1]:
		for j in [-1,1]:
			cursor.box(i*.34,0,j*.44,.23,.045,.045,'ffdb73')
			cursor.box(i*.44,0,j*.34,.045,.045,.23,'ffdb73')
	cursor.finish()
	reset_systems()
	redraw = true

func reset_systems():
	build.reset(self)
	water.reset(self)
	flora.reset(self)
	beasts.reset(self)

func _stream(next: Vector2i):
	for c in patches.keys():
		if redraw or c in changed_chunks or maxi(absi(c.x-next.x),absi(c.y-next.y))>2:
			patches[c].free()
			patches.erase(c)
	center = next
	changed_chunks.clear()
	if redraw: town.mountain.sync_levels(water.data.levels,other)
	redraw = false
	for z in range(next.y-2,next.y+3):
		for x in range(next.x-2,next.x+3):
			var c = Vector2i(x,z)
			if c in patches: continue
			var patch = Art.new()
			patches[c] = patch
			patch.sight = town.world.sight
			patch.cube = town.world.cube
			layer.add_child(patch)
			var detail = Detail.new(other)
			detail.hillside(Vector2(c*Mountain.TILE),self)
			detail.finish(patch)
			build.draw(self,patch,c)
			water.draw(self,patch,c)
			mines.draw(self,patch,c)
			flora.draw(self,patch,c)
			beasts.draw(self,patch,c)
			village.draw(self,patch,c)
			market.draw(self,patch,c)
			trials.draw(self,patch,c)
			if sanctuary:
				var altar = key(town.precinct.GROUNDS['御神镜']+Vector2(2,-2))
				if c==chunk(altar):
					build.carpentry.draw(patch,altar,height(altar),'神龛',0)
					patch.glow(altar.x,height(altar)+1,altar.z,'a3eeff' if other else 'ffd777',3.)
			patch.finish()
			if patch.lamps: town.climate.light_minute = -1

func tick(delta: float):
	var next = chunk(key(player))
	if redraw or changed_chunks or center != next: _stream(next)
	var k = target()
	cursor.visible = not town.precinct.inside and not town.bag.building
	if town.bag.building: return
	cursor.position = Vector3(k.x,ground(pos(k))+.09,k.z)
	if town.commands.visible or town.atlas.visible or naming: return
	advance(delta*1.2*town.speed)
	build.tick(self,delta)
	water.tick(self,delta)
	beasts.tick(self,delta)
	hint_in -= delta
	if hint_in<=0:
		hint_in = .35
		town.controls_dirty = true
