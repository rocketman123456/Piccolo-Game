extends SceneTree

const Journal = preload('res://core/save/journal.gd')
const Format = preload('res://core/save/format.gd')
const Pages = preload('res://core/save/pages.gd')
const Validate = preload('res://core/save/validate.gd')
const Wilderness = preload('res://core/save/wilderness.gd')
const Stock = preload('res://core/simulation/stock.gd')
const Town = preload('res://town.tscn')
var prefix = 'user://save-test-%d-%d-' % [OS.get_process_id(),Time.get_ticks_usec()]

func _initialize(): run.call_deferred()

func _remove_books():
	for file in DirAccess.get_files_at('user://'):
		if file.begins_with(prefix.get_file()): DirAccess.remove_absolute('user://'+file)

func _regular():
	var town = Town.instantiate()
	var journal = Journal.new(prefix)
	town.journal = journal
	root.add_child(town)
	var first = journal.capture(town)
	assert(journal.write('manual',1,first))
	town.bag.earn(200,'测试')
	assert(journal.save(town,'manual'))
	var data = journal.load_slot('manual')
	assert(data.version==2 and data.bag.coins==first.bag.coins+200)
	var axe = data.bag.carried.stacks[town.bag.AXE]
	axe.count = 2
	assert(not Validate.snapshot(data,false))
	axe.count = 1
	for wear in [-1,town.bag.USES+1]:
		axe.durability = wear
		assert(not Validate.snapshot(data,false))
	axe.durability = 0
	assert(Validate.snapshot(data,false))
	data.bag.carried.active = data.bag.carried.stacks.size()
	assert(not journal.write('manual',1,data))
	assert(journal.load_slot('manual').bag.coins==town.bag.coins)
	# A readable envelope with an unusable nested model must fall back too.
	assert(Format.store(prefix+'manual',data))
	assert(journal.load_slot('manual').bag.coins==first.bag.coins and '备份' in journal.warning)
	assert(journal.save(town,'manual'))
	var file = FileAccess.open(prefix+'manual',FileAccess.READ_WRITE)
	file.seek(4)
	file.store_32(1)
	file.close()
	assert(journal.load_slot('manual').bag.coins==first.bag.coins and '备份' in journal.warning)
	# The invalid primary was never rotated over the original backup.
	assert(journal.resume().bag.coins==first.bag.coins and '手动档' in journal.warning)
	journal.base = prefix+'missing/'
	assert(not journal.activate(2) and journal.book==1)
	assert('失败' in town.saves._start_book() and town.bag.coins==first.bag.coins+200)
	town.free()
	_remove_books()

func _instances(world):
	var original = world.snapshot()
	var lower = Vector3i(5,0,5)
	var upper = Vector3i(5,2,5)
	world.build.data.boxes[lower] = {'石斧':1}
	world.build.upper().boxes[upper] = {'石斧':2}
	var old = world.snapshot()
	old.erase('instances')
	old.items = {'石斧':3,'铁镐':2}
	old.selected_tools = {'石斧':2}
	old.durability = {'石斧':{0:0,2:17},'铁镐':8}
	old.flora.quality = {'石斧':[0,1,1]}
	old.build.erase('box_instances')
	old.build.box_quality = {upper:{'石斧':[0,2,0]}}
	var animal = old.beasts.herd.keys().front()
	var a = old.beasts.herd[animal]
	a.cargo = {'铁镐':2,'苹果':1}
	a.freight = {'铁镐':{quality={2:1}},'苹果':{quality={1:1}}}
	assert(Wilderness.valid(old))
	old.durability['石斧'][3] = 1
	assert(not Wilderness.valid(old))
	old.durability['石斧'].erase(3)
	old.items['铁镐'] = Format.MAX_META
	assert(not Wilderness.valid(old))
	old.items['铁镐'] = 2
	world.restore(old)
	var state = world.snapshot()
	world.restore(original)
	assert('铁镐' in a.freight and not a.has('instances') and not old.build.has('box_instances'))
	assert(Wilderness.valid(state))
	var axes = state.instances['石斧']
	assert(axes[0].durability==0 and axes[1].durability==Stock.USES and axes[2].durability==17)
	assert(state.instances['铁镐'][0].durability==8 and state.instances['铁镐'][1].durability==Stock.USES)
	var boxes = state.build.box_instances
	assert(boxes[lower]['石斧'][0].durability==Stock.USES and boxes[upper]['石斧'][1].quality==1)
	var horse = state.beasts.herd[animal]
	assert(horse.freight=={'苹果':{quality={1:1}}})
	assert(horse.instances['铁镐'][0]=={quality=2,durability=Stock.USES})
	horse.freight['铁镐'] = {quality={2:1}}
	assert(not Wilderness.valid(state))
	horse.freight.erase('铁镐')
	horse.instances['铁镐'][0].erase('quality')
	assert(not Wilderness.valid(state))
	horse.instances['铁镐'][0].quality = 2
	horse.cargo['铁镐'] = 1
	assert(not Wilderness.valid(state))
	horse.cargo['铁镐'] = 2
	boxes[upper]['石斧'][0].quality = 0
	assert(not Wilderness.valid(state))
	boxes[upper]['石斧'][0].quality = 1
	var contents = boxes[lower]
	boxes.erase(lower)
	assert(not Wilderness.valid(state))
	boxes[lower] = contents
	for wear in [-1,Stock.USES+1,0.5]:
		axes[0].durability = wear
		assert(not Wilderness.valid(state))
	axes[0].durability = 0
	axes[0].quality = 1
	assert(not Wilderness.valid(state))
	axes[0].quality = 3
	assert(not Wilderness.valid(state))
	axes[0].quality = 2
	assert(Wilderness.valid(state))
	axes.pop_back()
	assert(not Wilderness.valid(state))
	state.erase('instances')
	assert(not Wilderness.valid(state))

func _pages(town):
	var journal = town.journal
	var world = town.wild
	var k = world.flora.data.cells.keys().front()
	var zone = Vector3i(k.x>>4,k.y,k.z>>4)
	var first = journal.capture(town)
	var incomplete = first.duplicate()
	incomplete.erase('story')
	incomplete.erase('community')
	assert(not journal.write('auto',1,incomplete))
	var before = world._pages._cache[zone]
	var other = Vector3i(-1,1,0) if zone.y==0 else Vector3i(-1,0,-4)
	var stable = world._pages._cache[other]
	assert(journal.write('auto',1,first))
	var age = world.flora.data.cells[k].age
	world.flora.data.cells[k].age += 1
	assert(journal.save(town,'auto'))
	assert(is_same(world._pages._cache[other],stable) and not is_same(world._pages._cache[zone],before))
	var latest = journal.load_slot('auto')
	assert(Pages.unpack(latest.wild).flora.cells[k].age==age+1)
	assert(Pages.unpack(first.wild).flora.cells[k].age==age)
	var record = latest.wild.pages[zone]
	var raw = record[1].decompress(record[0],Format.ZSTD)
	var page = bytes_to_var(raw)
	page.flora.cells[k].erase('id')
	raw = var_to_bytes(page)
	latest.wild.pages[zone] = [raw.size(),raw.compress(Format.ZSTD)]
	assert(Format.store(prefix+'auto',latest))
	assert(Pages.unpack(journal.load_slot('auto').wild).flora.cells[k].age==age and '备份' in journal.warning)
	latest.wild.pages[zone] = [Pages.MAX_PAGE+1,record[1]]
	assert(Format.store(prefix+'auto',latest))
	assert('备份' in town.saves.load_progress('auto'))
	assert(world.flora.data.cells[k].age==age)
	var invalid = FileAccess.open(prefix+'auto.bak',FileAccess.READ_WRITE)
	invalid.resize(Format.HEADER)
	invalid.close()
	world.give('树枝',5)
	var count = world.count('树枝')
	assert('不可用' in town.saves.load_progress('auto') and world.count('树枝')==count)

func run():
	_regular()
	var town = Town.instantiate()
	town.wild = preload('res://wild_world.gd').new()
	town.journal = Journal.new(prefix)
	root.add_child(town)
	_instances(town.wild)
	_pages(town)
	assert(not auto_accept_quit)
	town.journal.base = prefix+'missing/'
	town.saves.request_close()
	assert(town.commands.visible and town.autosave_due and town.retry_in>0)
	assert('重试保存并退出' in town.commands.entries and '放弃未保存的进度并退出' in town.commands.entries)
	town.key(KEY_ENTER)
	await process_frame
	assert(town.commands.visible and '失败' in town.commands.heading.text)
	town.key(KEY_ESCAPE)
	assert(not town.commands.visible)
	town.journal.base = prefix
	town.saves.tick(town.retry_in)
	assert(not town.autosave_due and town.journal.load_slot('auto').wild.items==town.wild.items)
	_remove_books()
	town.journal.base = prefix+'missing/'
	town.saves.request_close()
	town.key(KEY_DOWN)
	assert('放弃' in town.commands.entries[town.commands.index])
	print('Save v2: round trips, nested validation, recovery, page reuse and close failure passed')
	town.key(KEY_ENTER)
