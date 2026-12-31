extends Resource

const Species = preload('res://data/animals/species.gd')
const Insect = preload('res://data/animals/insect.gd')
@export var herd: Array[Species] = []
@export var insects: Array[Insect] = []
