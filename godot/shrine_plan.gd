extends 'res://blueprints.gd'

# Coordinates below are quarter-metre cells on the same grid as a player build.
const SERVICES = [DESK,STOVE,BOOKCASE,TABLE]
const HALL = {'正门':Vector2(0,-2),'社务所':Vector2(-7,-4),'御厨房':Vector2(7,-4),
	'藏书阁':Vector2(-7,-10),'神乐殿':Vector2(7,-10)}
var altar: Piece
var stations: Array[Piece] = []

func assemble(inventory,rooms: Array,completed: int,offerings: int,saved: Dictionary):
	configure_lot(Vector2(-11,-14),Vector2i(88,56))
	renderer.show_boundary = false
	bag = inventory
	# The public deck and its service lanes cannot be sold for personal stock.
	for z in range(4,52,4):
		for x in range(4,84,4):
			put(BOARD,x,z,SHRINE.wing_floor if x < 28 or x >= 60 else SHRINE.central_floor)
	put(BOARD,23,52,2)
	altar = put(TABLE,23,53,offerings+1)
	for i in rooms.size():
		var cell = cell_at(HALL[rooms[i]])-Vector2i(2,5)
		var station = piece(SERVICES[i],cell)
		if i == 3: station.finish = 8
		if i < completed: station = put(station.kind,cell.x,cell.y,station.finish)
		stations.append(station)
	reserved.assign([Rect2(-.65,-11,1.3,11),Rect2(-7.5,-4.5,15,1),Rect2(-7.5,-10.5,15,1)])
	var entrance = put(DOOR,40,51,SHRINE.entrance)
	entrance.opened = true
	entrance.inscription = SHRINE.inscription
	renderer.hall_entry = entrance
	for x in [28,59]:
		for z in [12,36]: put(DOOR,x,z,SHRINE.passage,1).opened = true
	protect_layout()
	if saved:
		restore_layout(saved)
		return
	# Walls, roofs and fittings are ordinary editable pieces, seeded once.
	span(4,4,80,SHRINE.wall)
	for x in [4,83]:
		span(x,5,46,SHRINE.wall,1)
		for z in [12,36]: put(WINDOW,x,z,SHRINE.window,1)
	# Recess both wings behind an open gallery. Leave the offering table clear.
	for x in [5,60]:
		span(x,47,23,SHRINE.wall)
		for offset in [2,13]: put(WINDOW,x+offset,47,SHRINE.window)
		for offset in [0,10,19]: put(FENCE,x+offset,51,2)
		for offset in [1,5,9,13,17]: put(FENCE,x+offset,50,1)
	for x in [28,48]:
		span(x,51,12,SHRINE.wall)
		put(WINDOW,x+2,51,SHRINE.window)
	for x in [28,59]:
		span(x,5,7,SHRINE.wall,1)
		span(x,20,16,SHRINE.wall,1)
		span(x,44,7,SHRINE.wall,1)
	for x in [5,60]: span(x,28,23,SHRINE.partition)
	for cell in SHRINE.cabinets: put(CABINET,cell.x,cell.y)
	for cell in SHRINE.benches: put(BENCH,cell.x,cell.y)
	for x in [32,52]:
		for z in [8,25,46]: put(FENCE,x,z,2)
		put(FENCE,x,50,1)
	for x in range(36,52,4): put(FENCE,x,9,3)
	put(TABLE,SHRINE.altar_cell.x,SHRINE.altar_cell.y,8)
	for z in range(4,52,4):
		for x in range(4,84,4): put(ROOF,x,z,SHRINE.roof,int(x<28 or x>=60))
	cursor = Vector2i(44,44)

func restore_service(i: int,cost: Dictionary) -> String:
	var station = stations[i]
	var existing = index.find_kind(station.rect.position,0,station.kind)
	if existing and existing.rect == station.rect and existing.finish == station.finish and existing.turn == station.turn:
		stations[i] = existing
		protect_piece(existing)
		return ''
	var error = geometry_error(station,last_position)
	if error: return '请先腾出修缮位置 · '+error
	if not bag.trade(cost,{}): return '材料不足 · 请带齐未锁定的建材'
	var result = add_layout(station)
	assert(result.is_empty(),result)
	protect_piece(station)
	return ''
