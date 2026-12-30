extends RefCounted

const Plan = preload('res://estate_plan.gd')
const REGIONS = ['北山','旧商街','住宅区','鸣坂本町']
const STREET_STOPS = [Vector2(-3.1,-.65),Plan.START,Plan.STATION]
var town

func _init(scene):
	town = scene

func current() -> int:
	if not town.mystery: return 0
	match Plan.zone(town.player):
		0: return 1
		Plan.HONMACHI: return 3
		_: return 2

func open():
	if town.session.preparing or town.session.pending.is_valid() or (town.mystery and town.story.text): return
	if town.precinct.other:
		town.tell('山道消失在雾中 · 请回山顶照御神镜')
		return
	town.atlas.open(true)

func go(index: int):
	if not town.wild and not town.street_visit and (index == 0 or not town.mystery):
		town.key(KEY_TAB)
		if index <= 1: return
	if index == 0:
		town.return_mountain()
		return
	var destination: Vector2 = STREET_STOPS[index-1]
	if not town.mystery:
		town.visit_street(destination)
		return
	# The three urban stops share one streamed scene. Leave the old house at
	# ground level so its next visitor won't inherit a staircase or upper floor.
	var home = town.world.shops.active
	if home:
		home.ramp = null
		home.storey = 0
		home.update_view(home.lot_bounds.end+Vector2.ONE)
	town.commands.dismiss()
	town.story.calendar = false
	town.session = town.Session.new()
	town.positions[1] = destination
	town.player = destination
	town.street_floor = 0
	town.facing = 0
	town.heading = Vector2.DOWN.rotated(-town.quarter*PI/2)
	town.stride = 0.0
	town.remaining = 0.0
	town.controls_dirty = true
	town.autosave_due = town.persistence
	town.minimap.refresh()
	town.climate.invalidate()
	town.simulate(0)
	town.finish_entry()
	town.camera.reset_focus()
	town.present(0)
	town.enter_region()
	town.sounds.play('page')
