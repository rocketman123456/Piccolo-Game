extends RefCounted

const Bag = preload('res://bag.gd')
const POINTS = [Vector2(2,4.4),Vector2(4,4.4),Vector2(6,4.4)]
var cooldown = [0.0,0.0,0.0]

func nearby(p: Vector2) -> int:
	for i in 3:
		if cooldown[i] <= 0 and p.distance_squared_to(POINTS[i]) < .88: return i
	return -1

func tick(delta: float) -> bool:
	var changed = false
	for i in 3:
		if cooldown[i] > 0:
			cooldown[i] -= delta
			if cooldown[i] <= 0: changed = true
	return changed

func collect(bag, i: int) -> String:
	var before = bag.stock
	var result = bag.gather(i)
	if bag.stock != before: cooldown[i] = 35.0
	return result

func draw(art):
	for i in 3:
		var x = POINTS[i].x
		var z = POINTS[i].y
		art.box(x,.045,z,.86,.07,.64,'78523e')
		for j in 4: art.box(x-.30+j*.2,.09,z,.19,.04,.62,'c28a55')
		if cooldown[i] > 0: continue
		match i:
			0:
				for j in 3:
					var y = .19+.15*j
					art.box(x,y,z,.71,.14,.40,'925637')
					for side in [-1,1]:
						art.box(x+.36*side,y,z,.02,.11,.37,'f2bd70')
						art.box(x+.21*side,y,z,.055,.155,.415,'5b3936')
			1:
				for j in 6:
					art.box(x-.22+(j%3)*.22,.2+.17*(j/3),z,.21,.18,.46,'87949c' if j%2 else 'afb8b1')
			2:
				for j in 5:
					var px = x-.28+j*.14
					art.box(px,.32,z,.08,.42,.45,'73bbbd')
					art.box(px,.54,z,.075,.025,.46,'dafff1')
				for side in [-1,1]: art.box(x,.22,z+side*.245,.8,.21,.05,'955536')
