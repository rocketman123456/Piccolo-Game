extends Resource

@export var id: String
@export var seasons: String
@export_range(1,365) var days: int = 1
@export_enum('谷','稻','根','叶','果','豆','架','纤','水','灵') var habit: String
@export var color: String
@export var spirit_only: bool
