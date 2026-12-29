extends Resource

## Resident id also used by the notebook and existing saves.
@export var resident: String
## Four stop indices per day, in street clock order.
@export var saturday: PackedInt32Array
@export var sunday: PackedInt32Array
@export var school_days: PackedInt32Array
@export var rendezvous := -1

func location(day: int, slot: int) -> int:
	match day%7:
		0: return saturday[slot]
		1: return sunday[slot]
		_: return school_days[slot]
