extends Resource

@export var id: String
@export var spirit_name: String
@export var food: PackedStringArray
@export var shelter: String
@export var grazer: bool
@export var eats_insects: bool
@export var guard_radius: int
@export var pet: bool
@export var birds_only: bool
@export var mount: bool
@export var livestock: bool
@export var lays_eggs: bool
@export_range(1,30) var gestation := 4

@export_group('Harvest')
@export var product: String
@export var tool: String
@export_range(1,30) var interval := 1
@export var nest_bonus: bool
@export var manure: int
@export var byproduct: String
@export_range(1,30) var byproduct_interval := 1
@export_enum('always','warm','spirit','following') var condition := 'always'
@export var alternate: String

@export_group('Habits')
@export var nocturnal: bool
@export var hibernates: bool
@export var flies: bool
@export var swims: bool
@export var pond_spawn: bool
@export var climbs: bool
@export var woodland: bool
@export var caches_seeds: bool
@export var flock: bool
@export var raider: bool
@export var autumn_range := 4
@export var predator: bool
@export var prey: bool
@export var wary: bool
@export var threat: bool
