extends Node

const DIRECTIONS = {JOY_BUTTON_DPAD_UP:KEY_UP,JOY_BUTTON_DPAD_DOWN:KEY_DOWN,JOY_BUTTON_DPAD_LEFT:KEY_LEFT,JOY_BUTTON_DPAD_RIGHT:KEY_RIGHT}
var town
var active = false
var device = -1
var stick = Vector2.ZERO
var running = false
var held = 0
var repeat_in = 0.0
var horizontal = 0

func _ready():
	town = get_parent()
	Input.joy_connection_changed.connect(connection)

func connection(id: int,connected: bool):
	if not connected and device == id: reset()

func reset():
	device = -1
	stick = Vector2.ZERO
	running = false
	horizontal = 0
	held = 0
	set_active(false)

func set_active(value: bool):
	if active == value: return
	active = value
	town.update_controls()
	town.pack.gamepad = active
	town.pack.queue_redraw()
	town.dresser.gamepad = active
	town.dresser.queue_redraw()

func navigating() -> bool:
	return town.commands.visible or town.dresser.visible or town.pack.visible or town.cabin.editing

func direction(code: int):
	if code == held: return
	held = code
	repeat_in = .34
	if held: arrow(held)

func arrow(code: int):
	if town.pending.is_valid(): return
	if town.dresser.visible:
		town.dresser.navigate(code)
	elif navigating(): town.key(code)
	elif not town.mystery:
		if code == KEY_UP: town.key(KEY_C)
		elif code == KEY_DOWN: town.key(KEY_I)
		else: cycle(-1 if code == KEY_LEFT else 1)

func cycle(step: int):
	var bag = town.bag
	var at = bag.slots.find(bag.selected)
	for i in 24:
		at = posmod(at+step,24)
		var id = bag.slots[at]
		if id < 0 or (not bag.building and not bag.items[id]): continue
		bag.equip(at)
		town.selection_changed()
		return

func _process(delta: float):
	if not held: return
	repeat_in -= delta
	if repeat_in <= 0:
		repeat_in = .095
		if navigating(): arrow(held)

func _input(event: InputEvent):
	if event is InputEventKey or event is InputEventMouseButton:
		if event.pressed and active: reset()
		return
	if not (event is InputEventJoypadButton or event is InputEventJoypadMotion): return
	get_viewport().set_input_as_handled()
	if event is InputEventJoypadMotion and absf(event.axis_value) < .3 and device != event.device: return
	if device != event.device:
		reset()
		device = event.device
	set_active(true)
	if event is InputEventJoypadMotion:
		axis(event.axis,event.axis_value)
		return
	var button = event.button_index
	if button in DIRECTIONS:
		direction(DIRECTIONS[button] if event.pressed else 0)
		return
	if button == JOY_BUTTON_B: running = event.pressed and not navigating() and not town.pending.is_valid()
	if event.pressed:
		held = 0
		var before = navigating()
		press(button)
		if before != navigating():
			stick = Vector2.ZERO
			running = false

func axis(id: int,value: float):
	if id == JOY_AXIS_RIGHT_X:
		var next = signi(int(value*1.6))
		if next != horizontal and next and not navigating_except_build(): town.key(KEY_Q if next < 0 else KEY_E)
		horizontal = next
	elif id == JOY_AXIS_LEFT_X or id == JOY_AXIS_LEFT_Y:
		stick[id] = value if absf(value) > .28 else 0.0
		if not navigating(): return
		if stick.length() < .55: direction(0)
		elif absf(stick.x) > absf(stick.y): direction(KEY_LEFT if stick.x < 0 else KEY_RIGHT)
		else: direction(KEY_UP if stick.y < 0 else KEY_DOWN)

func navigating_except_build() -> bool:
	return town.commands.visible or town.dresser.visible or town.pack.visible

func press(button: int):
	if town.commands.visible:
		if button == JOY_BUTTON_A: town.key(KEY_ENTER)
		elif button in [JOY_BUTTON_B,JOY_BUTTON_START]: town.key(KEY_ESCAPE)
		return
	if town.dresser.visible:
		if button == JOY_BUTTON_B: town.key(KEY_ESCAPE)
		elif button == JOY_BUTTON_A: town.dresser.navigate(KEY_ENTER)
		elif button in [JOY_BUTTON_LEFT_SHOULDER,JOY_BUTTON_RIGHT_SHOULDER]: town.dresser.navigate(KEY_UP if button == JOY_BUTTON_LEFT_SHOULDER else KEY_DOWN)
		return
	if button == JOY_BUTTON_RIGHT_STICK and town.cabin.editing and not town.pack.visible:
		town.key(KEY_COMMA)
		return
	if button == JOY_BUTTON_START:
		town.key(KEY_V)
		return
	if town.pending.is_valid():
		if button == JOY_BUTTON_B: town.key(KEY_ESCAPE)
		return
	var back = button == JOY_BUTTON_LEFT_SHOULDER
	var shoulder = back or button == JOY_BUTTON_RIGHT_SHOULDER
	if town.pack.visible:
		var pack = town.pack
		if shoulder and pack.amount.editable: pack.amount.value += -1 if back else 1
		elif button == JOY_BUTTON_A:
			if pack.moving >= 0: town.key(KEY_M)
			elif pack.editing or pack.item_at(pack.cursor) in pack.Bag.TOOLS: town.key(KEY_F)
			else: pack.move_amount()
		elif button == JOY_BUTTON_B: town.key(KEY_ESCAPE)
		elif button == JOY_BUTTON_X: town.key(KEY_X)
		elif button == JOY_BUTTON_Y: town.key(KEY_T if not pack.editing else KEY_M)
		return
	if button == JOY_BUTTON_BACK and not town.cabin.editing:
		town.key(KEY_TAB)
	elif town.mystery:
		if button == JOY_BUTTON_A: town.key(KEY_1 if town.story.choice else KEY_F)
		elif button == JOY_BUTTON_X: town.key(KEY_2 if town.story.choice else KEY_T)
		elif button == JOY_BUTTON_Y or (button == JOY_BUTTON_B and town.story.calendar): town.key(KEY_J)
	elif shoulder: cycle(-1 if back else 1)
	elif button == JOY_BUTTON_A: town.key(KEY_F)
	elif button == JOY_BUTTON_Y: town.key(KEY_I)
	elif button == JOY_BUTTON_X: town.key(KEY_R if town.cabin.editing else KEY_B)
	elif button == JOY_BUTTON_B and town.cabin.editing: town.key(KEY_V)
