extends Resource

@export var seed: int
@export var fruit: int
@export_range(1,99999) var seed_price: int
@export_range(1,365) var days: int = 1
@export var seasons: String
@export_range(0,365) var repeat: int
@export_range(1,99) var picks: int = 1
@export var color: String
@export var trellis: bool
@export var sprawling: bool
