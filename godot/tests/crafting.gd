extends RefCounted

const Bag = preload('res://bag.gd')
const Cabin = preload('res://cabin.gd')

func run():
	var t = preload('res://tests/fixture.gd').new()
	t.persistence = false
	Engine.get_main_loop().root.add_child(t)
	var w = t.life.crafting
	var b = t.bag
	var old = t.life.snapshot()
	old.erase('bench')
	assert('请到' in w.upgrade(t))
	t.enter_precinct()
	assert(w._route(t) == '')
	t.minimap.advance(30)
	t.step(0)
	assert(w.near(t) and t.controls.job == 'craft')
	t.key(KEY_F)
	assert(t.commands.visible and '建材' in t.commands.entries[0])
	t.key(KEY_ESCAPE)
	assert('需要' in w.make(t,w.PARTS[1]))
	for i in 10: assert('制成' in w.make(t,w.PARTS[0]))
	var planks = b.carried.stacks[b.find_slot(Bag.PLANK)]
	planks.locked = true
	assert('缺少' in w.upgrade(t) and not w.level)
	planks.locked = false
	assert('建成' in w.upgrade(t))
	for i in 8: assert('制成' in w.make(t,w.PARTS[1]))
	assert('需要' in w.make(t,w.PARTS[3]))
	assert('建成' in w.upgrade(t))
	assert('建成' in w.upgrade(t))
	var saved = t.life.snapshot()
	t.life.restore(old)
	assert(w.level == 0)
	t.life.restore(saved)
	assert(w.level == 3)
	var c = t.cabin
	for i in 2:
		assert('制成' in w.make(t,w.PARTS[i+2]))
		assert(c.finishes[c.WALL] == c.PANEL_START+i)
		var panel = Bag.PANELS[i]
		assert(b.items[panel] == 4)
		var cell = Vector2i(4*i,0)
		assert(c.place(c.Piece.new(c.BOARD,cell),t.player) == '')
		var wall = c.Piece.new(c.WALL,cell)
		wall.finish = c.finishes[c.WALL]
		var before = b.stock
		assert(c.place(wall,t.player) == '' and not b.items[panel] and b.stock == before)
		assert(c.commit(c.demolition(wall,t.player)) == '' and b.items[panel] == 4)
		c.key(KEY_B,t.player,0)
		c.key(KEY_Z,t.player,0)
		assert(not b.items[panel] and c.index.find_kind(cell,0,c.WALL))
		c.key(KEY_Y,t.player,0)
		assert(b.items[panel] == 4 and not c.index.find_kind(cell,0,c.WALL))
		c.key(KEY_B,t.player,0)
	w._housing(t)
	for id in range(Bag.BOARD,Bag.LANTERN+1):
		var found = false
		for label in t.commands.entries:
			if label.begins_with(Bag.NAMES[id]+'　'): found = true
		assert(found,Bag.NAMES[id])
	t.key(KEY_ESCAPE)
	t.player = Cabin.SITE_BOUNDS.get_center()
	w._place(t,Bag.STOVE)
	assert(c.editing and c.kind == c.STOVE and not t.hotbar.stage)
	t.build(KEY_B)
	while b.give(Bag.COAT,1): pass
	var stock = b.stock
	assert('空间' in w.make(t,w.GEAR[0]) and b.stock == stock)
	t.free()
