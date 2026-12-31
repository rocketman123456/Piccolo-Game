extends 'res://data/crops/crop.gd'

@export var seed: int
@export var fruit: int
@export_range(1,99999) var seed_price: int
@export_range(1,99) var picks: int = 1
@export_range(0,365) var bonus_interval: int
@export var sprawling: bool
