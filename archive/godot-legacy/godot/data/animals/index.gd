extends RefCounted

static var species := {}
static var wild := []
static var food := {}
static var homes := {}
static var produce := {}
static var insects := {}
static var seasons := {}

static func _static_init():
	var catalog = preload('res://data/animals/mountain.tres')
	for entry in catalog.herd:
		assert(entry.id not in species and not entry.food.is_empty())
		species[entry.id] = entry
		food[entry.id] = Array(entry.food)
		if entry.shelter: homes[entry.id] = entry.shelter
		else: wild.append(entry.id)
		if entry.product: produce[entry.id] = entry.product
	for entry in catalog.insects:
		assert(entry.id not in insects and not entry.seasons.is_empty())
		insects[entry.id] = entry
		seasons[entry.id] = entry.seasons
