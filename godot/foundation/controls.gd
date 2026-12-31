extends RefCounted

# One logical action per pad control. Directional actions also accept the left stick.
const KEYS = {
	'west':[KEY_A,JOY_BUTTON_DPAD_LEFT], 'east':[KEY_D,JOY_BUTTON_DPAD_RIGHT],
	'north':[KEY_W,JOY_BUTTON_DPAD_UP], 'south':[KEY_S,JOY_BUTTON_DPAD_DOWN],
	'accept':[KEY_F,JOY_BUTTON_A], 'back':[KEY_BACKSPACE,JOY_BUTTON_B],
	'kit':[KEY_B,JOY_BUTTON_X], 'turn':[KEY_R,JOY_BUTTON_Y],
	'run':[KEY_SHIFT,JOY_BUTTON_LEFT_STICK], 'width':[KEY_T,JOY_BUTTON_RIGHT_STICK],
	'length':[KEY_G,-1],
	'prev':[KEY_Z,JOY_BUTTON_LEFT_SHOULDER], 'next':[KEY_C,JOY_BUTTON_RIGHT_SHOULDER],
	'orbit_left':[KEY_Q,-1], 'orbit_right':[KEY_E,-1],
	'journal':[KEY_TAB,JOY_BUTTON_BACK], 'settings':[KEY_ESCAPE,JOY_BUTTON_START]
}
const DIR = {'west':Vector2i.LEFT,'east':Vector2i.RIGHT,'north':Vector2i.UP,'south':Vector2i.DOWN}
const AXES = {'west':[JOY_AXIS_LEFT_X,-1.0],'east':[JOY_AXIS_LEFT_X,1.0],
	'north':[JOY_AXIS_LEFT_Y,-1.0],'south':[JOY_AXIS_LEFT_Y,1.0],
	'orbit_left':[JOY_AXIS_TRIGGER_LEFT,1.0],'orbit_right':[JOY_AXIS_TRIGGER_RIGHT,1.0],
	'length':[JOY_AXIS_RIGHT_Y,-1.0]}

static func install():
	for action in KEYS:
		if InputMap.has_action(action): InputMap.erase_action(action)
		InputMap.add_action(action,.38)
		var key := InputEventKey.new()
		key.keycode = KEYS[action][0]
		InputMap.action_add_event(action,key)
		if KEYS[action][1] >= 0:
			var button := InputEventJoypadButton.new()
			button.device = -1
			button.button_index = KEYS[action][1]
			InputMap.action_add_event(action,button)
		if AXES.has(action):
			var axis := InputEventJoypadMotion.new()
			axis.device = -1
			axis.axis = AXES[action][0]
			axis.axis_value = AXES[action][1]
			InputMap.action_add_event(action,axis)
