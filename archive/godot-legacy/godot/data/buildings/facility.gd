extends Resource

## id is the inventory, recipe and save key, not the editor's resource_name.
@export var id: String
@export_enum('地板','楼梯','门窗','墙柱','屋顶','庭院','设施','家具') var category: String = '家具'
@export_enum('floor','site','roof') var layer: String = 'site'
@export_enum('solid','open','thin','small','fence') var shape: String = 'solid'
@export var action: String
@export var room: String
@export var indoor_floor: bool
@export var support: bool
@export var wall: bool
@export var ground_only: bool
@export var livestock: bool
@export var home: bool
@export var fixed: bool
@export_range(0,4) var bench: int
@export var heat: bool
@export var hydraulic: bool
@export var cooking: bool

func slot() -> int:
	return 0 if layer=='floor' else (2 if layer=='roof' else 1)
