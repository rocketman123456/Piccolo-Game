extends RefCounted

const USES = 60
const TOOL_BOOK = preload('res://data/recipes/tools.tres')
static var DURABLE := {}

static func _static_init():
	for grade in TOOL_BOOK.entries.size():
		for kind in TOOL_BOOK.kinds: DURABLE[TOOL_BOOK.entries[grade].prefix+kind] = grade

# Counts and premium bins are indexes. A move transfers the actual records,
# never a freshly minted replacement. Cargo needs no separate premium index.
static func create(copies: Dictionary,id,n: int,grade: int):
	var units = copies.get_or_add(id,[])
	for i in n: units.append({durability=USES,quality=grade})

static func remove(items,quality,copies,id,n,slot=0,destination=null) -> Array:
	var units = copies[id]
	var removed = [0,0,0]
	for i in range(slot,slot+n):
		var unit = units[i]
		removed[unit.quality] += 1
		if destination!=null: destination.append(unit)
	if n==units.size(): copies.erase(id)
	else:
		for i in range(slot+n,units.size()): units[i-n] = units[i]
		units.resize(units.size()-n)
	_debit(items,quality,id,n,removed)
	return removed

static func move(src,dst,id,n,slot) -> bool:
	if slot<0 or n<=0 or slot+n>src.items.get(id,0): return false
	var incoming = dst.instances.get_or_add(id,[])
	var bins = remove(src.items,src.quality,src.instances,id,n,slot,incoming)
	for grade in 3:
		if bins[grade]: give(dst.items,dst.quality,id,bins[grade],grade)
	return true

# Only premium units are stored. Both containers consume highest grade first.
static func grades(items: Dictionary,quality: Dictionary,id,n: int=-1) -> Array:
	var total: int = items.get(id,0)
	if n>=0: total = mini(total,n)
	var bins = quality.get(id)
	if not bins: return [total,0,0]
	var top = mini(total,bins[2])
	var good = mini(total-top,bins[1])
	return [total-top-good,good,top]

static func give(items: Dictionary,quality,id,n: int,grade: int=0):
	if n<=0 or grade<0 or grade>2: return
	items[id] = items.get(id,0)+n
	if grade and quality!=null: quality.get_or_add(id,[0,0,0])[grade] += n

static func take(items: Dictionary,quality: Dictionary,id,n: int) -> Array:
	if n<=0 or items.get(id,0)<n: return [0,0,0]
	var removed = grades(items,quality,id,n)
	_debit(items,quality,id,n,removed)
	return removed

static func _debit(items,quality,id,n,removed):
	items[id] -= n
	if not items[id]: items.erase(id)
	if quality==null: return
	var bins = quality.get(id)
	if bins:
		bins[1] -= removed[1]
		bins[2] -= removed[2]
		if not bins[1] and not bins[2]: quality.erase(id)
