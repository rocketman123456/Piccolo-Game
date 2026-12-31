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
	var prefix = 'user://honmachi-%d-%d-' % [OS.get_process_id(),Time.get_ticks_usec()]
	town.journal = preload('res://core/save/journal.gd').new(prefix)
	root.add_child(town)
	town.set_process(false)
	town.set_physics_process(false)
	town.step(0)
	assert(town.player == Plan.STATION and town.night_rain and town.persistence and town.wild)
	town.key(KEY_M)
	assert(town.atlas.visible and town.minimap.district == Plan.HONMACHI)
	town.atlas.toggle_overview()
	assert(not town.atlas.overview and town.minimap.street_frame == Plan.TOWN)
	town.atlas.close()
	for x in [-111,-75,-29]:
		for z in range(15,26): assert(town.passable(Vector2(x,z),town.player,town.cabin))
	for p in [Vector2(-85,-54),Vector2(-95,20),Vector2(-118,32),Vector2(-125,0),Vector2(-75,48)]:
		assert(not town.passable(p,town.player,town.cabin))
	var buildings = []
	for lot in Plan.lots():
		if lot.section != Plan.HONMACHI: continue
		assert(Plan.TOWN.encloses(lot.bounds),lot.title)
		for other in buildings: assert(not lot.bounds.intersects(other.bounds),lot.title+other.title)
		buildings.append(lot)
		visit(lot.title,lot.door)
		assert(town.world.shops.active.address == lot,lot.title)
	for label in Local.SIGHTS:
		assert(Plan.TOWN.has_point(Local.SIGHTS[label]),label)
		visit(label,Local.SIGHTS[label])
		assert(town.story.target(town.player) == label,label)
		town.story.open(label)
		assert(town.story.text == Local.NOTES[label])
		town.story.text = ''
	town.minimap.guide('标记点',Plan.START)
	assert(not town.minimap.route and '传送' in town.minimap.status)
	town.travel.go(2)
	assert(town.player == Plan.START)
	town.travel.go(3)
	assert(town.player == Plan.STATION and town.entry_time == 0)
	town.key(KEY_R)
	assert(not town.night_rain)
	print('Honmachi: %d buildings, %d sights, three bridges, cross-town return OK' % [buildings.size(),Local.SIGHTS.size()])
	town.free()
	for file in DirAccess.get_files_at('user://'):
		if file.begins_with(prefix.get_file()): DirAccess.remove_absolute('user://'+file)
	quit()
