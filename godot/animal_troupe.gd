extends Node3D

signal footfall(pos: Vector2, species: int, running: bool)

const Animals = preload('res://animals.gd')
# Start and end in ground coordinates, in recipe order. Keep clear of work sites.
const HILL = [
	[Vector2(-.55,-4.45),Vector2(1.35,-4.45)],
	[Vector2(-.48,3.7),Vector2(1.1,3.7)],
	[Vector2(.38,-3.25),Vector2(.38,-1.25)],
	[Vector2(2.25,-4.85),Vector2(4.1,-4.85)],
	[Vector2(4.95,-4.65),Vector2(5.95,-4.65)],
	[Vector2(7.4,-4.75),Vector2(7.4,-3.05)]
]
const STREET = [
	[Vector2(-4.65,.65),Vector2(-1.9,.65)],
	[Vector2(.6,.18),Vector2(3.85,.18)]
]
var routes: Array
var artists = []
var sprites = []
var shadows = []
var time = 0.0

func setup(world,recipes: Array,street: bool):
	routes = STREET if street else HILL
	for i in routes.size():
		var artist = Animals.new(recipes[i])
		artists.append(artist)
		var sprite = world.portrait(artist.frame(0,0,''),artist.pixel_size())
		var shadow = world.caster(sprite,world.sun_yaw)
		sprite.reparent(self,false)
		shadow.reparent(self,false)
		sprites.append(sprite)
		shadows.append(shadow)

func tick(delta: float,quarter: int):
	time += delta
	for i in artists.size():
		var artist = artists[i]
		var start: Vector2 = routes[i][0]
		var end: Vector2 = routes[i][1]
		# Count whole strides so the paws settle at each end of the route.
		var walk = artist.interval('walk')*24
		var run = artist.interval('run')*16
		var rest = artist.interval('')*8
		var t = fposmod(time+i*1.47,walk+run+2*rest)
		var direction = 1 if end.x > start.x else 0
		var action = ''
		var fraction = 0.0
		if t < walk:
			action = 'walk'
			fraction = t/walk
		elif t < walk+rest:
			t -= walk
			fraction = 1.0
		elif t < walk+rest+run:
			t -= walk+rest
			direction += 2
			action = 'run'
			fraction = 1.0-t/run
		else:
			t -= walk+rest+run
			direction = 0
		var pos = start.lerp(end,fraction)
		var view = posmod(direction-quarter,4)
		var sprite = sprites[i]
		var shadow = shadows[i]
		var next = Vector3(pos.x,.055,pos.y)
		if sprite.position != next:
			sprite.position = next
			shadow.position = next
		var interval = artist.interval(action)
		# Feet touch down on frames 0 and 4; rabbits land once per hop, on 4.
		if action and delta > 0:
			var rabbit = artist.species == 2
			var contact = t-4*interval if rabbit else t
			if contact >= 0 and fposmod(contact,interval*(8 if rabbit else 4)) < delta:
				footfall.emit(pos,artist.species,action == 'run')
		var texture = artist.frame(2 if view%2 else view/2,int(t/interval)%8,action)
		if sprite.texture != texture:
			sprite.texture = texture
			sprite.material_override.set_shader_parameter('pigment',texture)
			shadow.mesh.material.set_shader_parameter('mask',texture)
		if sprite.flip_h != (view == 3):
			sprite.flip_h = view == 3
			shadow.mesh.material.set_shader_parameter('mirror',sprite.flip_h)
