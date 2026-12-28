extends Node

const DIRECTIONS = {JOY_BUTTON_DPAD_UP:KEY_UP,JOY_BUTTON_DPAD_DOWN:KEY_DOWN,JOY_BUTTON_DPAD_LEFT:KEY_LEFT,JOY_BUTTON_DPAD_RIGHT:KEY_RIGHT}
var town
var active = false
var device = -1
var stick = Vector2.ZERO
var running = false
var working = false
var held = 0
var repeat_in = 0.0
var horizontal = 0
var trigger_down = [false,false]

func _ready():
	town = get_parent()
	Input.joy_connection_changed.connect(connection)

func connection(id: int,connected: bool):
	if not connected and device == id: reset()

func reset():
	device = -1
	working = false
	stick = Vector2.ZERO
	running = false
	horizontal = 0
	trigger_down.fill(false)
	held = 0
	set_active(false)

func set_active(value: bool):
	if active == value: return
	active = value
	town.update_controls()
	town.pack.gamepad = active
	town.pack.queue_redraw()
	if town.styling:
		town.dresser.gamepad = active
		town.dresser.queue_redraw()

func navigating() -> bool:
	return navigating_except_build() or town.cabin.editing

func direction(code: int):
	if code == held: return
	held = code
	repeat_in = .34
	if held: arrow(held)

func arrow(code: int):
	if town.session.pending.is_valid(): return
	if town.styling:
		town.dresser.navigate(code)
	elif navigating(): town.key(code)
	elif not town.mystery:
		if trigger_down[0]: town.select_plot(code)
		else: town.key(code)

func cycle(step: int):
	if town.hotbar.stage or town.cabin.tool:
		if town.hotbar.stage: town.key(KEY_LEFT if step < 0 else KEY_RIGHT)
		return
	var bag = town.bag
	var at = bag.find_slot(bag.selected)
	var capacity = bag.slots.size()
	for i in capacity:
		at = posmod(at+step,capacity)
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
	if button == JOY_BUTTON_A: working = event.pressed and not navigating() and not town.mystery
	if button in DIRECTIONS:
		direction(DIRECTIONS[button] if event.pressed else 0)
		return
	if button == JOY_BUTTON_B: running = event.pressed and not navigating() and not town.session.pending.is_valid()
	if event.pressed:
		held = 0
		var before = navigating()
		press(button)
		if before != navigating():
			stick = Vector2.ZERO
			running = false

func axis(id: int,value: float):
	if id in [JOY_AXIS_TRIGGER_LEFT,JOY_AXIS_TRIGGER_RIGHT]:
		var side = 0 if id == JOY_AXIS_TRIGGER_LEFT else 1
		if value < .3: trigger_down[side] = false
		elif value >= .65 and not trigger_down[side]:
			trigger_down[side] = true
			if town.cabin.editing and not navigating_except_build() and not town.session.pending.is_valid():
				town.pad_button(town.Interaction.LT if side == 0 else town.Interaction.RT)
	elif id == JOY_AXIS_RIGHT_X:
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
	return town.atlas.visible or town.commands.visible or town.styling or town.pack.visible

func press(button: int):
	if town.atlas.visible:
		match button:
			JOY_BUTTON_LEFT_STICK: town.key(KEY_M)
			JOY_BUTTON_Y: town.key(KEY_TAB)
			JOY_BUTTON_B: town.key(KEY_ESCAPE)
			JOY_BUTTON_A: town.key(KEY_ENTER)
			JOY_BUTTON_X: town.key(KEY_X)
		return
	if town.commands.visible:
		if button == JOY_BUTTON_A: town.key(KEY_ENTER)
		elif button in [JOY_BUTTON_B,JOY_BUTTON_START]: town.key(KEY_ESCAPE)
		return
	if town.styling:
		if button == JOY_BUTTON_B: town.key(KEY_ESCAPE)
		elif button == JOY_BUTTON_A: town.dresser.navigate(KEY_ENTER)
		elif button in [JOY_BUTTON_LEFT_SHOULDER,JOY_BUTTON_RIGHT_SHOULDER]: town.dresser.navigate(KEY_UP if button == JOY_BUTTON_LEFT_SHOULDER else KEY_DOWN)
		return
	if town.session.pending.is_valid() or town.session.preparing:
		if button == JOY_BUTTON_B: town.key(KEY_ESCAPE)
		elif button == JOY_BUTTON_BACK: town.key(KEY_TAB)
		return
	if button == JOY_BUTTON_B and town.cabin.editing and not town.pack.visible and town.hotbar.stage != 1:
		town.key(town.Interaction.PICK_TOOL)
		return
	if button == JOY_BUTTON_START or (button == JOY_BUTTON_B and town.cabin.editing and not town.pack.visible):
		town.key(KEY_V)
		return
	if button in [JOY_BUTTON_LEFT_SHOULDER,JOY_BUTTON_RIGHT_SHOULDER]:
		var step = -1 if button == JOY_BUTTON_LEFT_SHOULDER else 1
		if town.pack.visible:
			if town.pack.adjustable(): town.key(KEY_BRACKETLEFT if step < 0 else KEY_BRACKETRIGHT)
			else: town.key(KEY_Q if step < 0 else KEY_E)
		elif town.cabin.demolishing: town.key(KEY_PAGEDOWN if step < 0 else KEY_PAGEUP)
		elif not town.mystery: cycle(step)
		return
	if button == JOY_BUTTON_B and town.mystery and town.story.calendar:
		town.key(KEY_J)
		return
	town.pad_button(button)
