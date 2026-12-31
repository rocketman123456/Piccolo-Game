extends RefCounted

const Format = preload('res://core/save/format.gd')
const Schema = preload('res://core/save/schema.gd')
const Pack = preload('res://foundation/pack.gd')
const House = preload('res://foundation/house.gd')
const Garden = preload('res://foundation/garden.gd')
const Mountain = preload('res://foundation/mountain.gd')
const PATH = 'user://narusaka-foundation-1.sav'
var path := PATH
var has_progress := false
var backup_loaded := false
var blocked := false
var shop_floor := 0

func load_game(game) -> String:
	if not path: return ''
	for candidate in [path,path+'.bak']:
		if not FileAccess.file_exists(candidate): continue
		var data = Format.read(candidate,false)
		if _restore(game,data):
			has_progress = true
			backup_loaded = candidate != path
			blocked = false
			return '已恢复上次有效的备份' if backup_loaded else ''
		blocked = true
	return '基础版存档损坏，已暂停写入以保留原文件' if blocked else ''

func _restore(game,data: Dictionary) -> bool:
	if data.get('foundation') != 1: return false
	if not Schema.index(data.get('shop_floor',0),House.LEVELS): return false
	if not Schema.fields(data,{position=TYPE_VECTOR2,angle=TYPE_FLOAT,pack=TYPE_DICTIONARY,garden=TYPE_DICTIONARY,house=TYPE_DICTIONARY}): return false
	if not Schema.index(data.get('region'),game.MAPS.size()): return false
	if not Schema.index(data.get('depleted',0 if data.has('piles') else -1),1 << 32): return false
	if not Schema.index(data.get('mine_depleted',0),1 << game.Mine.TOTAL): return false
	if not data.get('in_mine',false) is bool or (data.get('in_mine',false) and data.region != 0): return false
	if not Schema.sequence(data.get('books'),TYPE_STRING) or 'start' not in data.books: return false
	for book in data.books:
		if not game.crafting.UNLOCKS.has(book): return false
	var pack = Pack.new()
	if not pack.restore(data.pack): return false
	var garden = Garden.new()
	if not garden.restore(data.garden): return false
	var drops = game.Drops.new()
	if not drops.restore(data.get('drops',[])): return false
	var house = House.new(pack)
	if not house.load_layout(data.house): return false
	# Old saves used bits 28–31 for boulders before the mine was added.
	var mask: int = data.get('depleted',0)
	if not data.has('drops'): mask &= (1 << 28)-1
	if not garden.load_forest(data.get('forest'),house,mask): return false
	if data.has('piles'):
		if not data.piles is Dictionary: return false
		for p in data.piles:
			if not p is Vector2 or not Mountain.BOUNDS.has_point(p) or data.piles[p] not in ['twig','stone']: return false
		garden.piles.assign(data.piles)
	else:
		var items = data.get('ground_items',Mountain.LOOSE)
		if data.has('ground_items') and (not items is Array or items.size() != 32): return false
		for i in items.size():
			var p = items[i]
			if not p is Vector2: return false
			if p == Vector2.INF or mask & (1 << i): continue
			if not Mountain.BOUNDS.has_point(p): return false
			garden.piles[p] = 'twig' if i < Mountain.LOOSE.size() else 'stone'
	game.pack = pack
	game.garden = garden
	game.house = house
	game.crafting.books.assign(data.books)
	game.drops = drops
	game.mine_depleted = data.get('mine_depleted',0)
	game.in_mine = data.get('in_mine',false)
	game.region = data.region
	game.player = data.position
	shop_floor = data.get('shop_floor',0)
	game.camera.angle = data.angle
	return true

# Keep both generations outside the rotating backup before starting another game.
func archive_progress() -> bool:
	var folder := path+'.history/'+Time.get_datetime_string_from_system().replace(':','-')
	var base := folder
	var index := 1
	while DirAccess.dir_exists_absolute(folder):
		index += 1
		folder = base+'-'+str(index)
	if DirAccess.make_dir_recursive_absolute(folder) != OK: return false
	for file in [path,path+'.bak']:
		if not FileAccess.file_exists(file): continue
		var copy: String = folder+'/'+file.get_file()
		if DirAccess.copy_absolute(file,copy) != OK: return false
		var digest := FileAccess.get_sha256(file)
		if not digest or digest != FileAccess.get_sha256(copy): return false
	return true

func store(game) -> bool:
	if not path: return true
	if blocked: return false
	var data = {'version':Format.VERSION,'foundation':1,'region':game.region,'position':game.player,
		'angle':game.camera.angle,'pack':game.pack.snapshot(),'books':game.crafting.books,
		'garden':game.garden.snapshot(),'house':game.house.layout_snapshot(),'piles':game.garden.piles,
		'in_mine':game.in_mine,'mine_depleted':game.mine_depleted,'drops':game.drops.items,'forest':game.garden.forest}
	if game.region and game.world.shops.active: data.shop_floor = game.world.shops.active.storey
	var temp := path+'.tmp'
	if not Format.store(temp,data) or Format.read(temp,false).is_empty(): return false
	if not backup_loaded and FileAccess.file_exists(path):
		if DirAccess.rename_absolute(path,path+'.bak') != OK: return false
	if DirAccess.rename_absolute(temp,path) != OK: return false
	has_progress = true
	backup_loaded = false
	return true
