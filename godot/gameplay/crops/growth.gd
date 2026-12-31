extends RefCounted

static func advance(progress: int, cycle: int, accelerated := false) -> int:
	return mini(cycle,progress+1+int(accelerated))

static func quality(score: int, good: int, top: int) -> int:
	return int(score >= good)+int(score >= top)
