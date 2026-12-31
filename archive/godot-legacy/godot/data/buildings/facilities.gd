extends RefCounted

const Facility = preload('res://data/buildings/facility.gd')
const BOOK = preload('res://data/buildings/wild.tres')
static var definitions := {}
static var _groups := {}
static var uses := {}

static func _static_init():
	for entry in BOOK.entries:
		var id = entry.id
		assert(id and not definitions.has(id),'Duplicate or empty facility ID: '+id)
		definitions[id] = entry
		if entry.action=='workshop': _index('stations',id)
		if entry.fixed: continue
		_index('placeable',id)
		_index(entry.layer,id)
		if entry.action: _index(entry.action,id)
		if entry.action!='workshop' and not entry.livestock: _index('build',id)
		if entry.room: uses.get_or_add(entry.room,[]).append(id)
		if entry.shape=='open': _index('open',id)
		if entry.layer=='floor' and entry.category=='楼梯': _index('stairs',id)
		for flag in ['indoor_floor','support','wall','livestock','home','bench','heat','hydraulic']:
			if entry.get(flag): _index(flag,id)

static func _index(key,id):
	_groups.get_or_add(key,[]).append(id)

static func group(key: String) -> Array:
	return _groups[key]

static func definition(id) -> Facility:
	return definitions.get(id)

static func bench_level(id) -> int:
	var entry = definition(id)
	return entry.bench if entry else 0

static func heats(id) -> bool:
	var entry = definition(id)
	return entry!=null and entry.heat
