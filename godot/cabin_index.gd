extends RefCounted

# A bucket holds just the overlapping layers at one quarter-metre cell.
var cells = {}
var roofs = {}
const EMPTY = []

func at(cell: Vector2i,level: int) -> Array:
	return cells.get(Vector3i(cell.x,cell.y,level),EMPTY)

func find_kind(cell: Vector2i,level: int,kind: int):
	for item in at(cell,level):
		if item.kind == kind: return item
	return null

func query(rect: Rect2i,level: int) -> Dictionary:
	var result = {}
	for y in range(rect.position.y,rect.end.y):
		for x in range(rect.position.x,rect.end.x):
			for item in cells.get(Vector3i(x,y,level),EMPTY): result[item] = true
	return result

func update(item,add: bool,roof: bool):
	var rect: Rect2i = item.rect
	for y in range(rect.position.y,rect.end.y):
		for x in range(rect.position.x,rect.end.x):
			var cell = Vector3i(x,y,item.level)
			if add:
				if not cells.has(cell): cells[cell] = []
				# Stable precedence even after a temporary move or an undo. No two
				# pieces of the same kind can occupy the same cell.
				var bucket = cells[cell]
				var i = bucket.size()
				while i and bucket[i-1].kind > item.kind: i -= 1
				bucket.insert(i,item)
				if roof: roofs[cell] = item.turn%2
			else:
				cells[cell].erase(item)
				if cells[cell].is_empty(): cells.erase(cell)
				if roof: roofs.erase(cell)
