extends RefCounted

# Slots identify contextual controls, not the device button currently bound to them.
const SLOTS = [&'slot_1',&'slot_2',&'slot_3',&'slot_4',&'slot_5',&'slot_6',&'slot_7',&'slot_8']

static func slot_label(index: int) -> String:
	return label(SLOTS[index],false)

const LT = JOY_BUTTON_MAX
const RT = JOY_BUTTON_MAX+1
const PAD_ACTIONS = {
	JOY_BUTTON_A:&'interact', JOY_BUTTON_B:&'cancel', JOY_BUTTON_X:&'build', JOY_BUTTON_Y:&'inventory',
	JOY_BUTTON_BACK:&'switch_area', JOY_BUTTON_START:&'notebook',
	JOY_BUTTON_LEFT_STICK:&'map', JOY_BUTTON_RIGHT_STICK:&'adjust_width',
	JOY_BUTTON_LEFT_SHOULDER:&'previous_item', JOY_BUTTON_RIGHT_SHOULDER:&'next_item',
	JOY_BUTTON_DPAD_UP:&'navigate_up', JOY_BUTTON_DPAD_DOWN:&'navigate_down',
	JOY_BUTTON_DPAD_LEFT:&'navigate_left', JOY_BUTTON_DPAD_RIGHT:&'navigate_right',
	LT:&'aim', RT:&'finish'
}
const BUTTON_NAMES = {
	JOY_BUTTON_A:'A', JOY_BUTTON_B:'B', JOY_BUTTON_X:'X', JOY_BUTTON_Y:'Y',
	JOY_BUTTON_BACK:'Back', JOY_BUTTON_START:'Start', JOY_BUTTON_GUIDE:'Guide',
	JOY_BUTTON_LEFT_STICK:'L3', JOY_BUTTON_RIGHT_STICK:'R3',
	JOY_BUTTON_LEFT_SHOULDER:'LB', JOY_BUTTON_RIGHT_SHOULDER:'RB',
	JOY_BUTTON_DPAD_UP:'方向键↑', JOY_BUTTON_DPAD_DOWN:'方向键↓',
	JOY_BUTTON_DPAD_LEFT:'方向键←', JOY_BUTTON_DPAD_RIGHT:'方向键→'
}
const AXIS_NAMES = ['左摇杆','左摇杆','右摇杆','右摇杆','LT','RT']
const KEY_NAMES = {KEY_SPACE:'空格',KEY_ESCAPE:'Esc',KEY_ENTER:'Enter',KEY_SHIFT:'Shift',KEY_MINUS:'−',KEY_EQUAL:'=',KEY_COMMA:',',KEY_PERIOD:'.',KEY_BRACKETLEFT:'[',KEY_BRACKETRIGHT:']'}

static func label(action: StringName, gamepad: bool) -> String:
	for event in InputMap.action_get_events(action):
		if gamepad:
			if event is InputEventJoypadButton:
				return BUTTON_NAMES[event.button_index] if event.button_index in BUTTON_NAMES else event.as_text()
			if event is InputEventJoypadMotion:
				return AXIS_NAMES[event.axis] if event.axis < AXIS_NAMES.size() else event.as_text()
		elif event is InputEventKey:
			var key = event.keycode if event.keycode else event.physical_keycode
			if key in KEY_NAMES: return KEY_NAMES[key]
			return OS.get_keycode_string(key)
	return ''

static func pair(a: StringName,b: StringName,pad: bool,separator = '/') -> String:
	var first = label(a,pad)
	var second = label(b,pad)
	if first == second or not second: return first
	return first+separator+second if first else second

static func movement(pad: bool) -> String:
	if pad: return pair(&'move_up',&'move_right',true)
	return label(&'move_up',false)+label(&'move_left',false)+label(&'move_down',false)+label(&'move_right',false)
