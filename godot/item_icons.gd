extends RefCounted

const Bag = preload('res://bag.gd')
const WOOD = 'c47b45'
const GOLD = 'ffc978'
const STEEL = '90acbb'
const LIGHT = 'eff3da'
const JADE = '50ad9a'
const DARK = '734139'
static var textures = {}

# Visual keys only; saved inventory IDs remain unchanged.
enum { SHOVEL=100, SICKLE, ROD, MILK_PAIL, WATER_PAIL, SHEARS, NET, BUG_NET, POST, GRADED=128 }
const SPECIAL = {'建造锤':Bag.HAMMER,'水壶':Bag.CAN,'水桶':WATER_PAIL,'奶桶':MILK_PAIL,'剪毛剪':SHEARS,'渔网':NET,'捕虫网':BUG_NET}
const HEADS = {'斧':Bag.AXE,'镐':Bag.PICK,'铲':SHOVEL,'锄':Bag.HOE,'镰刀':SICKLE,'钓竿':ROD}
const METALS = ['c98144','858085','9cbcd4','49ccb1']
static var tool_ids := SPECIAL.duplicate()
static var hand_images := {}

static func _static_init():
	var book = preload('res://data/recipes/tools.tres')
	for i in book.entries.size():
		for kind in book.kinds: tool_ids[book.entries[i].prefix+kind] = GRADED+HEADS[kind]*4+i

static func shape(id: int) -> int:
	return (id-GRADED)/4 if id>=GRADED else id

static func in_hand(id: int) -> Image:
	if not hand_images.has(id): hand_images[id] = paint(id)
	return hand_images[id]

static func draw(canvas: Control, p: Vector2, id: int):
	if not textures.has(id): textures[id] = ImageTexture.create_from_image(paint(id))
	canvas.draw_texture_rect(textures[id],Rect2(p,Vector2(42,42)),false)

# Negative keys keep building actions separate from inventory and save IDs.
static func build_icon(mode: int) -> int:
	return Bag.HAMMER if mode == 0 else ~mode

static func paint(id: int) -> Image:
	var im = Image.create(21,21,false,Image.FORMAT_RGBA8)
	var pieces = building_parts(~id) if id < 0 else item_parts(shape(id))
	if id>=GRADED:
		for part in pieces:
			if part[4]==STEEL: part[4] = METALS[id%4]
	for r in pieces: im.fill_rect(Rect2i(r[0]-1,r[1]-1,r[2]+2,r[3]+2),Color('352739'))
	for r in pieces: im.fill_rect(Rect2i(r[0],r[1],r[2],r[3]),Color(r[4]))
	return im

static func building_parts(mode: int) -> Array:
	var pieces = []
	var coral = 'ff695e'
	var mint = '96e8c0'
	var blue = '437aa0'
	match mode:
		KEY_F6:
			pieces = [[4,9,13,10,LIGHT],[6,12,4,4,blue],[12,12,3,7,WOOD]]
			for i in 8: pieces.append([9-i,2+i,3+2*i,2,coral])
		KEY_F7:
			pieces = item_parts(Bag.SOFA)
		KEY_DELETE,KEY_K:
			pieces = item_parts(Bag.build_tool(mode))
			for i in 6:
				pieces += [[12+i,13+i,2,2,coral],[17-i,13+i,2,2,coral]]
		KEY_L:
			# Folding ruler with alternating long and short ticks.
			for i in 13:
				pieces += [[2+i,14-i,5,5,WOOD],[2+i,14-i,4,4,GOLD]]
			for i in range(0,13,2): pieces.append([2+i,14-i,1,1 if i%4 else 3,DARK])
		KEY_U:
			pieces = [[3,2,5,16,GOLD],[3,13,15,5,GOLD],[3,17,15,1,WOOD],[4,14,2,2,DARK]]
			for i in range(3,13,3): pieces += [[6,i,2,1,DARK],[19-i,13,1,2,DARK]]
		KEY_O,KEY_T:
			pieces = [[3,3,15,15,blue],[2,2,2,17,LIGHT],[17,2,2,17,LIGHT],[6,6,9,1,mint],[6,6,1,9,mint],[14,6,1,9,mint],[6,14,3,1,mint],[12,14,3,1,mint]]
			if mode == KEY_O:
				for i in 9: pieces += [[9+i,15-i,2,3,WOOD],[9+i,15-i,1,2,GOLD]]
				pieces += [[8,17,2,2,LIGHT],[17,6,2,2,coral]]
			else: pieces += [[10,6,1,5,LIGHT],[6,10,5,1,LIGHT],[12,10,3,1,LIGHT],[10,13,1,2,LIGHT]]
		KEY_J:
			pieces = item_parts(Bag.ROOF)
			pieces += [[15,1,2,7,LIGHT],[12,4,8,1,LIGHT],[14,3,4,3,GOLD],[15,4,2,1,LIGHT]]
		KEY_M,KEY_HOME:
			pieces = item_parts(Bag.BASKET)
			pieces += [[10,6,9,2,LIGHT],[14,3,1,8,mint],[15,4,1,6,mint],[16,5,1,4,mint],[17,6,2,2,mint]]
		KEY_9,KEY_INSERT:
			for i in [0,5]:
				pieces += [[3+i,2+i,10,12,LIGHT],[4+i,3+i,8,10,blue if not i else JADE],[6+i,5+i,4,1,LIGHT],[6+i,8+i,4,1,LIGHT]]
		KEY_P:
			pieces = [[4,3,12,6,JADE],[4,3,12,2,mint],[16,5,3,2,STEEL],[17,6,2,6,STEEL],[9,10,9,2,STEEL],[9,11,2,4,STEEL],[8,14,4,5,WOOD],[8,14,1,4,GOLD],[6,8,2,4,JADE]]
		KEY_EQUAL:
			pieces = [[2,3,8,7,WOOD],[2,3,8,2,GOLD],[4,6,4,1,GOLD],[11,11,8,7,JADE],[11,11,8,2,mint],[13,14,4,1,mint]]
			pieces += [[12,4,6,2,LIGHT],[16,5,2,4,LIGHT],[14,7,2,1,LIGHT],[3,15,6,2,LIGHT],[3,12,2,4,LIGHT],[5,13,2,1,LIGHT]]
		KEY_C:
			for i in 12: pieces += [[4+i,14-i,3,3,LIGHT],[5+i,15-i,2,2,JADE if i < 6 else STEEL]]
			pieces += [[12,3,6,5,JADE],[14,2,4,2,mint],[10,6,2,3,GOLD],[12,8,3,2,GOLD],[2,17,2,2,mint]]
	if mode in [KEY_K,KEY_HOME,KEY_INSERT]:
		for x in [1,19]:
			for y in [1,19]:
				var edge = coral if mode == KEY_K else GOLD
				pieces += [[mini(x,16),y,4,1,edge],[x,mini(y,16),1,4,edge]]
	return pieces

static func item_parts(id: int) -> Array:
	var pieces = []
	match id:
		Bag.HOE,Bag.AXE,Bag.PICK,Bag.HAMMER:
			for i in 12:
				pieces.append([3+i,15-i,3,3,WOOD])
				pieces.append([3+i,15-i,1,1,GOLD])
			match id:
				Bag.HOE: pieces += [[9,3,6,4,STEEL],[13,5,4,7,STEEL],[13,11,4,2,LIGHT],[9,3,5,1,LIGHT]]
				Bag.AXE: pieces += [[9,3,5,4,STEEL],[12,5,5,5,STEEL],[11,8,7,4,STEEL],[11,12,6,2,LIGHT],[10,3,3,1,LIGHT]]
				Bag.PICK:
					for i in 10:
						pieces += [[6+i,2+i*i/15,3,3,STEEL],[6+i,2+i*i/15,2,1,LIGHT]]
					pieces.append([17,9,1,4,STEEL])
				Bag.HAMMER: pieces += [[8,2,6,6,WOOD],[11,5,6,6,WOOD],[14,7,5,5,DARK],[8,2,6,2,GOLD],[11,5,6,1,GOLD]]
		SHOVEL,SICKLE,ROD,BUG_NET:
			for i in 13: pieces += [[2+i,16-i,3,3,WOOD],[2+i,16-i,1,1,GOLD]]
			match id:
				SHOVEL:
					pieces += [[10,5,7,6,STEEL],[12,3,6,6,STEEL],[15,2,4,4,STEEL],[12,3,6,1,LIGHT],[15,6,1,3,LIGHT],[2,15,5,1,GOLD],[6,16,1,3,GOLD]]
				SICKLE:
					pieces += [[10,4,4,4,STEEL],[12,2,5,3,STEEL],[16,3,3,6,STEEL],[14,8,4,3,STEEL],[10,10,6,2,STEEL],[8,10,3,1,LIGHT],[17,4,1,4,LIGHT],[12,11,3,1,LIGHT]]
				ROD:
					pieces += [[14,2,4,2,STEEL],[17,4,1,10,LIGHT],[16,12,3,3,'e85e46'],[17,15,1,3,STEEL],[15,17,2,1,STEEL],[14,16,1,2,LIGHT],[6,13,4,4,STEEL],[7,14,2,2,DARK]]
				BUG_NET:
					pieces += [[10,4,8,7,'93d7d5'],[12,10,5,3,STEEL],[9,4,2,5,LIGHT],[17,4,2,5,LIGHT],[11,2,6,2,LIGHT],[11,9,6,1,LIGHT],[13,5,1,4,LIGHT],[15,5,1,4,LIGHT]]
		MILK_PAIL,WATER_PAIL:
			var rim = LIGHT if id==MILK_PAIL else '5ac5ea'
			pieces = [[7,3,7,1,STEEL],[5,4,2,7,STEEL],[14,4,2,7,STEEL],[4,8,13,6,STEEL],[5,13,11,5,STEEL],[4,8,13,2,rim],[6,11,2,5,LIGHT],[5,17,11,1,DARK],[10,12,4,3,rim]]
		SHEARS:
			for i in 11: pieces += [[5+i,2+i,2,2,STEEL],[14-i,2+i,2,2,LIGHT]]
			for x in [3,12]: pieces += [[x,12,6,6,'df6046'],[x+2,14,2,2,DARK]]
			pieces += [[9,7,3,3,GOLD]]
		NET:
			for i in 5: pieces += [[2+i*3,5,1,12,JADE],[2,5+i*3,14,1,LIGHT]]
			for i in 4: pieces += [[2+i*4,3,3,3,GOLD],[2+i*4,17,2,2,STEEL]]
		POST:
			pieces = [[7,2,7,16,WOOD],[8,3,2,14,GOLD],[5,16,11,3,STEEL],[6,2,9,3,DARK],[7,2,7,1,GOLD]]
		Bag.CAN,Bag.BASKET:
			var can = id == Bag.CAN
			var base = JADE if can else WOOD
			pieces = [[6,4,8,2,base],[5,5,2,6,base],[13,5,2,6,base],[4,10,12,7,base],[3,9,14,2,LIGHT if can else GOLD]]
			if can: pieces += [[2,10,2,5,STEEL],[15,10,3,4,JADE],[17,7,2,4,JADE],[16,6,3,2,LIGHT],[6,11,2,5,'96e8c0']]
			else:
				for y in [12,15]: pieces += [[4,y,12,1,DARK],[6,y,3,1,GOLD],[12,y,2,1,GOLD]]
		Bag.WOOD,Bag.STONE,Bag.GLASS:
			for i in 3:
				var x = 3+2*(i%2)
				var y = 4+i*5
				if id == Bag.WOOD: pieces += [[x,y,13,4,WOOD],[x,y,4,4,GOLD],[x+1,y+1,2,2,DARK],[x+6,y,6,1,GOLD]]
				elif id == Bag.STONE: pieces += [[x,y+1,12,3,STEEL],[x+2,y,8,2,'d5d9cd'],[x+8,y+3,4,1,'59647b']]
				else: pieces += [[x,y,12,4,'4892ae'],[x,y,12,2,'9ae3de'],[x+3,y,2,2,LIGHT]]
		Bag.BOARD:
			pieces = [[2,14,17,3,DARK],[3,15,15,1,WOOD]]
			for i in 4:
				var x = 5-i
				var y = 3+3*i
				var w = 11+2*i
				var joint = 8+5*(i%2)
				pieces += [[x,y,w,3,WOOD],[x,y,w,1,GOLD],[x,y+2,w,1,DARK],[joint,y,1,2,DARK]]
		Bag.WALL:
			pieces = [[3,3,15,15,DARK]]
			for y in [4,7,10,13]:
				pieces += [[6,y,9,2,WOOD],[6,y,5,1,GOLD]]
			for x in [2,16]:
				pieces += [[x,2,3,16,WOOD],[x,2,1,16,GOLD],[x+1,4,1,1,DARK],[x+1,15,1,1,DARK]]
			pieces += [[2,2,17,1,GOLD],[6,16,9,1,WOOD]]
		Bag.WINDOW:
			pieces = [[3,3,15,14,DARK],[3,3,15,1,GOLD],[3,4,1,12,WOOD],[10,4,1,12,WOOD],[4,10,13,1,WOOD]]
			for x in [5,12]:
				for y in [5,11]:
					pieces += [[x,y,4,4,'4892ae'],[x,y,4,3,'9ae3de'],[x+1,y,2,1,LIGHT],[x,y+1,1,1,LIGHT]]
			pieces += [[2,16,17,2,WOOD],[2,16,17,1,GOLD]]
		Bag.DOOR:
			pieces = [[4,2,13,17,DARK],[4,2,13,1,GOLD],[4,3,1,16,WOOD]]
			for x in [6,9,12]: pieces += [[x,4,2,14,WOOD],[x,4,1,13,'e69d52']]
			for y in [5,15]: pieces += [[5,y,5,2,DARK],[5,y,4,1,STEEL],[6,y,1,1,LIGHT]]
			pieces += [[12,9,3,4,DARK],[12,10,2,2,GOLD],[12,10,1,1,LIGHT]]
		Bag.TABLE:
			for x in [5,14]: pieces += [[x,10,2,5,DARK]]
			for x in [3,15]: pieces += [[x,11,3,6,WOOD],[x,13,1,4,GOLD]]
			pieces += [[2,9,17,4,DARK],[4,5,13,2,WOOD],[4,5,13,1,GOLD],[3,7,15,2,'e69d52'],[2,9,17,2,WOOD],[2,9,17,1,GOLD],[5,11,11,1,WOOD],[7,7,4,1,GOLD]]
		Bag.BED:
			pieces = [[2,4,3,13,WOOD],[2,4,3,2,GOLD],[4,12,13,3,DARK],[4,13,13,1,WOOD],[4,8,14,4,LIGHT],[5,6,5,3,STEEL],[5,6,4,2,LIGHT],
				[9,7,9,6,JADE],[9,7,9,1,'96e8c0'],[9,7,2,6,LIGHT],[12,11,5,2,'337672'],[13,9,1,2,'96e8c0'],[16,10,3,7,WOOD],[16,10,3,2,GOLD]]
		Bag.ROOF:
			pieces = [[3,14,15,3,DARK],[4,15,13,1,WOOD]]
			for i in 4:
				var y = 3+3*i
				pieces += [[5-i,y,11+2*i,3,'b54838'],[5-i,y+2,11+2*i,1,DARK]]
				for x in range(5-i,15+i,4): pieces += [[x,y,2,2,'ed7944'],[x,y,2,1,GOLD]]
			pieces += [[4,3,13,2,'b54838'],[4,3,13,1,'ed7944'],[4,2,2,2,GOLD],[15,2,2,2,GOLD]]
		Bag.STAIRS:
			for y in [4,8,12,16]: pieces += [[6,y,9,2,WOOD],[6,y,9,1,GOLD]]
			for x in [4,14]: pieces += [[x,2,3,17,DARK],[x,2,2,16,WOOD],[x,2,1,16,GOLD]]
		Bag.CHAIR:
			pieces = [[4,2,2,15,WOOD],[13,2,2,15,DARK],[4,2,11,3,WOOD],[4,2,11,1,GOLD],[4,5,1,6,GOLD],[8,5,2,5,WOOD],
				[6,12,2,7,WOOD],[15,12,2,7,WOOD],[5,10,11,2,WOOD],[6,12,11,2,DARK],[5,10,10,1,GOLD],[6,12,11,1,GOLD],[6,14,1,4,GOLD],[15,14,1,4,GOLD]]
		Bag.CABINET:
			pieces = [[4,3,13,14,DARK],[3,2,15,2,WOOD],[3,2,15,1,GOLD],[4,17,2,2,WOOD],[15,17,2,2,WOOD],[4,16,13,1,WOOD]]
			for x in [5,11]:
				pieces += [[x,5,5,10,WOOD],[x,5,5,1,GOLD],[x+1,7,3,7,'a15437'],[x+1,7,1,7,'e69d52']]
			for x in [8,11]: pieces += [[x,9,2,3,DARK],[x,9,2,2,GOLD],[x,9,1,1,LIGHT]]
		Bag.BOOKCASE:
			pieces = [[3,2,15,17,DARK],[3,2,15,1,GOLD]]
			for y in [4,9,14]:
				pieces += [[4,y+3,13,1,WOOD],[5,y,2,3,JADE],[8,y+1,2,2,GOLD],[11,y,2,3,'dc6550'],[14,y,2,3,LIGHT]]
		Bag.SOFA:
			pieces = [[3,5,15,11,'29606b'],[4,5,6,6,JADE],[11,5,6,6,JADE],[4,12,13,2,'95d9b2'],[2,10,3,5,JADE],[16,10,3,5,JADE],[4,16,2,2,DARK],[15,16,2,2,DARK]]
		Bag.TV:
			pieces = [[2,3,17,12,'454155'],[4,5,10,8,STEEL],[5,6,6,1,LIGHT],[16,6,2,2,GOLD],[16,10,2,2,LIGHT],[3,15,15,3,WOOD],[5,16,11,1,DARK]]
		Bag.DESK:
			pieces = [[3,9,2,9,DARK],[12,9,6,9,WOOD],[2,7,17,3,WOOD],[2,7,17,1,GOLD],[4,5,7,2,LIGHT],[13,4,4,3,JADE],[13,11,4,1,DARK],[13,14,4,1,DARK]]
		Bag.STOVE:
			pieces = [[3,8,15,10,STEEL],[2,6,17,3,LIGHT],[4,5,5,2,DARK],[12,5,5,2,DARK],[5,10,2,2,DARK],[14,10,2,2,DARK],[5,13,11,4,'454155'],[7,14,7,1,GOLD]]
		Bag.SINK:
			pieces = [[3,9,15,9,JADE],[2,7,17,4,LIGHT],[5,8,11,2,'5384a1'],[9,3,2,5,STEEL],[10,3,4,2,STEEL],[10,11,1,7,DARK],[7,12,2,1,LIGHT],[12,12,2,1,LIGHT]]
		Bag.FRIDGE:
			pieces = [[5,2,11,17,LIGHT],[14,2,2,17,STEEL],[5,8,11,1,'526573'],[6,4,1,3,DARK],[6,10,1,5,DARK],[9,4,4,3,GOLD],[10,3,2,2,'c54a39']]
		Bag.PLANT:
			pieces = [[9,5,2,9,'588544'],[4,7,5,4,JADE],[7,2,4,5,'94c553'],[11,5,6,4,'54914b'],[7,13,7,6,WOOD],[5,12,11,2,GOLD]]
		Bag.LAMP:
			pieces = [[9,9,3,9,DARK],[6,17,9,2,WOOD],[5,3,11,8,GOLD],[7,4,7,6,LIGHT],[4,10,13,1,DARK],[5,2,11,1,WOOD]]
		Bag.SCREEN:
			pieces = [[3,3,15,14,GOLD],[3,17,3,2,DARK],[15,17,3,2,DARK]]
			for x in range(3,18,2): pieces.append([x,3,1,14,WOOD])
			for y in [3,10,16]: pieces.append([3,y,15,1,DARK])
		Bag.BENCH:
			pieces = [[4,11,3,6,DARK],[14,11,3,6,DARK],[2,8,17,4,WOOD],[3,6,15,2,GOLD],[2,9,17,1,GOLD]]
		Bag.PLANTER:
			pieces = [[3,8,15,5,'589249'],[3,12,15,6,WOOD],[2,11,17,2,GOLD],[4,15,13,1,DARK]]
			for x in [4,9,14]: pieces += [[x,5,3,4,LIGHT if x == 9 else 'f58a99'],[x+1,6,1,1,GOLD]]
		Bag.FENCE:
			for y in [7,13]: pieces.append([2,y,17,2,DARK])
			for x in [3,7,11,15]: pieces += [[x,4,3,14,WOOD],[x,4,1,13,GOLD],[x+1,7,1,1,DARK]]
		Bag.LANTERN:
			pieces = [[5,17,11,2,STEEL],[9,11,3,6,STEEL],[5,11,11,2,'697284'],[6,6,9,5,'525569'],[8,6,5,5,GOLD],[9,7,3,3,LIGHT],[4,5,13,2,STEEL],[8,2,5,3,'697284']]
		Bag.EGG:
			pieces = [[8,3,5,15,'edb581'],[6,6,9,11,'edb581'],[5,9,11,6,'edb581'],[7,8,2,5,LIGHT]]
		Bag.MILK:
			pieces = [[7,4,7,13,LIGHT],[5,8,11,10,LIGHT],[6,2,9,3,'659ecd'],[5,11,11,4,'659ecd'],[8,10,3,5,LIGHT]]
		Bag.FERTILIZER,Bag.FEED:
			pieces = [[6,3,9,15,WOOD],[4,8,13,10,WOOD],[6,5,9,2,DARK],[6,10,9,6,LIGHT],[8,11,5,4,JADE if id == Bag.FERTILIZER else GOLD]]
		Bag.MEAL:
			pieces = [[2,6,17,11,'b54838'],[3,5,15,10,DARK],[4,6,8,8,LIGHT],[7,9,2,2,'b54838'],[13,6,4,4,GOLD],[13,11,4,3,JADE]]
		Bag.PICKLES,Bag.HONEY:
			pieces = [[5,5,11,13,LIGHT],[4,7,13,9,JADE if id == Bag.PICKLES else 'dc8533'],[5,3,11,3,GOLD],[7,10,7,4,LIGHT]]
		Bag.PLANK:
			for i in 3: pieces += [[3,4+i*5,15,3,WOOD],[4,4+i*5,13,1,GOLD]]
		Bag.BLOCK:
			pieces = [[3,6,15,10,'57627a'],[3,5,15,7,STEEL],[4,5,13,2,LIGHT]]
		Bag.WOOD_PANEL:
			for i in 4: pieces.append([3+i*4,3,3,15,WOOD])
			for y in [6,13]: pieces.append([2,y,17,2,GOLD])
		Bag.STONE_PANEL:
			for i in 3:
				var seam = 6 if i == 1 else 10
				pieces += [[2,4+5*i,seam-2,4,STEEL],[seam+1,4+5*i,18-seam,4,'697284']]
		Bag.SOUP,Bag.STEW:
			pieces = [[7,3,1,4,LIGHT],[12,2,1,4,LIGHT],[3,9,15,5,DARK],[5,14,11,3,'b54838'],[4,8,13,3,LIGHT if id == Bag.STEW else GOLD],[7,8,3,2,JADE],[12,9,2,2,WOOD]]
		Bag.OMELET:
			pieces = [[2,11,17,5,STEEL],[4,7,13,7,WOOD],[4,6,13,5,GOLD],[8,7,1,6,LIGHT],[12,7,1,6,LIGHT]]
		Bag.OFFERING:
			pieces = [[7,13,7,5,WOOD],[2,11,17,3,'b54838'],[5,7,11,4,LIGHT],[8,4,5,3,LIGHT],[9,2,3,3,GOLD],[3,9,4,2,JADE]]
		Bag.DRIED:
			pieces = [[3,5,15,2,DARK],[5,7,3,11,WOOD],[10,7,3,9,GOLD],[15,7,2,12,WOOD]]
		Bag.COAT:
			pieces = [[3,5,15,9,STEEL],[6,4,9,14,STEEL],[9,4,3,4,DARK],[10,8,1,10,LIGHT],[12,10,2,3,LIGHT]]
		_:
			var crop = id
			if id in Bag.SEEDS:
				pieces += [[3,2,15,17,WOOD],[4,5,13,11,GOLD],[3,2,15,2,LIGHT]]
				crop = Bag.CROPS[Bag.SEEDS.find(id)]
			match crop:
				Bag.POTATO: pieces += [[6,7,9,10,WOOD],[4,9,13,6,WOOD],[7,8,5,2,GOLD],[8,12,1,1,DARK],[13,11,1,1,DARK]]
				Bag.CABBAGE: pieces += [[5,7,11,10,'578e46'],[4,9,13,6,'96ca62'],[7,6,7,7,'b6df72'],[9,11,3,4,'578e46']]
				Bag.CUCUMBER:
					for i in 10: pieces += [[4+i,13-i,4,4,'3b8858'],[5+i,13-i,1,2,'8abc60']]
				Bag.PUMPKIN: pieces += [[9,5,3,5,'549049'],[4,9,13,7,'c15c31'],[6,8,9,9,'ed8835'],[9,8,3,9,GOLD]]
				Bag.TOMATO,Bag.STRAWBERRY:
					pieces += [[5,8,11,6,'ce3b43'],[7,7,7,9,'ec5353'],[8,5,5,4,'568946'],[7,9,2,2,LIGHT]]
					if crop == Bag.STRAWBERRY: pieces += [[9,16,3,2,'ce3b43'],[11,10,1,2,GOLD],[9,13,1,2,GOLD],[13,12,1,1,GOLD]]
				_:
					pieces += [[6,5,3,3,'4f9048'],[9,7,3,3,'4f9048'],[11,4,4,4,'85bf50'],[10,9,2,9,DARK]]
					var root = 'f47c38' if crop == Bag.CARROT else LIGHT
					for i in 4: pieces += [[6+i,9+i*2,9-2*i,2,root],[7+i,9+i*2,1,1,'fffad8']]
	return pieces
