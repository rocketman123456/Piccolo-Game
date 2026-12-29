extends Resource

const Stop = preload('res://data/story/street_stop.gd')
const Schedule = preload('res://data/story/schedule.gd')
@export var stops: Array[Stop] = []
## Order matches portrait and friendship slots.
@export var schedules: Array[Schedule] = []
