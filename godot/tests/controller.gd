extends SceneTree

const A = JOY_BUTTON_A
const B = JOY_BUTTON_B
const X = JOY_BUTTON_X
const Y = JOY_BUTTON_Y
const RIGHT = JOY_BUTTON_DPAD_RIGHT
const DOWN = JOY_BUTTON_DPAD_DOWN
var town

func _initialize(): run.call_deferred()

func button(id,down):
	var event = InputEventJoypadButton.new()
	event.button_index = id
	event.pressed = down
	root.push_input(event,true)

func tap(id):
	button(id,true)
	button(id,false)

func axis(id,value):
	var event = InputEventJoypadMotion.new()
	event.axis = id
	event.axis_value = value
	root.push_input(event,true)

func choose(title):
	tap(JOY_BUTTON_START)
	assert(town.commands.visible)
	for command in town.commands.list.get_children():
		if command.text.begins_with(title):
			tap(A)
			return
		tap(DOWN)
	assert(false,'未找到操作：'+title)

func run():
	town = preload('res://town.tscn').instantiate()
	root.add_child(town)
	town.set_process(false)
	await process_frame
	var bag = town.bag
	var cabin = town.cabin
	town._process(0)
	var prompt = town.hud.action
	assert(prompt.visible and prompt.text == 'F  翻地')
	assert(prompt.position.x > town.hotbar.get_rect().end.x and prompt.get_rect().end.y <= 720)
	town.player = Vector2(-4,1)
	town._process(0)
	assert(not prompt.visible)
	town.player = town.positions[0]
	tap(JOY_BUTTON_DPAD_UP)
	town._process(0)
	assert(prompt.text == 'A  翻地' and bag.selected == bag.CARROT_SEED)
	tap(A)
	town._process(0)
	assert(not prompt.visible and town.action == 'hoe')
	tap(B)
	assert(not town.pending.is_valid())
	tap(A)
	town._process(.6)
	assert(prompt.text == 'A  播胡萝卜' and bag.selected == bag.HOE)
	tap(A)
	town._process(.6)
	assert(bag.items[bag.CARROT_SEED] == 5)
	tap(A)
	town._process(.6)
	assert(bag.items[bag.CAN] == bag.USES-1)
	tap(JOY_BUTTON_LEFT_SHOULDER)
	var start = town.player
	axis(JOY_AXIS_LEFT_X,.15)
	town._process(.1)
	assert(town.player == start)
	axis(JOY_AXIS_LEFT_X,1)
	button(B,true)
	town._process(.1)
	assert(town.gait == 'run' and town.player.distance_to(start) > .5)
	button(B,false)
	axis(JOY_AXIS_LEFT_X,0)
	axis(JOY_AXIS_RIGHT_X,1)
	assert(town.quarter == 1)
	axis(JOY_AXIS_RIGHT_X,0)
	axis(JOY_AXIS_RIGHT_X,-1)
	axis(JOY_AXIS_RIGHT_X,0)
	tap(X)
	tap(A)
	assert(cabin.parts.size() == 1)
	choose('撤销')
	assert(cabin.parts.is_empty())
	choose('重做')
	assert(cabin.parts.size() == 1)
	tap(Y)
	for i in 7: tap(RIGHT)
	tap(A)
	assert(cabin.kind == cabin.STAIRS and cabin.preview().rect.size == Vector2i(8,8))
	tap(JOY_BUTTON_RIGHT_STICK)
	assert(cabin.preview().rect.size == Vector2i(12,8))
	tap(X)
	assert(cabin.preview().rect.size == Vector2i(8,12))
	choose('调整宽度')
	assert(cabin.preview().rect.size == Vector2i(8,16))
	choose('减小宽度')
	assert(cabin.preview().rect.size == Vector2i(8,12))
	choose('上一层')
	assert(cabin.level == 1)
	choose('放弃')
	assert(not cabin.editing and cabin.parts.is_empty())
	town._process(.7)
	town.player = Vector2(6.5,-3.45)
	bag.items[bag.RADISH] = 3
	tap(A)
	town._process(.7)
	assert(town.pack.shipping and town.pack.visible)
	assert(not prompt.visible)
	tap(DOWN)
	for i in 3: tap(RIGHT)
	tap(JOY_BUTTON_RIGHT_SHOULDER)
	tap(A)
	assert(bag.sale_total() == 72 and bag.coins == 0)
	tap(Y)
	tap(A)
	assert(bag.sale_total() == 36)
	tap(B)
	assert(bag.coins == 0)
	tap(A)
	town._process(.7)
	choose('确认出售')
	assert(bag.coins == 36 and bag.items[bag.RADISH] == 2)
	tap(B)
	choose('人物造型')
	tap(RIGHT)
	tap(A)
	assert(town.dresser.person == 1)
	tap(B)
	choose('动物造型')
	assert(town.dresser == town.animal_editor and town.dresser.visible)
	tap(B)
	tap(JOY_BUTTON_BACK)
	tap(Y)
	assert(town.story.calendar)
	tap(B)
	town.player = town.story.nao()
	tap(A)
	assert(town.story.choice)
	town._process(0)
	assert(prompt.text.contains('A  认出钥匙') and prompt.text.contains('X  追问传闻'))
	tap(X)
	assert(town.story.state == 'ask')
	var keyboard = InputEventKey.new()
	keyboard.keycode = KEY_F
	keyboard.pressed = true
	root.push_input(keyboard,true)
	town._process(0)
	assert(not town.pad.active and prompt.text.begins_with('F  '))
	print('Controller: movement, contextual tools, build, stairs, storage, sale, looks and story OK')
	quit()
