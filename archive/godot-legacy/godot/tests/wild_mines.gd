extends RefCounted

func run(w):
	var m = w.mines
	var t = w.town
	var found = [{},{}]
	for k in m.data.nodes:
		var id = m.data.nodes[k].id
		if id not in m.VEINS: continue
		var cave = k.x >= -26 and k.x <= -22
		var quarry = k.x >= 23 and k.x <= 27
		assert(k.z >= 6 and k.z <= 10 and (cave or quarry))
		if id == '灵石': assert(k.y == 1)
		else: assert(quarry == (id in ['岩石','花岗岩','青石']))
		found[k.y][id] = true
	for id in m.VEINS:
		assert(id in found[1] and (id == '灵石' or id in found[0]))
	t.heading = Vector2.DOWN
	for x in [4,5]:
		t.player = Vector2(x,10)
		assert(m.interact(w))
	assert(w.count('碎石')==3 and w.count('树枝')==3)
	assert(w.available(Vector3i(4,0,11)))
	for id in ['木棍','石镐']: w.forge.craft(w,w.forge.sources[id][0])
	assert(w.tool('镐')==1)
	var iron = Vector3i(-22,0,6)
	var gold = Vector3i(-24,0,6)
	t.player = Vector2(-24,7)
	m._harvest(w,gold)
	assert(not w.count('金矿') and w.uses('石镐')==w.TOOL_USES)
	t.player = Vector2(-23,6)
	assert(m.blocks(w,w.pos(iron)) and not m.blocks(w,t.player))
	for i in 5: m._harvest(w,iron)
	assert(w.count('铁矿')==10 and not m.blocks(w,w.pos(iron)))
	m._harvest(w,iron)
	assert(w.uses('石镐')==55)
	w.give('铁镐')
	m._harvest(w,gold)
	assert(w.count('金矿')==1)
	assert(t.session.motion=='pick')
	var clay = Vector3i(23,0,11)
	t.player = Vector2(23,12)
	w.give('木铲')
	m._harvest(w,clay)
	assert(not w.count('黏土'))
	w.give('石铲')
	m._harvest(w,clay)
	assert(w.count('黏土')==3)
	assert(t.session.motion=='shovel')
	var dig = Vector3i(4,0,11)
	t.player = Vector2(4,10)
	var h = w.height(dig)
	m._dig(w,dig)
	m._dig(w,dig)
	assert(w.count('泥土')==2 and is_equal_approx(w.height(dig),h-.24))
	var furnace = Vector3i(5,0,11)
	w.give('熔炉')
	w.build.place(w,furnace,'熔炉')
	w.give('煤炭')
	w.forge.craft(w,w.forge.sources['铁锭'][0],furnace,'煤炭')
	assert(w.count('铁矿')==9 and not w.count('煤炭') and not w.count('铁锭'))
	w.advance(10)
	assert(w.count('铁锭')==1)
	var crystal = Vector3i(-22,1,6)
	t.precinct.other = true
	t.player = Vector2(-23,6)
	t.minutes = w.days*1440+1200
	for i in 3: m._harvest(w,crystal)
	assert(w.count('灵石')==6 and crystal not in m.data.nodes)
	assert(m.data.nodes[gold].left==2 and iron not in m.data.nodes)
	assert(m.data.spent[crystal].due==w.days+3 and clay in m.data.spent)
	assert(dig in m.data.pits and furnace in m.data.spent)
	w.advance(2*1440)
	assert(crystal not in m.data.nodes and furnace not in m.data.nodes)
	w.advance(1440)
	assert(crystal in m.data.nodes and iron not in m.data.nodes)
	t.precinct.other = false
