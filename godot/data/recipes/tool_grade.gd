extends Resource

@export var prefix: String
@export var material: String
@export_range(1,99) var amount: int = 1
@export var station: String
@export_range(0,1440) var minutes: int
@export var extra: Dictionary[String, int] = {}
@export var handcraft: Array[String] = []
