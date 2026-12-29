extends RefCounted

# Numeric fields accept integral values where simulation time or height may
# start as an integer; array indices and counters must stay integers.
static func number(value) -> bool:
	return value is int or (value is float and is_finite(value))

static func index(value,size: int) -> bool:
	return value is int and value>=0 and value<size

static func matches(value,kind: int) -> bool:
	if kind==TYPE_FLOAT: return number(value)
	if typeof(value)!=kind: return false
	return kind!=TYPE_VECTOR2 or value.is_finite()

static func fields(record,schema: Dictionary) -> bool:
	if not record is Dictionary: return false
	for key in schema:
		if not matches(record.get(key),schema[key]): return false
	return true

static func sequence(values,kind: int,size = -1) -> bool:
	if not values is Array or (size>=0 and values.size()!=size): return false
	for value in values:
		if not matches(value,kind): return false
	return true

static func mapping(values,keys: int,kind: int) -> bool:
	if not values is Dictionary: return false
	for key in values:
		if not matches(key,keys) or not matches(values[key],kind): return false
	return true
