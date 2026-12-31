extends RefCounted

static var sizes := []
static var prices := []

static func _static_init():
	var book = preload('res://data/buildings/town_house.tres')
	sizes.resize(book.entries.size())
	prices.resize(book.entries.size())
	for piece in book.entries:
		assert(sizes[piece.kind] == null)
		sizes[piece.kind] = piece.size
		prices[piece.kind] = piece.cost
