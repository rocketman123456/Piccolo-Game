extends RefCounted

# A complete committed world, never a construction draft or a pending animation.
const VERSION = 1
const MAGIC = 0x4e393653
const SECTIONS = ['bag','cabin','farm','life','supplies','story']
var base: String
var warning = ''

func _init(prefix: String):
	base = prefix

func capture(town) -> Dictionary:
	var positions = town.positions.duplicate()
	positions[int(town.mystery)] = town.player
	var data = {'version':VERSION,'minutes':town.minutes,'speed':town.speed,'positions':positions,'quarter':town.quarter,'street':town.mystery}
	data.outfit = town.recipes[0].outfit
	for section in SECTIONS:
		data[section] = town.get(section).snapshot()
	return data

func restore(town,data: Dictionary):
	for section in SECTIONS:
		town.get(section).restore(data[section])
	town.set_outfit(data.outfit)
	town.minutes = data.minutes
	town.speed = data.speed
	town.positions = data.positions
	town.quarter = data.quarter
	town.turn_lag = town.quarter*PI/2
	town.angle = town.turn_lag
	town.player = town.positions[int(town.mystery)]
	town.camera_ready = false
	town.load_area(data.street)

func _read(path: String) -> Dictionary:
	if not FileAccess.file_exists(path): return {}
	var file = FileAccess.open(path,FileAccess.READ)
	if not file or file.get_length() < 12 or file.get_32() != MAGIC: return {}
	var length = file.get_32()
	if length != file.get_length()-12: return {}
	var checksum = file.get_32()
	var bytes = file.get_buffer(length)
	if hash(bytes) != checksum: return {}
	var data = bytes_to_var(bytes)
	if not data is Dictionary or data.get('version') != VERSION: return {}
	for section in SECTIONS:
		if not data.get(section) is Dictionary: return {}
	return data

func load_slot(slot: String) -> Dictionary:
	warning = ''
	var path = base+slot
	var data = _read(path)
	if data.is_empty():
		data = _read(path+'.bak')
		if data: warning = '主存档不可用，已读取上次备份'
		elif FileAccess.file_exists(path) or FileAccess.file_exists(path+'.bak'): warning = '存档不可用，未载入进度'
	return data

func save(town,slot: String) -> bool:
	if town.cabin.editing or town.session.pending.is_valid(): return false
	var path = base+slot
	var temp = path+'.tmp'
	var bytes = var_to_bytes(capture(town))
	var file = FileAccess.open(temp,FileAccess.WRITE)
	if not file: return false
	file.store_32(MAGIC)
	file.store_32(bytes.size())
	file.store_32(hash(bytes))
	file.store_buffer(bytes)
	file.close()
	if _read(temp).is_empty(): return false
	# Never replace a good backup with a damaged primary.
	if not _read(path).is_empty():
		if DirAccess.rename_absolute(path,path+'.bak') != OK: return false
	return DirAccess.rename_absolute(temp,path) == OK
