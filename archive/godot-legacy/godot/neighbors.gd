extends RefCounted

const Pixels = preload('res://pixels.gd')
const Looks = preload('res://looks.gd')
const COMMUNITY = preload('res://data/story/neighborhood.tres')
const REACH = 1.45
# Group pedestrians for the outdoor tick; map interiors by stable shop id.
const Neighbor = preload('res://data/story/neighbor.gd')
static var profiles: Array[Neighbor] = []
static var NAMES: Array[String] = []
static var counters := {}
static var walkers := 0

static func _static_init():
	for profile in COMMUNITY.entries:
		if profile.shop_id < 0:
			assert(not profile.route.is_empty())
			profiles.append(profile)
	walkers = profiles.size()
	for profile in COMMUNITY.entries:
		if profile.shop_id >= 0:
			assert(not counters.has(profile.shop_id))
			counters[profile.shop_id] = profiles.size()
			profiles.append(profile)
	for profile in profiles:
		assert(profile.appearance.size() == Looks.FIELDS.size())
		assert(profile.weekend.size() == 4 and profile.school_days.size() == 4)
		NAMES.append(profile.title)

class Resident:
	var artist: Pixels
	var sprite: Sprite3D
	var shadow: MeshInstance3D
	var pos: Vector2
	var stop := 0
	var pause := 0.0
	var stride := 0.0
	var gaze := Vector2.DOWN

var residents: Array[Resident] = []
var slot := 1
var weekday := 0
var first := 0
var limit := walkers
var nearby := ''

func _init():
	for i in NAMES.size():
		var person = Resident.new()
		residents.append(person)
	for lot in preload('res://estate_plan.gd').lots():
		if not lot.clerk: continue
		var i = counters[lot.id]
		var offset = profiles[i].counter
		residents[i].pos = lot.center+lot.facing.orthogonal()*offset.x+lot.facing*offset.y
		residents[i].gaze = lot.facing
	_schedule(0,1)

func setup(world):
	for i in residents.size():
		var person = residents[i]
		if not person.artist:
			var recipe = {}
			for field in Looks.FIELDS: recipe[field] = profiles[i].appearance[recipe.size()]
			person.artist = Pixels.new(recipe)
		person.sprite = world.portrait(person.artist.frame(0,0,''),Pixels.PIXEL_SIZE)
		person.shadow = world.caster(person.sprite,world.sun_yaw)
		person.sprite.hide()
		person.shadow.hide()
	_show_area(world.shops.active,true)

func _schedule(day: int,at: int):
	weekday = day%7
	slot = at
	for i in walkers:
		var person = residents[i]
		var route = profiles[i].route
		person.stop = (i+slot+weekday)%route.size()
		person.pos = route[person.stop]
		person.gaze = Vector2.DOWN
		person.stride = 0.0
		person.pause = .35*((i+slot)%5)

func _show_area(home,refresh: bool):
	var start = 0
	var stop = walkers
	if home:
		stop = 0
		if home.visible_level == 0 and home.address.clerk:
			start = counters[home.shop_id]
			stop = start+1
	if not refresh and first == start and limit == stop: return
	first = start
	limit = stop
	for i in residents.size():
		var visible_here = i >= first and i < limit
		var person = residents[i]
		person.sprite.visible = visible_here
		person.shadow.visible = visible_here
		if visible_here:
			person.sprite.position = Vector3(person.pos.x,home.DECK if home else .07,person.pos.y)
			person.shadow.position = person.sprite.position-Vector3.UP*.035

func _walk(person: Resident,i: int,delta: float):
	if person.pause > 0:
		person.pause = maxf(0,person.pause-delta)
		return
	var profile = profiles[i]
	var route = profile.route
	var next = posmod(person.stop+(1 if weekday < 2 else -1),route.size())
	var end: Vector2 = route[next]
	var offset = end-person.pos
	var distance = profile.pace*delta
	if offset.length_squared() <= distance*distance:
		person.pos = end
		person.stop = next
		person.pause = 1.2+.6*((i+next)%4)+(.9 if slot == 3 else 0.0)
		person.stride = 0.0
		person.gaze = Vector2.DOWN if next >= 2 else Vector2.UP
	else:
		person.gaze = offset.normalized()
		person.pos += person.gaze*distance
		person.stride = fposmod(person.stride+distance/1.85,1.0)
	person.sprite.position = Vector3(person.pos.x,.07,person.pos.y)
	person.shadow.position = person.sprite.position-Vector3.UP*.035

func _pose(person: Resident,view: Vector2,walking: bool):
	var side = absf(view.x) > absf(view.y)
	var mirror = side and view.x < 0
	var actor = person.sprite
	if actor.flip_h != mirror:
		actor.flip_h = mirror
		person.shadow.mesh.material.set_shader_parameter('mirror',mirror)
	var direction = 2 if side else int(view.y < 0)
	var texture = person.artist.frame(direction,int(person.stride*8) if walking else 0,'walk' if walking else '')
	if actor.texture != texture:
		actor.texture = texture
		actor.material_override.set_shader_parameter('pigment',texture)
		person.shadow.mesh.material.set_shader_parameter('mask',texture)

func tick(town,delta: float):
	var story = town.story
	var changed = slot != story.slot or weekday != story.day%7
	if changed: _schedule(story.day,story.slot)
	_show_area(town.world.shops.active,changed)
	var frozen = story.text != '' or story.calendar or town.session.preparing or town.commands.visible or town.atlas.visible or town.pack.visible or town.styling
	var upright: Basis = town.actors[0].basis
	for i in range(first,limit):
		var person = residents[i]
		var actor = person.sprite
		var to_player: Vector2 = town.player-person.pos
		var greeting = to_player.length_squared() <= REACH*REACH
		var strolling = not frozen and not greeting and i < walkers
		if strolling: _walk(person,i,delta)
		actor.basis = upright
		var gaze = to_player if greeting and to_player else person.gaze
		_pose(person,gaze.rotated(town.camera.angle),strolling and person.stride > 0)
		# Fade a foreground silhouette rather than covering the player.
		var gap: Vector2 = (person.pos-town.player).rotated(town.camera.angle)
		var opacity = .32 if absf(gap.x) < .65 and gap.y >= 0 and gap.y < 2.6 else 1.0
		if actor.modulate.a != opacity:
			actor.modulate.a = move_toward(actor.modulate.a,opacity,1.0 if delta == 0 else delta*6)
			actor.material_override.set_shader_parameter('opacity',actor.modulate.a)
	var current = target(town.player)
	if nearby != current:
		nearby = current
		town.controls_dirty = true

func target(p: Vector2) -> String:
	var nearest = REACH*REACH
	var result = ''
	for i in range(first,limit):
		var d = p.distance_squared_to(residents[i].pos)
		if d <= nearest:
			nearest = d
			result = NAMES[i]
	return result

func point(who: String) -> Vector2:
	return residents[NAMES.find(who)].pos

func chat(who: String) -> String:
	var profile = profiles[NAMES.find(who)]
	return profile.school_days[slot] if weekday >= 2 else profile.weekend[slot]
