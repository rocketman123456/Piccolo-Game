extends RefCounted

# Created once per session. Gameplay defaults must work without this object.
const SETTING = 'development/tools/enabled'
const Daylight = preload('res://daylight.gd')
const EDITORS = {KEY_P:'人物造型',KEY_O:'动物造型'}
var buttons = {}
var editors = {}
var editor_key = 0
var preview_index = -1

static func enabled() -> bool:
	return OS.is_debug_build() and ProjectSettings.get_setting(SETTING,false)

func install(town):
	town.bag.unlimited = true
	for code in EDITORS:
		var button = Button.new()
		buttons[code] = button
		button.position = Vector2(731 if code == KEY_P else 550,24)
		button.size = town.pack_button.size
		button.focus_mode = Control.FOCUS_NONE
		button.add_theme_font_size_override('font_size',19)
		button.pressed.connect(town.key.bind(code))
		town.hud.add_child(button)

func update_buttons(gamepad: bool):
	for code in buttons:
		buttons[code].text = EDITORS[code]+('' if gamepad else '   '+OS.get_keycode_string(code))

func commands(controls):
	for code in EDITORS: controls.add(code,EDITORS[code])
	controls.add(KEY_L,'调试 · 下一时刻')
	controls.add(KEY_K,'调试 · 上一时刻')
	if preview_index >= 0: controls.add(KEY_0,'恢复游戏光照')

func dispatch(town,code: int) -> bool:
	var previous = preview_index
	match code:
		KEY_0: preview_index = -1
		KEY_L: preview_index = (preview_index+1)%Daylight.keys.size()
		KEY_K: preview_index = posmod(maxi(preview_index,0)-1,Daylight.keys.size())
		KEY_P,KEY_O:
			var animal = code == KEY_O
			if not editors.has(code):
				var editor = preload('res://dresser.gd').new(animal)
				editor.sounds = town.sounds
				town.hud.add_child(editor)
				editor.applied.connect(town.change_animals if animal else town.change_looks)
				editors[code] = editor
			editor_key = code
			town.dresser = editors[code]
			town.dresser.gamepad = town.pad.active
			town.dresser.open(town.animals if animal else town.recipes)
		_: return false
	if preview_index != previous: town.sounds.play('page')
	return true

func preview():
	return Daylight.keys[preview_index] if preview_index >= 0 else null
