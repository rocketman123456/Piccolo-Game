extends 'res://scenery.gd'

var mirrored: bool
var seals: Array

func can_reuse(precinct) -> bool:
	return mirrored == precinct.other and seals == precinct.seals

func mount(town):
	var precinct = town.precinct
	mirrored = precinct.other
	seals = precinct.seals.duplicate()
	town.sacred_art.managed = town.wild != null
	town.sacred_art.draw(self,precinct)
	if town.wild:
		town.mountain.levels = town.wild.water.data.levels.duplicate()
		town.wild.mount()
		town.mountain_house = town.wild.build.lot(town.wild)
		town.mountain_house.update_view(town.player)
		town.mountain_house_layer = town.redraw(town.mountain_house,null)
	place(town)
	town.house_layer = town.redraw(town.cabin,null)
	town.shrine_layer = null
	town.mountain.setup(self,precinct)

func place(town):
	var precinct = town.precinct
	town.sacred_art.restore_floor(town.player,precinct.lodging_floor)
	if not town.passable(town.player,town.player,town.cabin):
		town.player = precinct.closest_site()
		if not town.passable(town.player,town.player,town.cabin): town.player = precinct.SPAWN
		precinct.pos = town.player
		town.sacred_art.update(self,precinct)
	if town.sacred_art.update_view(town.player): town.climate.invalidate()
	var changed = town.cabin.update_view(town.player)
	precinct.inside = town.cabin.inside
	if changed and is_instance_valid(town.house_layer): town.refresh_house()
