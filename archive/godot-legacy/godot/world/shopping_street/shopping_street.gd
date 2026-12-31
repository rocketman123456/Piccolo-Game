extends 'res://scenery.gd'

func mount(town):
	setup()
	shops.restore(town.player,town.street_floor)
	town.story.neighbors.setup(self)
