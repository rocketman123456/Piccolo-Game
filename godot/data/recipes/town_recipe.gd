extends Resource

@export var ingredients: Dictionary[int, int] = {}
@export var product: int
@export_range(1,999) var amount: int = 1
@export_range(0,3) var level: int
@export_enum('普通','优质','特级') var quality: int
@export_range(0,365) var days: int
