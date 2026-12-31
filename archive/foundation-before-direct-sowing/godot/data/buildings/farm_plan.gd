extends Resource

@export var id: String
@export var label: String
@export var cost: Vector3i
@export var description: String
@export var anchor: Vector2
@export_range(1,365) var day := 1
@export var requires: String
