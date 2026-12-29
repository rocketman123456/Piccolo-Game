extends Resource

@export var title: String
## Dresser choices in Looks.FIELDS order.
@export var appearance: PackedInt32Array
@export var route: PackedVector2Array
@export_range(0.1,3.0,0.01) var pace := 1.0
## A non-negative shop id places this resident at the counter instead of walking.
@export var shop_id := -1
## Offset from the center of the staffed shop, relative to its front door.
@export var counter: Vector2
## Morning, school dismissal, supper shopping, lights on.
@export var weekend: PackedStringArray
@export var school_days: PackedStringArray
