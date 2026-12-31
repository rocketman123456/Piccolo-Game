extends Resource

const TreeSpecies = preload('res://data/crops/tree.gd')
@export var entries: Array[TreeSpecies] = []
@export var undergrowth: Array[String] = []
@export var blooms: Dictionary[String, String] = {}
