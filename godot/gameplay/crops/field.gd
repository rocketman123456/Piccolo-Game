extends RefCounted

const Growth = preload('res://gameplay/crops/growth.gd')
const Catalog = preload('res://data/inventory/index.gd')
const Species = preload('res://data/crops/field_crop.gd')

enum Change { NONE, GREW, RECLAIMED }

class Crop:
	var seed: int
	var planted: int
	var progress := 0
	var cycle: int
	var picks: int
	var stress := 0
	var vigor := 0
	var quality := 0
	var neighbor := -1
	var ripe: bool:
		get: return progress >= cycle
	var species: Species:
		get: return Catalog.field_crops[seed]

	func _init(id: int,day: int):
		seed = id
		planted = day
		cycle = species.days
		picks = species.picks

	func snapshot() -> Dictionary:
		return {seed=seed,planted=planted,progress=progress,cycle=cycle,picks=picks,stress=stress,vigor=vigor,quality=quality,neighbor=neighbor}

	func amount(index: int) -> int:
		var interval := species.bonus_interval
		return 2 if interval > 0 and (planted+index)%interval == 0 else 1

class Soil:
	var tilled := false
	var watered := -1
	var fertility := 50
	var fertilized := false
	var idle := 0
	var crop: Crop
	var vine := -1

	func snapshot() -> Dictionary:
		return {tilled=tilled,watered=watered,fertility=fertility,fertilized=fertilized,idle=idle,vine=vine,crop=crop.snapshot() if crop else null}

	func restore(data: Dictionary):
		tilled = data.tilled
		watered = data.watered
		fertility = data.fertility
		fertilized = data.fertilized
		idle = data.idle
		vine = data.vine
		if data.crop:
			var c = data.crop
			crop = Crop.new(c.seed,c.planted)
			crop.progress = c.progress
			crop.cycle = c.cycle
			crop.picks = c.picks
			crop.stress = c.stress
			crop.vigor = c.vigor
			crop.quality = c.quality
			crop.neighbor = c.neighbor

	func sow(seed: int, day: int, vigor: int):
		crop = Crop.new(seed,day)
		crop.vigor = vigor
		idle = 0

	func fertilize():
		fertilized = true
		fertility = mini(100,fertility+35)
		idle = 0

	func settle(index: int, day: int, season: String, greenhouse: bool, hive: bool, scarecrow: bool) -> Change:
		if not tilled:
			if fertility < 60: fertility += 1
			return Change.NONE
		if vine >= 0: return Change.NONE
		if not crop:
			idle += 1
			if idle < 7: return Change.NONE
			tilled = false
			fertilized = false
			return Change.RECLAIMED
		if crop.ripe or not crop.species.suitable(season,greenhouse): return Change.NONE
		if watered != day:
			crop.stress = mini(3,crop.stress+1)
			return Change.NONE
		crop.progress = Growth.advance(crop.progress,crop.cycle)
		if crop.ripe:
			var bonus := int(hive and crop.species.picks > 1)
			var pecked := int(not scarecrow and (index+day)%7 == 0)
			var score := int(fertility >= 65)+int(fertilized)+crop.vigor+bonus-pecked-crop.stress/2
			crop.quality = Growth.quality(score,1,2)
		return Change.GREW

	# Only settle a pick after the inventory accepts its entire yield.
	func harvest() -> bool:
		fertility = maxi(0,fertility-12)
		fertilized = false
		crop.picks -= 1
		if not crop.picks: return true
		crop.progress = 0
		crop.cycle = crop.species.repeat
		crop.stress = 0
		crop.quality = 0
		return false
