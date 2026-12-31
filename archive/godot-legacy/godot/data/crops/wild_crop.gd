extends 'res://data/crops/crop.gd'

@export var id: String
@export_enum('谷','稻','根','叶','果','豆','架','纤','水','灵') var habit: String
@export var spirit_only: bool
@export var transplant: String
@export var bundle: String

func seed_id() -> String:
	return transplant if transplant else id+'种子'

func aquatic() -> bool:
	return habit == '水' or habit == '稻'
