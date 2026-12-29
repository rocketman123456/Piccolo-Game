extends Resource

const Consumable = preload('res://data/inventory/consumable.gd')
@export var entries: Array[Consumable] = []
@export var effects: Dictionary[String, String] = {}
@export var fuels: Dictionary[String, int] = {}
