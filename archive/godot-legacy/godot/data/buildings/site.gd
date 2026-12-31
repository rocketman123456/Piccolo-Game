extends RefCounted

# A view over one occupied site, never a second copy of its save state. The
# key includes world side and storey. Floors and roofs can coexist with it.
const Facility = preload('res://data/buildings/facility.gd')
var key: Vector3i
var definition: Facility
var _story: Dictionary
var _data: Dictionary

func _init(k: Vector3i,entry: Facility,story: Dictionary,data: Dictionary):
	key = k
	definition = entry
	_story = story
	_data = data

func blocks(offset: Vector2) -> bool:
	if key in _story.open: return false
	match definition.shape:
		'open': return false
		'fence': return true
		'thin': return (offset.x if _story.turns[key][1]%2 else offset.y)<.23
		'small': return maxf(offset.x,offset.y)<.25
	return maxf(offset.x,offset.y)<.48

func toggle() -> bool:
	var door = definition.action=='door'
	var flags = _story.open if door else _story.off
	if not flags.erase(key): flags[key] = true
	return (key in flags)==door

func items() -> Dictionary:
	return _story.boxes[key]

func quality(create=false) -> Dictionary:
	if create: return _data.get_or_add('box_quality',{}).get_or_add(key,{})
	return _data.get('box_quality',{}).get(key,{})

func instances(create=false) -> Dictionary:
	if create: return _data.get_or_add('box_instances',{}).get_or_add(key,{})
	return _data.get('box_instances',{}).get(key,{})

func label() -> String:
	return _data.get('box_names',{}).get(key,definition.id)

func route() -> Dictionary:
	return _data.get('routes',{}).get(key,{})
