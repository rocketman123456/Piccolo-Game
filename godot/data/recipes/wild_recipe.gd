extends Resource

@export var product: String
@export_range(1,999) var amount: int = 1
@export var ingredients: Dictionary[String, int] = {}
@export var station: String
@export_range(0,1440) var minutes: int
@export var byproducts: Dictionary[String, int] = {}
