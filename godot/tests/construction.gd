extends RefCounted

const Cabin = preload('res://cabin.gd')
const Art = preload('res://art.gd')
const OUTSIDE = Vector2.ZERO

func press(c,code):
	return c.key(code,OUTSIDE,0)

func place(c,x,y):
	c.point(Vector2i(x,y))
	return press(c,KEY_F)

func workspace():
	var c = Cabin.new()
	press(c,KEY_B)
	press(c,KEY_U)
	assert(place(c,0,0) == '' and place(c,11,11) == '')
	press(c,KEY_BACKSPACE)
	return c

func copies():
	var c = workspace()
	c.bag.equip(c.bag.slots.find(c.bag.DOOR))
	press(c,KEY_H)
	assert(place(c,0,0) == '')
	var door = c.parts.back()
	door.inscription = '春'
	door.opened = true
	var before = c.bag.stock_snapshot()
	var stock = c.bag.stock
	press(c,KEY_9)
	assert(place(c,2,0) == '')
	press(c,KEY_R)
	assert(place(c,2,0) != '' and c.bag.stock_snapshot() == before)
	assert(place(c,1,2) == '')
	var copy = c.index.find_kind(Vector2i(1,9),0,c.DOOR)
	assert(copy != door and copy.turn == 1 and copy.finish == 1 and copy.opened and copy.inscription == '春')
	assert(c.bag.stock == stock-c.price(door))
	assert(place(c,4,2) == '' and c.bag.stock == stock-c.price(door)*2)
	press(c,KEY_Z)
	press(c,KEY_Z)
	assert(c.bag.stock_snapshot() == before and c.parts.back() == door)
	press(c,KEY_Y)
	copy.opened = false
	assert(door.opened)

func replace_material():
	var c = workspace()
	press(c,KEY_H)
	press(c,KEY_P)
	assert(place(c,4,0) == '' and place(c,7,3) == '')
	var paid = c.bag.stock
	press(c,KEY_EQUAL)
	assert(place(c,0,0) == '')
	press(c,KEY_H)
	assert(place(c,11,3) == '' and place(c,0,0) == '')
	assert(c.index.find_kind(Vector2i.ZERO,0,c.BOARD).finish == 2)
	assert(c.index.find_kind(Vector2i(4,0),0,c.BOARD).finish == 1)
	assert(c.index.find_kind(Vector2i(0,4),0,c.BOARD).finish == 0)
	assert(c.bag.stock == paid+Vector3i(8,-8,0))
	press(c,KEY_Z)
	assert(c.bag.stock == paid and c.index.find_kind(Vector2i.ZERO,0,c.BOARD).finish == 0)
	press(c,KEY_C)
	assert(place(c,4,0) == '' and c.preview().finish == 1)
	c.bag.equip(c.bag.slots.find(c.bag.LANTERN))
	assert(place(c,0,0) == '')
	press(c,KEY_EQUAL)
	assert(place(c,0,0) == '' and place(c,0,0) == '')
	assert(place(c,3,3).contains('尚未解锁') and c.parts.back().finish == 0)

func groups():
	var c = workspace()
	press(c,KEY_L)
	assert(place(c,0,0) == '' and place(c,7,0) == '')
	press(c,KEY_BACKSPACE)
	c.bag.equip(c.bag.slots.find(c.bag.WINDOW))
	assert(place(c,0,0) == '')
	var before = c.bag.stock_snapshot()
	press(c,KEY_INSERT)
	assert(place(c,7,0) == '' and place(c,0,0) == '')
	press(c,KEY_R)
	assert(place(c,1,7) != '' and c.bag.stock_snapshot() == before)
	assert(place(c,10,1) == '')
	assert(c.index.find_kind(Vector2i(10,8),0,c.WINDOW).turn == 1)
	assert(c.index.find_kind(Vector2i(10,1),0,c.WALL))
	var stock = c.bag.stock
	press(c,KEY_HOME)
	assert(place(c,10,1) == '' and place(c,10,8) == '')
	assert(place(c,0,0) != '' and c.index.find_kind(Vector2i(10,1),0,c.WALL))
	assert(place(c,2,1) == '' and c.bag.stock == stock)
	assert(not c.index.find_kind(Vector2i(10,1),0,c.WALL))
	assert(c.index.find_kind(Vector2i(2,1),0,c.WINDOW))
	press(c,KEY_Z)
	press(c,KEY_Z)
	assert(c.bag.stock_snapshot() == before)

func templates():
	var c = Cabin.new()
	press(c,KEY_B)
	var before = c.bag.stock_snapshot()
	for kind in [c.BED,c.DESK,c.STOVE]:
		for i in [c.BED,c.DESK,c.STOVE].find(kind)+1: press(c,KEY_T)
		press(c,KEY_R)
		assert(place(c,22,38) != '' and c.parts.is_empty() and c.bag.stock_snapshot() == before)
		assert(place(c,0,0) == '' and c.history.size() == 1)
		var found = {}
		for item in c.parts: found[item.kind] = true
		assert(kind in found and c.WINDOW in found and c.DOOR in found and c.BOARD in found)
		press(c,KEY_Z)
		assert(c.parts.is_empty() and c.bag.stock_snapshot() == before)

func starter_house():
	var c = Cabin.new()
	var person = c.ORIGIN+Vector2(1,8)
	c.key(KEY_B,person,0)
	c.finishes[c.BOARD] = 2
	c.finishes[c.DOOR] = c.GATE
	c.key(c.HOUSE,person,0)
	var before = c.bag.stock_snapshot()
	var stock = c.bag.stock
	var uses = c.bag.items[c.bag.HAMMER]
	var cost = c.draft.cost
	assert(not c.reason and c.draft.added and c.index.cells.is_empty() and c.index.roofs.is_empty())
	assert(place(c,20,38) == '越过宅地边界' and c.bag.stock_snapshot() == before)
	press(c,KEY_R)
	assert(place(c,4,8) == '' and c.history.size() == 1)
	assert(c.kind == c.TABLE and not c.tool and not c.reason)
	assert(c.bag.stock == stock-cost and c.bag.items[c.bag.HAMMER] == uses-1)
	var door = c.index.find_kind(Vector2i(4,12),0,c.DOOR)
	assert(door and c.blocked(door.bounds().get_center()))
	assert(c.index.find_kind(Vector2i(15,12),0,c.WINDOW))
	for x in range(4,16):
		for y in range(8,20):
			assert(c.index.find_kind(Vector2i(x,y),0,c.BOARD) and c.index.find_kind(Vector2i(x,y),0,c.ROOF))
	press(c,KEY_Z)
	assert(c.parts.is_empty() and c.index.roofs.is_empty() and c.bag.stock_snapshot() == before)
	press(c,KEY_Y)
	assert(press(c,KEY_F) == '' and c.parts.back().kind == c.TABLE)
	press(c,KEY_B)
	var world = Art.new()
	var layer = c.redraw(world,null)
	var chunk = c.renderer.chunks[c.chunk(door)]
	var full = chunk.batches[c.renderer.WALLS]
	assert(full.visible and chunk.batches[c.renderer.SOLID].visible)
	c.wall_view = c.HALF_WALLS
	layer = c.redraw(world,layer)
	assert(not full.visible and not chunk.batches[c.renderer.SOLID].visible and chunk.batches[c.renderer.LOW_WALLS].visible)
	assert(c.blocked(door.bounds().get_center()))
	c.update_view(c.ORIGIN+Vector2(6.5,10.5)*c.CELL)
	c.wall_view = c.FULL_WALLS
	layer = c.redraw(world,layer)
	assert(full.visible and chunk.batches[c.renderer.SOLID].visible and not chunk.batches[c.renderer.LOW_WALLS].visible)
	c.wall_view = c.AUTO_WALLS
	layer = c.redraw(world,layer)
	assert(full.visible and not chunk.batches[c.renderer.SOLID].visible)
	world.free()

func views():
	var c = Cabin.new()
	press(c,KEY_B)
	assert(place(c,0,0) == '')
	c.bag.equip(c.bag.slots.find(c.bag.LAMP))
	assert(place(c,0,0) == '')
	var world = Art.new()
	var layer = c.redraw(world,null)
	var lamp = layer.lamps[0]
	press(c,KEY_PAGEUP)
	layer = c.redraw(world,layer)
	assert(layer.lamps.is_empty() and is_instance_valid(lamp))
	press(c,KEY_0)
	layer = c.redraw(world,layer)
	for child in layer.get_children():
		if child is Art: assert(not child.visible)
	press(c,KEY_0)
	layer = c.redraw(world,layer)
	assert(layer.lamps == [lamp])
	press(c,KEY_PAGEDOWN)
	press(c,KEY_9)
	assert(place(c,0,0) == '')
	press(c,KEY_PAGEUP)
	assert(place(c,0,0) == '需要地板')
	press(c,KEY_BACKSPACE)
	c.bag.equip(c.bag.slots.find(c.bag.BOARD))
	assert(place(c,0,0) == '')
	press(c,KEY_PAGEDOWN)
	press(c,KEY_9)
	assert(place(c,0,0) == '')
	press(c,KEY_PAGEUP)
	assert(place(c,0,0) == '')
	press(c,KEY_PAGEDOWN)
	layer = c.redraw(world,layer)
	assert(layer.lamps == [lamp])
	press(c,KEY_0)
	layer = c.redraw(world,layer)
	assert(layer.lamps.size() == 2 and lamp in layer.lamps)
	press(c,KEY_Z)
	layer = c.redraw(world,layer)
	assert(layer.lamps == [lamp])
	world.free()

func surface_depths():
	var c = Cabin.new()
	var art = Art.new()
	c.renderer.art = art
	for turn in 4:
		for finish in 3:
			var floor_piece = Cabin.Piece.new(c.BOARD,Vector2i.ZERO,turn,1,Vector2i(4,2))
			floor_piece.finish = finish
			var wall_piece = Cabin.Piece.new(c.WALL,Vector2i.ZERO,turn,0)
			wall_piece.finish = finish
			for view in [c.FULL_WALLS,c.HALF_WALLS]:
				c.wall_view = view
				c.renderer.draw_item(c,floor_piece)
				var area = 0.0
				for t in art.transforms:
					var top = t.origin.y+t.basis.y.y*.5
					assert(top <= floor_piece.elevation()+.0001)
					if is_equal_approx(top,floor_piece.elevation()): area += t.basis.x.x*t.basis.z.z
				assert(is_equal_approx(area,floor_piece.bounds().get_area()))
				c.renderer.draw_item(c,wall_piece)
				var boxes = []
				for t in art.transforms:
					var size = t.basis.get_scale()
					var box = AABB(t.origin-size*.5,size)
					for other in boxes:
						var overlap = box.intersection(other).size
						if overlap[overlap.min_axis_index()] < .0001: continue
						for axis in 3:
							assert(not is_equal_approx(box.position[axis],other.position[axis]),str(box,other))
							assert(not is_equal_approx(box.end[axis],other.end[axis]),str(box,other))
					boxes.append(box)
				art.transforms.clear()
				art.colors.clear()
	art.free()

func drag(c,first,last):
	assert(c.can_drag())
	c.pointer_begin(first,OUTSIDE)
	return c.pointer_end(last,OUTSIDE)

func pointer_transactions():
	var c = Cabin.new()
	press(c,KEY_B)
	var before = c.bag.stock_snapshot()
	var rev = c.revision
	c.pointer_begin(Vector2i(7,7),OUTSIDE)
	c.pointer_move(Vector2i.ZERO,OUTSIDE)
	assert(c.dragging and c.selection == Rect2i(0,0,8,8) and c.draft.cost == Vector3i(16,0,0))
	assert(c.index.cells.is_empty() and c.bag.stock_snapshot() == before)
	c.pointer_cancel()
	c.pointer_end(Vector2i.ZERO,OUTSIDE)
	assert(not c.tool and not c.dragging and not c.history and c.revision == rev)
	assert(drag(c,Vector2i(7,7),Vector2i.ZERO) == '')
	assert(c.history.size() == 1 and c.revision == rev+1 and not c.tool)
	var floor_piece = c.index.find_kind(Vector2i.ZERO,0,c.BOARD)
	var paid = c.bag.stock_snapshot()
	press(c,KEY_O)
	assert(drag(c,Vector2i.ZERO,Vector2i(7,7)) == '')
	assert(c.index.find_kind(Vector2i.ZERO,0,c.BOARD) == floor_piece)
	assert(c.history.back().cost == Vector3i(28,8,0))
	press(c,KEY_Z)
	assert(c.bag.stock_snapshot() == paid)
	c.bag.equip(c.bag.find_slot(c.bag.ROOF))
	assert(drag(c,Vector2i.ZERO,Vector2i(8,7)) == '需要地板')
	assert(not c.index.roofs and c.bag.stock_snapshot() == paid and c.redo)
	assert(drag(c,Vector2i.ZERO,Vector2i(7,7)) == '' and c.index.roofs.size() == 64)
	press(c,KEY_K)
	assert(drag(c,Vector2i(7,7),Vector2i.ZERO) == '' and c.parts.is_empty())
	press(c,KEY_ESCAPE)
	assert(c.bag.stock_snapshot() == before and not c.parts)

func pointer_materials():
	var c = Cabin.new()
	press(c,KEY_B)
	c.bag.stock = Vector3i(4,0,0)
	var before = c.bag.stock_snapshot()
	press(c,KEY_U)
	assert(drag(c,Vector2i.ZERO,Vector2i(4,3)) == '木材不足')
	assert(c.parts.is_empty() and c.bag.stock_snapshot() == before and c.anchor.x < 0)
	press(c,KEY_BACKSPACE)
	assert(drag(c,Vector2i.ZERO,Vector2i.ZERO) == '')
	assert(c.parts.back().rect == Rect2i(0,0,4,4))
	c.bag.equip(c.bag.find_slot(c.bag.WALL))
	var paid = c.bag.stock_snapshot()
	assert(drag(c,Vector2i(1,3),Vector2i(1,3)) == '木材不足')
	assert(c.bag.stock_snapshot() == paid and c.parts.size() == 1)

func pointer_openings():
	var c = workspace()
	c.bag.equip(c.bag.find_slot(c.bag.WALL))
	assert(drag(c,Vector2i(0,11),Vector2i.ZERO) == '')
	press(c,KEY_L)
	assert(drag(c,Vector2i.ZERO,Vector2i(11,0)) == '')
	assert(c.history.back().cost.x == 11)
	press(c,KEY_BACKSPACE)
	c.bag.equip(c.bag.find_slot(c.bag.WINDOW))
	assert(drag(c,Vector2i(0,7),Vector2i(0,5)) == '')
	assert(c.parts.back().rect == Rect2i(0,5,1,3) and c.parts.back().turn == 1)
	c.bag.equip(c.bag.find_slot(c.bag.DOOR))
	var paid = c.bag.stock_snapshot()
	assert(drag(c,Vector2i(0,9),Vector2i(0,3)) == '先拆除格窗')
	assert(c.bag.stock_snapshot() == paid)
	press(c,KEY_Z)
	var before = c.bag.stock_snapshot()
	assert(drag(c,Vector2i(0,9),Vector2i(0,3)) == '')
	var door = c.index.find_kind(Vector2i(0,2),0,c.DOOR)
	assert(door.rect == Rect2i(0,2,1,8) and door.turn == 1)
	for y in 12:
		assert((c.index.find_kind(Vector2i(0,y),0,c.WALL) != null) == (y < 2 or y > 9))
	press(c,KEY_Z)
	assert(c.bag.stock_snapshot() == before)
	c.bag.equip(c.bag.find_slot(c.bag.WINDOW))
	assert(drag(c,Vector2i.ZERO,Vector2i(0,1)) == '')
	var retained = c.index.find_kind(Vector2i.ZERO,0,c.WINDOW)
	assert(retained.rect.size == Vector2i(1,2))
	c.bag.equip(c.bag.find_slot(c.bag.DOOR))
	assert(drag(c,Vector2i(0,2),Vector2i(0,9)) == '')
	assert(c.index.find_kind(Vector2i.ZERO,0,c.WINDOW) == retained)
	assert(c.index.find_kind(Vector2i.ZERO,0,c.WALL).rect == retained.rect)
	press(c,KEY_Z)
	assert(c.index.find_kind(Vector2i.ZERO,0,c.WINDOW) == retained)
	c.cursor = Vector2i(0,5)
	press(c,KEY_X)
	before = c.bag.stock_snapshot()
	assert(drag(c,Vector2i(0,2),Vector2i(0,9)) == '需要同向连续实墙')
	assert(c.bag.stock_snapshot() == before and not c.index.find_kind(Vector2i(0,2),0,c.DOOR))

func run():
	pointer_transactions()
	pointer_materials()
	pointer_openings()
	surface_depths()
	copies()
	replace_material()
	groups()
	templates()
	starter_house()
	views()
