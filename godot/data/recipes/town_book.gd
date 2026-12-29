extends Resource

const Recipe = preload('res://data/recipes/town_recipe.gd')
@export var entries: Array[Recipe] = []

func workshop() -> Array:
	var result := []
	for r in entries: result.append([r.level,r.ingredients,r.product,r.amount])
	return result

func meals() -> Array:
	var result := []
	for r in entries: result.append([r.ingredients,{r.product:r.amount}])
	return result

func fermentation() -> Array:
	var result := []
	for r in entries: result.append([r.ingredients,r.product,r.amount,r.quality,r.days])
	return result
