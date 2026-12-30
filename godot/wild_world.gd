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
var systems = [build,water,mines,flora,beasts,forge,village,market,trials]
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
var durability := {}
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

func start(scene,sync_time := true):
	town = scene
	if sync_time: town.story.sync_clock(minutes)
	for system in systems:
		if system.has_method('seed'): system.seed(self)

func snapshot() -> Dictionary:
	var state = {items=items.duplicate(),known=known.duplicate(),durability=durability.duplicate(),held=held,food=food,energy=energy,effects=effects.duplicate(),sanctuary=sanctuary}
	state.forge = forge.data.duplicate(true)
	state.pages = _pages.pack(self,state)
	return state

func restore(state: Dictionary):
	var groups = Pages.unpack(state)
	if not groups: return
	sanctuary = state.sanctuary
	for id in groups: get(id).data = groups[id]
	forge.data = state.forge.duplicate(true)
	for id in ['items','known','durability','effects']: set(id,state[id].duplicate())
	for id in ['held','food','energy']: set(id,state[id])

func count(id: String) -> int: return items.get(id,0)

func give(id: String,n: int = 1):
	items[id] = count(id)+n
	if durability.get(id,60)==0:
		items[id] -= 1
		durability.erase(id)
	known[id] = true

func take(id: String,n: int = 1) -> bool:
	if count(id) < n: return false
	flora.consume_grade(self,id,n)
	items[id] -= n
	if not items[id]:
		items.erase(id)
		if held == id: held = ''
	return true

func has(cost: Dictionary) -> bool:
	for id in cost:
		if count(id) < cost[id]: return false
	return true

func pay(cost: Dictionary) -> bool:
	if not has(cost): return false
	for id in cost: take(id,cost[id])
	return true

func text(cost: Dictionary) -> String:
	var parts = PackedStringArray()
	for id in cost: parts.append('%s %d/%d' % [id,count(id),cost[id]])
	return '　'.join(parts)

func tool(kind: String) -> int:
	for level in range(3,-1,-1):
		var id = GRADES[level]+kind
		if count(id) and durability.get(id,60)>0: return level
	return -1

func use_tool(kind: String,level: int = 1) -> bool:
	var grade = tool(kind)
	if grade < level: return false
	var id = GRADES[grade]+kind
	durability[id] = durability.get(id,60)-1
	if not durability[id] and count(id)>1:
		take(id)
		durability.erase(id)
	var cost = .75 if active('勤作') else 1.5
	if other and not active('护佑'): cost *= 1.25
	if not other and (hour >= 18 or hour < 6) and '南石灯' in town.precinct.seals: cost *= .75
	energy = maxf(0,energy-cost)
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

func available(k: Vector3i) -> bool:
	if not valid(k): return false
	for system in systems:
		if system.has_method('occupied') and system.occupied(self,k): return false
	return true

func blocked(p: Vector2) -> bool:
	if build.upstairs(self) and p.distance_squared_to(player)<1.: return build.blocks(self,p)
	if not town.precinct.bounds().has_point(p) or town.sacred_art.blocked(p) or town.cabin.blocked(p): return true
	if not walkable(p): return true

	for system in systems:
		if system.has_method('blocks') and system.blocks(self,p): return true
	return false

func height(k: Vector3i) -> float:
	if water.data.has('levels') and k in water.data.levels: return water.data.levels[k]
	return Mountain.height(k.x,k.z)

func walkable(p: Vector2,side = other) -> bool:
	var k = Vector3i(floori(p.x),int(side),floori(p.y))
	var cell = Vector3i(roundi(p.x),int(side),roundi(p.y))
	if water.pond(cell) and not water.paddy(cell): return build.ground(p,side)>=water.surface(self,cell)
	var d = p-p.floor()
	var h = height(k if d.x+d.y<=1 else k+Vector3i(1,0,1))
	var dx = height(k+Vector3i.RIGHT)-h
	var dz = height(k+Vector3i.BACK)-h
	return dx*dx+dz*dz <= .81 or build.ground(p,side)>=terrain_height(p,side)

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
	var end = minutes+amount
	var before = int(minutes)
	var schedule_changed = false
	while end >= (days+1)*1440:
		_vitals((days+1)*1440.0)
		forge.update(self)
		for system in systems:
			if system.has_method('day'): system.day(self)
		town.story.errands.morning(false)
		town.story.sync_clock(minutes)
		schedule_changed = true
		town.autosave_due = true
		town.clock.day_changed.emit(days)
		dirty()
	_vitals(end)
	forge.update(self)
	if int(end/60)!=floori(before/60.): market.settle(self)
	if before != int(end):
		if (town.story.sync_clock(end) or schedule_changed) and town.mystery:
			town.controls_dirty = true
			town.minimap.refresh()

func _vitals(end: float):
	var duration = end-minutes
	if duration<=0: return
	var drain = duration*.025
	if season=='冬': drain += .0125*maxf(0,end-maxf(minutes,effects.get('保暖',0)))
	var fed = duration*minf(1,food/drain)
	food = maxf(0,food-drain)
	var rested = clampf(effects.get('耐力',0)-minutes,0,duration)
	energy = minf(100,energy+duration*.015+fed*.075+rested*.09)
	town.minutes = end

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
	for system in systems:
		if system.has_method('reset'): system.reset(self)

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
			for system in systems:
				if system.has_method('draw'): system.draw(self,patch,c)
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
	cursor.visible = not town.precinct.inside
	cursor.position = Vector3(k.x,ground(pos(k))+.09,k.z)
	if town.commands.visible or town.atlas.visible or naming: return
	advance(delta*1.2*town.speed)
	for system in systems:
		if system.has_method('tick'): system.tick(self,delta)
	hint_in -= delta
	if hint_in<=0:
		hint_in = .35
		town.controls_dirty = true
