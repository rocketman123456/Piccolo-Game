extends Resource

@export var id: String
@export var seasons: String
@export_enum('昼','夜','全天') var activity := '昼'
@export_enum('田野','水边','树木','花','蜂箱') var habitat := '田野'
@export var spirit_only: bool
@export var dry_only: bool
@export var protects_crops: bool
@export var pollinator: bool
@export var fertilizes: bool
@export var edible: bool
@export var speed := 1.65
@export var radius := 1.5
