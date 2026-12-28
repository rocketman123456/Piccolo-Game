extends 'res://cabin.gd'

# Each lot has its own construction grid and inventory, independent of the player's plot.
func _init():
	bag.unlocked.assign(['torii','lantern'])

func put(type: int,x: int,z: int,style = 0,rotation = 0,size = Vector2i.ZERO):
	var part = Piece.new(type,Vector2i(x,z),rotation,level,size)
	part.finish = style
	var error = geometry_error(part,Vector2.ZERO)
	if error: push_error('%s (%d,%d): %s' % [NAMES[type],x,z,error])
	else:
		parts.append(part)
		index.update(part,true,type == ROOF)
	return part

func pave(type: int,w: int,d: int,style: int):
	for z in range(0,d,4):
		for x in range(0,w,4):
			put(type,x,z,style,0,Vector2i(mini(4,w-x),mini(4,d-z)))

func span(x: int,z: int,n: int,style: int,rotation = 0):
	for i in range(0,n,4):
		put(WALL,x+(0 if rotation else i),z+(i if rotation else 0),style,rotation,Vector2i(mini(4,n-i),1))

func hall(title: String,curtain: int,plaster: int,tile: int,floors: int):
	var upper_depth = [13,10,14,11,13][curtain]
	for storey_index in floors:
		level = storey_index
		var facade = 13 if not level else upper_depth-1
		pave(BOARD,20,16 if not level else upper_depth,0)
		span(0,0,20,plaster)
		for x in [0,19]:
			span(x,1,facade-1,plaster,1)
			put(WINDOW,x,1,0,1)
		if not level:
			span(0,facade,6,plaster)
			span(14,facade,6,plaster)
			put(DOOR,6,facade,curtain).inscription = title
			for x in [1,15]:
				put(WINDOW,x,facade,1,0,Vector2i(4,1))
				put(PLANTER,x,14)
		else:
			span(0,facade,20,plaster)
			var windows = [[],[2,12],[1,7,13],[2,8,14],[1,11]][curtain]
			for x in windows:
				var w = [0,6,5,4,8][curtain]
				put(WINDOW,x,facade,1 if curtain == 4 else 2,0,Vector2i(w,1))
			if upper_depth <= 11:
				for x in range(0,20,4):
					put(BOARD,x,upper_depth,0,0,Vector2i(4,14-upper_depth))
					put(FENCE,x,13)
				for x in [2,14]: put(PLANTER,x,upper_depth)
	pave(ROOF,20,upper_depth if floors > 1 else 16,tile)

func gate():
	pave(BOARD,16,4,2)
	var entry = put(DOOR,4,1,GATE)
	entry.opened = true
	entry.inscription = '北山神社'
	for x in [0,14]: put(LANTERN,x,1,1)

func railing(d: int):
	pave(BOARD,16,d,0)
	for x in range(0,16,4): put(FENCE,x,d-1)

func install(layer,origin: Vector2):
	renderer.offset = origin-ORIGIN
	renderer.structure(self,layer)
