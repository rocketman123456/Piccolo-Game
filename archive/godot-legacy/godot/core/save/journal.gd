extends RefCounted

# A complete committed world, never a construction draft or a pending animation.
const Format = preload('res://core/save/format.gd')
const Validate = preload('res://core/save/validate.gd')
const VERSION = Format.VERSION
const SECTIONS = ['bag','cabin','farm','life','supplies','story']
var base: String
var wilderness := false
var warning = ''
var book := 1

func _path(slot: String,id: int) -> String:
	return base+('' if id == 1 else 'book-%d-' % id)+slot

func books() -> Array[int]:
	var ids: Array[int] = [1]
	var prefix = base.get_file()+'book-'
	for file in DirAccess.get_files_at(base.get_base_dir()):
		if not file.begins_with(prefix): continue
		var parts = file.trim_prefix(prefix).split('-',true,1)
		if parts.size() != 2 or parts[1] not in ['auto','manual','auto.bak','manual.bak']: continue
		var id = parts[0].to_int()
		if id > 1 and id not in ids: ids.append(id)
	ids.sort()
	return ids

func resume() -> Dictionary:
	if FileAccess.file_exists(base+'current'):
		var id = FileAccess.get_file_as_string(base+'current').to_int()
		if id in books(): book = id
	var data = load_slot('auto')
	if data: return data
	var issue = warning
	data = load_slot('manual')
	if data: warning = '自动档不可用，已接续手动档'
	elif issue: warning = issue
	return data

func activate(id: int) -> bool:
	var path = base+'current'
	var file = FileAccess.open(path+'.tmp',FileAccess.WRITE)
	if not file: return false
	var written = file.store_string(str(id))
	file.close()
	if not written or FileAccess.get_file_as_string(path+'.tmp')!=str(id) or DirAccess.rename_absolute(path+'.tmp',path)!=OK:
		DirAccess.remove_absolute(path+'.tmp')
		return false
	book = id
	return true

func _init(prefix: String):
	base = prefix

func capture(town) -> Dictionary:
	var positions = town.positions.duplicate()
	if not town.precinct.active: positions[int(town.mystery)] = town.player
	var data = {'version':VERSION,'minutes':town.minutes,'speed':town.speed,'positions':positions,'quarter':town.quarter,'street':town.mystery}
	data.street_floor = town.street_floor
	data.street_layout = 5
	data.outfit = town.recipes[0].outfit
	data.shrine = [town.shrine.stage,town.shrine.last_gift]
	data.precinct = town.precinct.snapshot()
	if wilderness:
		data.wild = town.wild.snapshot()
		data.bag = town.bag.snapshot()
		data.story = town.story.snapshot()
		data.community = {friendship=town.life.friendship.duplicate(),completed=town.life.completed.duplicate(),last_fair=town.life.last_fair}
		return data
	for section in SECTIONS:
		data[section] = (town.residence if section == 'cabin' else town.get(section)).snapshot()
	return data

func restore(town,data: Dictionary):
	if wilderness:
		town.bag.restore(data.bag)
		town.wild.restore(data.wild)
		town.story.restore(data.story)
		town.story.sync_clock(data.minutes)
		var community = data.community
		town.life.friendship.assign(community.friendship)
		town.life.completed = community.completed.duplicate()
		town.life.last_fair = community.last_fair
	for section in ([] if wilderness else SECTIONS):
		var model = town.residence if section == 'cabin' else town.get(section)
		model.restore(data[section])
	town.shrine.stage = data.shrine[0]
	town.shrine.last_gift = data.shrine[1]
	town.set_outfit(data.outfit)
	town.minutes = data.minutes
	town.speed = data.speed
	town.positions = data.positions.duplicate()
	town.street_floor = data.street_floor
	# Relocate only in the district that changed since the saved layout.
	var layout = data.get('street_layout',0)
	if layout < 4 and town.positions[1].x < town.Street.Plan.TOWN.end.x:
		town.positions[1] = town.Street.Plan.STATION
		town.street_floor = 0
	elif layout < 4 and town.positions[1].x >= town.Street.Plan.ESTATE.position.x:
		town.positions[1] = town.Street.Plan.START
		town.street_floor = 0
	elif layout == 4 and town.Street.Plan.ESTATE.has_point(town.positions[1]):
		for lot in town.Street.Plan.lots():
			if lot.stall and lot.bounds.has_point(town.positions[1]):
				town.positions[1] = lot.door+lot.facing*2.5
				town.street_floor = 0
				break
	town.quarter = data.quarter
	town.precinct.restore(data.precinct)
	if wilderness and data.street: town.wild.reset_systems()
	town.autosave_due = false
	town.save_in = 90
	town.retry_in = 0
	town.load_area(data.street,true)

func _read(path: String) -> Dictionary:
	var data = Format.read(path,wilderness)
	return data if data and Validate.snapshot(data,wilderness) else {}

func load_slot(slot: String,id = 0) -> Dictionary:
	warning = ''
	var path = _path(slot,id if id else book)
	var data = _read(path)
	if data.is_empty():
		data = _read(path+'.bak')
		if data: warning = '主存档不可用，已读取上次备份'
		elif FileAccess.file_exists(path) or FileAccess.file_exists(path+'.bak'): warning = '存档不可用，未载入进度'
	return data

func save(town,slot: String) -> bool:
	if town.cabin.editing or town.session.pending.is_valid(): return false
	return write(slot,book,capture(town))

func write(slot: String,id: int,data: Dictionary) -> bool:
	var path = _path(slot,id)
	var temp = path+'.tmp'
	if Format.store(temp,data) and _read(temp):
		# Never replace a good backup with a damaged primary.
		if not _read(path) or DirAccess.rename_absolute(path,path+'.bak')==OK:
			if DirAccess.rename_absolute(temp,path)==OK: return true
	if FileAccess.file_exists(temp): DirAccess.remove_absolute(temp)
	return false
