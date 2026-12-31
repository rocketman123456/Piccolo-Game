extends Resource

## The product's stable inventory ID identifies its stall in town saves.
@export var product: int
@export var title: String
@export_range(1,99999) var price: int
@export_range(1,99) var ration: int
@export var z: float
@export_enum('chicken','cow') var animal: String
