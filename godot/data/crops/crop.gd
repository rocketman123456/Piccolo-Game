extends Resource

@export_range(1,365) var days: int = 1
@export var seasons: String
@export_range(0,365) var repeat: int
@export var color: String
@export var trellis: bool

func suitable(season: String, sheltered := false) -> bool:
	return sheltered or season in seasons
