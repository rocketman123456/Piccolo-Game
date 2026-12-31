extends Resource

@export var id: String
@export var product: String
@export var seasons: String
@export var seed: String
@export var orchard: bool
@export var evergreen: bool
@export var bloom: String

func produce(season: String) -> String:
	return product if season in seasons else '树枝'
