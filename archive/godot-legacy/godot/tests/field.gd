extends 'res://scenery.gd'

const CAMP = Rect2(-20,-7,40,26)
const RAIL = Rect2(.82,5.25,8.36,.5)
const TRAILS = [Rect2(-10.9,-5.6,1.2,13.5),Rect2(-9.7,6.7,8.75,1.2),
	Rect2(.95,6.7,8.55,1.2),Rect2(9.5,4,1.2,3.9),Rect2(8.5,4,1,1.05),
	Rect2(7,-3.6,2.6,1.2),Rect2(8.7,-2.4,.9,5.6),
	Rect2(-16.7,-5,1.4,20.7),Rect2(15.3,-5,1.4,20.7),
	Rect2(-15.3,6.7,4.4,1.2),Rect2(10.7,6.7,4.6,1.2),
	Rect2(-15.3,-.6,4.4,1.2),Rect2(9.6,-.6,5.7,1.2),
	Rect2(-.95,9.5,1.9,4.8),Rect2(-15.3,14.3,30.6,1.4)]
const PAVING = Rect2(-.78,-7.2125,1.56,14*.46+.425)

func surface(p: Vector2) -> String:
	if PAVING.has_point(p): return 'stone'
	for strip in TRAILS:
		if strip.has_point(p): return 'dirt'
	return 'grass'

func mount(town):
	prepare_trees()
	box(0,-.16,6,40,.29,26,'87a464')
	for strip in TRAILS:
		var c = strip.get_center()
		path(c.x,c.y,strip.size.x,strip.size.y)
	tree(-21,0,5.0,false)
	lantern(1.3,-5.75)
	finish()
	town.farm.tick(0,town.player)
	town.cabin.update_view(town.player)
	town.house_layer = town.redraw(town.cabin,null)
	town.field_layer = town.redraw(town.farm,null)
	town.supply_layer = town.redraw(town.supplies,null)
	town.life_layer = town.redraw(town.life,null)
	town.shrine_layer = town.redraw(town.shrine,null)
