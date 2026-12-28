extends RefCounted

# Physical keys stop here. Scene models receive commands, never raw key events.
const ARROWS = [KEY_UP,KEY_DOWN,KEY_LEFT,KEY_RIGHT]
const Cabin = preload('res://cabin.gd')
const SIZE_KEYS = {KEY_MINUS:KEY_MINUS,KEY_EQUAL:Cabin.WIDER,KEY_PLUS:Cabin.WIDER,
	KEY_BRACKETLEFT:Cabin.SHORTER,KEY_BRACKETRIGHT:Cabin.LONGER,KEY_PAGEDOWN:KEY_BRACKETLEFT,KEY_PAGEUP:KEY_BRACKETRIGHT}

static func command(town,event: InputEventKey) -> int:
	var code = event.keycode
	if not event.pressed or event.alt_pressed or event.meta_pressed or event.ctrl_pressed: return 0
	if event.echo and code not in ARROWS and code not in [KEY_MINUS,KEY_EQUAL,KEY_PLUS]: return 0
	if code == KEY_KP_ENTER: code = KEY_ENTER
	var accept = code in [KEY_SPACE,KEY_ENTER]
	if code in ARROWS: return code
	if town.atlas.visible:
		if accept: return KEY_ENTER
		if code == KEY_DELETE: return KEY_X
		return code if code in [KEY_TAB,KEY_ESCAPE] else 0
	if town.commands.visible or town.styling:
		if accept: return KEY_ENTER
		return KEY_ESCAPE if code == KEY_ESCAPE else 0
	if code == KEY_ESCAPE:
		if town.pack.visible: return KEY_ESCAPE
		if town.cabin.editing:
			return KEY_V if town.hotbar.stage == 1 else preload('res://interaction.gd').PICK_TOOL
		if town.mystery and town.story.calendar: return KEY_J
		return KEY_ESCAPE
	if code == KEY_TAB: return KEY_V
	if town.pack.visible:
		if accept:
			if town.pack.moving >= 0: return KEY_M
			return KEY_F if town.pack.transfer.disabled else preload('res://interaction.gd').TRANSFER
		if code in [KEY_PLUS,KEY_EQUAL,KEY_KP_ADD]: return KEY_PAGEUP if event.shift_pressed else KEY_BRACKETRIGHT
		if code in [KEY_MINUS,KEY_KP_SUBTRACT]: return KEY_PAGEDOWN if event.shift_pressed else KEY_BRACKETLEFT
		return 0
	if code in [KEY_Q,KEY_E]: return code
	if town.cabin.editing and not town.hotbar.stage and not town.cabin.demolishing and not town.cabin.tool:
		if code in SIZE_KEYS: return SIZE_KEYS[code]
	if not accept: return 0
	if town.mystery and town.story.choice: return KEY_1 if code == KEY_SPACE else KEY_2
	if town.cabin.editing and not town.hotbar.stage and code == KEY_ENTER: return KEY_B
	return KEY_F
