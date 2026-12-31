extends Resource

const Entry = preload('res://data/animals/stall.gd')
@export var entries: Array[Entry] = []
@export_range(1,99) var feed_price := 8
@export_range(1,99) var feed_bundle := 10
