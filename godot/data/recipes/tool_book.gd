extends Resource

const Grade = preload('res://data/recipes/tool_grade.gd')
@export var entries: Array[Grade] = []
@export var kinds: Array[String] = []
@export var base_cost: Dictionary[String, int] = {}
@export var corded: Array[String] = []
@export var cord_cost: Dictionary[String, int] = {}
