extends RefCounted

const ZSTD = FileAccess.COMPRESSION_ZSTD
const MAX_PAGE = 4 * 1024 * 1024
const MAX_TOTAL = 128 * 1024 * 1024
const SPATIAL = {
	'water':['tiles','levels','flow','irrigated','closed','storage','stock','traps','fed','deep'],
	'mines':['nodes','floor','walls','spent','pits'],
	'flora':['cells','drops','cleared'],
	'build':['sites','floors','roofs','heights','turns','open','off','boxes','plans','reserved'],
	'beasts':['pollen','hives','stations']}
var _cache := {}

# Rendering dirtiness is transient and does not cover e.g. stock changes.
# Compare exact bytes rather than relying on dirty flags or a 32-bit hash.
func pack(world,state: Dictionary) -> Dictionary:
	var pages = {}
	for id in SPATIAL:
		var fields = world.get(id).data
		state[id] = {}
		for name in fields:
			if name in SPATIAL[id]: continue
			var value = fields[name]
			state[id][name] = value.duplicate(true) if value is Dictionary or value is Array else value
		for field in SPATIAL[id]:
			state[id][field] = {}
			var cells = fields[field]
			for k in cells:
				var zone = Vector3i(k.x>>4,k.y,k.z>>4)
				pages.get_or_add(zone,{}).get_or_add(id,{}).get_or_add(field,{})[k] = cells[k]
	var next = {}
	for zone in pages:
		var raw = var_to_bytes(pages[zone])
		var entry = _cache.get(zone)
		if not entry or entry.raw!=raw:
			entry = {raw=raw,block=raw.compress(ZSTD)}
		next[zone] = entry
		pages[zone] = [raw.size(),entry.block]
	_cache = next
	return pages

# Stage the complete spatial state before assigning any model. Keep the
# compressed snapshot itself reusable (journal previews, new-book seed).
static func unpack(state: Dictionary) -> Dictionary:
	if not state.get('pages') is Dictionary or state.pages.is_empty(): return {}
	var result = {}
	for id in SPATIAL:
		if not state.get(id) is Dictionary: return {}
		result[id] = state[id].duplicate(true)
		for field in SPATIAL[id]:
			var empty = state[id].get(field)
			if not empty is Dictionary or not empty.is_empty(): return {}
			result[id][field] = {}
	var total = 0
	for zone in state.pages:
		if not zone is Vector3i or zone.y not in [0,1]: return {}
		var record = state.pages[zone]
		if not record is Array or record.size()!=2 or not record[0] is int or not record[1] is PackedByteArray: return {}
		var size = record[0]
		if size<=0 or size>MAX_PAGE: return {}
		total += size
		if total>MAX_TOTAL or not record[1].size() or record[1].size()>MAX_PAGE: return {}
		var raw = record[1].decompress(size,ZSTD)
		if raw.size()!=size: return {}
		var page = bytes_to_var(raw)
		if not page is Dictionary or page.is_empty(): return {}
		for id in page:
			if id not in SPATIAL or not page[id] is Dictionary or page[id].is_empty(): return {}
			for field in page[id]:
				if field not in SPATIAL[id]: return {}
				var cells = page[id][field]
				if not cells is Dictionary or cells.is_empty() or cells.size()>256: return {}
				for k in cells:
					if not k is Vector3i or Vector3i(k.x>>4,k.y,k.z>>4)!=zone: return {}
				result[id][field].merge(cells)
	return result
