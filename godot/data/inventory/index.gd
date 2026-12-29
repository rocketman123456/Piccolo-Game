extends RefCounted

# Build all menu and save lookups once. Only the field catalog defines seed/fruit pairs.
static var items := []
static var names := []
static var tools := []
static var prices := {}
static var species := {}
static var field_crops := {}
static var seeds := []
static var fruits := []
static var seed_prices := []

static func _static_init():
	var catalog = preload('res://data/inventory/items.tres')
	items.resize(catalog.entries.size())
	names.resize(items.size())
	for item in catalog.entries:
		assert(item.id >= 0 and item.id < items.size() and items[item.id] == null)
		items[item.id] = item
		names[item.id] = item.label
	for item in items:
		if item.category == 1: tools.append(item.id)
		if item.sale_price: prices[item.id] = item.sale_price
	for crop in preload('res://data/crops/fields.tres').entries:
		assert(not species.has(crop.seed) and not fruits.has(crop.fruit))
		assert(items[crop.seed].category == 2 and items[crop.fruit].category == 4)
		species[crop.seed] = {fruit=crop.fruit,days=crop.days,seasons=crop.seasons,repeat=crop.repeat,picks=crop.picks,color=crop.color}
		field_crops[crop.seed] = crop
		seeds.append(crop.seed)
		fruits.append(crop.fruit)
		seed_prices.append(crop.seed_price)
