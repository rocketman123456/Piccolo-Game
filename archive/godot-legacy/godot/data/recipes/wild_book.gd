extends Resource

const Recipe = preload('res://data/recipes/wild_recipe.gd')
@export var entries: Array[Recipe] = []

func rows() -> Array:
	var result := []
	for r in entries:
		result.append([r.product,r.amount,r.ingredients,r.station,r.minutes])
	return result
