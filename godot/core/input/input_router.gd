extends RefCounted

# These IDs are the existing model protocol. Only InputMap sees physical keys.
const ARROWS = [KEY_UP,KEY_DOWN,KEY_LEFT,KEY_RIGHT]
const Cabin = preload('res://cabin.gd')
const Interaction = preload('res://interaction.gd')
const NAVIGATION = {&'navigate_up':KEY_UP,&'navigate_down':KEY_DOWN,&'navigate_left':KEY_LEFT,&'navigate_right':KEY_RIGHT}
const FIELD = {&'field_interact':KEY_F,&'inventory':KEY_I,&'build':KEY_B,&'craft':KEY_C,&'calendar':KEY_J,&'map':KEY_M,&'save_menu':KEY_F5,&'music':KEY_F3}
const VIEW = {&'rotate_left':KEY_Q,&'rotate_right':KEY_E,&'panorama':KEY_F2,&'place_house':Cabin.HOUSE,&'furnish':Cabin.FURNISH,&'wall_view':Cabin.WALL_VIEW}
const SIZE = {&'decrease':KEY_MINUS,&'increase':Cabin.WIDER,&'shorten':Cabin.SHORTER,&'lengthen':Cabin.LONGER,&'lower_sill':KEY_BRACKETLEFT,&'raise_sill':KEY_BRACKETRIGHT}

static func plot_modifier(event: InputEventKey) -> bool:
	if Input.is_action_pressed(&'run'): return true
	# Viewport-local events (including accessibility keyboards) carry modifiers inline.
	if event.shift_pressed:
		for key in InputMap.action_get_events(&'run'):
			if key is InputEventKey and key.keycode == KEY_SHIFT: return true
	return false

static func command(town,event: InputEventKey) -> int:
	if not event.pressed or event.alt_pressed or event.meta_pressed or event.ctrl_pressed: return 0
	for action in NAVIGATION:
		if event.is_action(action): return NAVIGATION[action]
	if event.echo and not (event.is_action(&'decrease') or event.is_action(&'increase')): return 0
	var confirm = event.is_action(&'confirm')
	var accept = confirm or event.is_action(&'interact')
	var back = event.is_action(&'cancel')
	if town.atlas.visible:
		if accept: return KEY_ENTER
		if event.is_action(&'map'): return KEY_M
		if event.is_action(&'delete_marker'): return KEY_X
		if event.is_action(&'rotate_piece'): return KEY_R
		if event.is_action(&'lower_sill'): return KEY_BRACKETLEFT
		if event.is_action(&'raise_sill'): return KEY_BRACKETRIGHT
		if event.is_action(&'notebook'): return KEY_TAB
		if event.is_action(&'rotate_left') or event.is_action(&'rotate_right'): return KEY_Q
		return KEY_ESCAPE if back else 0
	if town.commands.visible or town.styling:
		if accept: return KEY_ENTER
		return KEY_ESCAPE if back else 0
	if back:
		if town.pack.visible or town.session.pending.is_valid(): return KEY_ESCAPE
		if town.cabin.editing: return KEY_V if town.hotbar.stage == 1 else Interaction.PICK_TOOL
		if town.mystery and town.story.calendar: return KEY_J
		return KEY_ESCAPE
	if event.is_action(&'notebook'): return KEY_V
	if town.pack.visible:
		if accept:
			if town.pack.moving >= 0: return KEY_M
			return KEY_F if town.pack.transfer.disabled else Interaction.TRANSFER
		if event.is_action(&'increase'): return KEY_PAGEUP if plot_modifier(event) else KEY_BRACKETRIGHT
		if event.is_action(&'decrease'): return KEY_PAGEDOWN if plot_modifier(event) else KEY_BRACKETLEFT
		return 0
	if event.keycode == KEY_F12 and town.development and not town.cabin.editing:
		if town.session.preparing or town.session.pending.is_valid() or (town.wild and town.wild.naming): return 0
		if town.mystery and (town.story.text or town.story.calendar): return 0
		return KEY_F12
	if town.wild:
		if not town.mystery and not town.cabin.editing and event.keycode>=KEY_1 and event.keycode<=KEY_8: return event.keycode
		for action in FIELD:
			if event.is_action(action): return FIELD[action]
	for action in VIEW:
		if event.is_action(action): return VIEW[action]
	if town.mystery and event.is_action(&'closeup'): return KEY_F4
	if town.street_visit and event.is_action(&'toggle_weather'): return KEY_R
	if town.mystery:
		if town.preview_wild and event.is_action(&'inventory'): return KEY_I
		if event.is_action(&'map'): return KEY_M
		if event.is_action(&'field_interact'): return KEY_F
		if event.is_action(&'calendar'): return KEY_J
		if event.is_action(&'street_wait'): return KEY_T
	if town.cabin.editing and not town.hotbar.stage and not town.cabin.demolishing:
		if event.is_action(&'rotate_piece'): return KEY_R
		if not town.cabin.tool:
			for action in SIZE:
				if event.is_action(action): return SIZE[action]
	if not accept: return 0
	if town.mystery and town.story.choice: return KEY_2 if confirm else KEY_1
	if town.cabin.editing and not town.hotbar.stage and confirm: return KEY_B
	return KEY_F
