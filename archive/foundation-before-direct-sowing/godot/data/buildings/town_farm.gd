extends Resource

const Entry = preload('res://data/buildings/farm_plan.gd')
@export var entries: Array[Entry] = []
@export_range(1,99) var barrel_capacity := 3
@export_range(1,99) var hive_capacity := 5
@export_range(1,99) var nectar_days := 3
@export_range(1,99) var compost_scraps := 2
@export_range(1,99) var fertilizer_yield := 2
@export_range(1,99) var seed_yield := 2
