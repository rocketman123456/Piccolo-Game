extends RefCounted

const Street = preload('res://street.gd')
const TURN = .12
const RETURN = .4
var target := ''
var toward := Vector2.DOWN
var partner := 0
var preparing := false
var remaining := 0.0
var held_input := Vector2.ZERO
var motion := ''
var elapsed := 0.0
var duration := 0.0
var impact := 0.0
var pending: Callable
var mobile := false

# A preview already changed the model (construction). A timed operation owns
# its callback until impact; recovery can be interrupted without undoing it.
func perform(clip: String, offset: Vector2, effect: Callable, seconds: float, hit: float):
	mobile = false
	motion = clip
	if offset: toward = offset.normalized()
	elapsed = 0.0
	duration = seconds
	impact = seconds*hit
	pending = effect

func tool(clip: String,offset: Vector2,seconds: float):
	if pending.is_valid(): return
	# Repeated strokes during a drag must reach contact before restarting.
	if mobile and motion == clip and elapsed < duration*.75:
		toward = offset.normalized()
		return
	perform(clip,offset,Callable(),seconds,0.)
	mobile = true

func cancel():
	motion = ''
	mobile = false
	pending = Callable()

func advance(delta: float) -> Callable:
	elapsed += delta
	if elapsed >= duration:
		motion = ''
		mobile = false
	if elapsed < impact or not pending.is_valid(): return Callable()
	var effect = pending
	pending = Callable()
	return effect

func frame() -> int:
	var step := int(4*elapsed/duration)
	return [1,2,2,1][step] if motion == 'inspect' else step

func start(who: String, offset: Vector2, heading: Vector2, moving: bool, input: Vector2):
	target = who
	partner = Street.NAMES.find(who)+1
	toward = offset.normalized() if offset else heading
	held_input = input
	preparing = true
	remaining = TURN if moving or heading.dot(toward) < .707 or not partner else 0.0

func release():
	target = ''
	remaining = RETURN if partner else (0.0 if preparing else .1)
	preparing = false

func tick(delta: float, input: Vector2) -> bool:
	remaining = maxf(0,remaining-delta)
	if not preparing:
		if not target and not remaining: partner = 0
		return false
	# A held run direction is not a new request to walk away.
	if not input: held_input = Vector2.ZERO
	elif not held_input or input.normalized().dot(held_input.normalized()) < .5:
		release()
		return false
	if remaining: return false
	preparing = false
	return true

func inspection() -> int:
	if partner: return 0
	if not target: return ceili(remaining*20)
	if preparing: return int((TURN-remaining)*2/TURN)
	return 2
