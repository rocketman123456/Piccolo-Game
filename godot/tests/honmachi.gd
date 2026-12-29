extends SceneTree

const Plan = preload('res://estate_plan.gd')
const Local = preload('res://honmachi.gd')
var town

func _initialize(): run.call_deferred()

func visit(label,goal):
	var map = town.minimap
	map.guide(label,goal)
	map.advance(240)
	town.step(0)
	assert(map.status == '已到达'+label,'%s %s %s' % [label,map.status,town.player])

func run():
	town = preload('res://honmachi_visit.tscn').instantiate()
	root.add_child(town)
	town.set_process(false)
	town.set_physics_process(false)
	town.step(0)
	assert(town.player == Plan.STATION and town.night_rain and not town.persistence)
	town.key(KEY_M)
	assert(town.atlas.visible and town.minimap.district == Plan.HONMACHI)
	town.atlas.toggle_overview()
	assert(town.minimap.street_frame.has_point(Plan.STATION))
	town.atlas.close()
	for x in [-122,-75,-31]:
		for z in range(15,26): assert(town.passable(Vector2(x,z),town.player,town.cabin))
	for p in [Vector2(-85,-54),Vector2(-95,20),Vector2(-129,34),Vector2(-145,0),Vector2(-75,60)]:
		assert(not town.passable(p,town.player,town.cabin))
	var buildings = []
	for lot in Plan.lots():
		if lot.section != Plan.HONMACHI: continue
		for other in buildings: assert(not lot.bounds.intersects(other.bounds),lot.title+other.title)
		buildings.append(lot)
		visit(lot.title,lot.door)
		assert(town.world.shops.active.address == lot,lot.title)
	for label in Local.SIGHTS:
		visit(label,Local.SIGHTS[label])
		assert(town.story.target(town.player) == label,label)
		town.story.open(label)
		assert(town.story.text == Local.NOTES[label])
		town.story.text = ''
	visit('标记点',Plan.START)
	visit('标记点',Plan.STATION)
	town.key(KEY_R)
	assert(not town.night_rain)
	print('Honmachi: %d buildings, %d sights, three bridges, cross-town return OK' % [buildings.size(),Local.SIGHTS.size()])
	quit()
