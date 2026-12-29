extends RefCounted

# Registration order is also the recipe book and product-source order.
const BOOKS = {
	'build': preload('res://data/recipes/wild_build.tres'),
	'water': preload('res://data/recipes/wild_water.tres'),
	'mines': preload('res://data/recipes/wild_mines.tres'),
	'flora': preload('res://data/recipes/wild_flora.tres'),
	'beasts': preload('res://data/recipes/wild_beasts.tres'),
	'forge': preload('res://data/recipes/wild_forge.tres'),
}
static var sections := {}
static var bonus := {}

static func _static_init():
	for key in BOOKS:
		var book = BOOKS[key]
		sections[key] = book.rows()
		for r in book.entries:
			if r.byproducts: bonus[r.station+r.product] = r.byproducts
