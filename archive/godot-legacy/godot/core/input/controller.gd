extends Node

const Bindings = preload('res://core/input/bindings.gd')
const Router = preload('res://core/input/input_router.gd')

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
	if town.commands.visible: town.commands.show_device(active)
	town.pack.gamepad = active
	town.pack.queue_redraw()
	if town.styling:
		town.dresser.gamepad = active
		town.dresser.queue_redraw()

func movement() -> Vector2:
	if active or stick: return stick
	return Input.get_vector(&'move_left',&'move_right',&'move_up',&'move_down')

func is_running() -> bool:
	return running if active else Input.is_action_pressed(&'run')

func is_working() -> bool:
	return working or (not active and Input.is_action_pressed(&'interact'))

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
	elif not town.mystery or (town.wild and code in [KEY_UP,KEY_DOWN]):
		if trigger_down[0] and not town.wild: town.select_plot(code)
		else: town.key(code)

func cycle(step: int):
	if town.wild and not town.cabin.editing:
		town.wild.ui.cycle(town.wild,step)
		return
	if town.hotbar.stage or town.cabin.tool:
		if town.hotbar.stage: town.key(KEY_LEFT if step < 0 else KEY_RIGHT)
		return
	if town.cabin.editing and town.hotbar.tool == town.Cabin.FURNISH:
		town.hotbar.cycle_furniture(step)
		town.selection_changed()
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
	if town.entry_time >= 0 and not town.commands.visible and not event.is_echo():
		if event is InputEventJoypadMotion:
			if absf(event.axis_value) > .3: town.finish_entry()
		elif event.is_pressed(): town.finish_entry()
	if town.wild and town.wild.naming: return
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
		axis(event)
		return
	if event.is_action(&'run'): running = event.pressed and not navigating() and not town.session.pending.is_valid()
	var field = Router.field_context(town)
	if field and event.pressed:
		var command = Router.field_command(event)
		if command:
			town.key(command)
			return
	for button in Bindings.PAD_ACTIONS:
		if field and event.pressed and button in [JOY_BUTTON_DPAD_UP,JOY_BUTTON_DPAD_DOWN]: continue
		if event.is_action(Bindings.PAD_ACTIONS[button]):
			handle_button(button,event.pressed)
			return
	if not event.pressed or navigating(): return
	if event.is_action(&'debug_tools'): town.perform(&'debug_tools')
	elif event.is_action(&'toggle_weather') and town.mystery and town.wild: town.perform(&'toggle_weather')
	elif town.wild:
		for action in Bindings.SLOTS:
			if event.is_action(action):
				town.perform(action)
				return
		for action in Router.FIELD:
			if event.is_action(action):
				town.perform(action)
				return

func handle_button(button: int,pressed: bool):
	if button == JOY_BUTTON_A: working = pressed and not navigating() and not town.mystery
	if button in DIRECTIONS:
		direction(DIRECTIONS[button] if pressed else 0)
		return
	if pressed:
		held = 0
		var before = navigating()
		press(button)
		if before != navigating():
			stick = Vector2.ZERO
			running = false

func axis(event: InputEventJoypadMotion):
	if event.is_action(&'aim') or event.is_action(&'finish'):
		var side = 0 if event.is_action(&'aim') else 1
		var action = &'aim' if side == 0 else &'finish'
		if absf(event.axis_value) < .3: trigger_down[side] = false
		elif event.is_action_pressed(action) and not trigger_down[side]:
			trigger_down[side] = true
			if town.cabin.editing and not navigating_except_build() and not town.session.pending.is_valid():
				town.pad_button(Bindings.LT if side == 0 else Bindings.RT)
		return
	if event.is_action(&'rotate_left') or event.is_action(&'rotate_right'):
		var next = int(event.is_action_pressed(&'rotate_right'))-int(event.is_action_pressed(&'rotate_left'))
		if next != horizontal and next and not navigating_except_build(): town.key(KEY_Q if next < 0 else KEY_E)
		horizontal = next
		return
	if event.is_action(&'move_left') or event.is_action(&'move_right'):
		stick.x = absf(event.axis_value)*(int(event.is_action_pressed(&'move_right'))-int(event.is_action_pressed(&'move_left')))
	elif event.is_action(&'move_up') or event.is_action(&'move_down'):
		stick.y = absf(event.axis_value)*(int(event.is_action_pressed(&'move_down'))-int(event.is_action_pressed(&'move_up')))
	else: return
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
			JOY_BUTTON_RIGHT_STICK: town.key(KEY_R)
			JOY_BUTTON_LEFT_SHOULDER: town.key(KEY_BRACKETLEFT)
			JOY_BUTTON_RIGHT_SHOULDER: town.key(KEY_BRACKETRIGHT)
			JOY_BUTTON_Y: town.key(KEY_TAB)
			JOY_BUTTON_BACK: town.key(KEY_Q)
			JOY_BUTTON_B: town.key(KEY_ESCAPE)
			JOY_BUTTON_A: town.key(KEY_ENTER)
			JOY_BUTTON_X: town.key(KEY_X)
		return
	if town.commands.visible:
		if button == JOY_BUTTON_A: town.perform(&'confirm')
		elif button in [JOY_BUTTON_B,JOY_BUTTON_START]: town.perform(&'cancel')
		elif button in [JOY_BUTTON_LEFT_SHOULDER,JOY_BUTTON_RIGHT_SHOULDER]: town.commands.flip(-1 if button == JOY_BUTTON_LEFT_SHOULDER else 1)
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
		elif not town.mystery or town.wild and not town.story.text and not town.story.calendar: cycle(step)
		return
	if button == JOY_BUTTON_B and town.mystery and town.story.calendar:
		town.key(KEY_J)
		return
	town.pad_button(button)
