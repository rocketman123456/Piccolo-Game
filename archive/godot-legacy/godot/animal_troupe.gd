extends Node3D

signal footfall(pos: Vector2, species: int, running: bool)

const Animals = preload('res://animals.gd')
# Start and end in ground coordinates, in recipe order. Keep clear of work sites.
const HILL = [
	[Vector2(-.55,-4.45),Vector2(1.35,-4.45)],
	[Vector2(-.48,3.7),Vector2(1.1,3.7)],
	[Vector2(-4.2,15),Vector2(-2.1,15)],
	[Vector2(-16,-3.4),Vector2(-16,-1.2)],
	[Vector2(4.95,-4.65),Vector2(5.95,-4.65)],
	[Vector2(16,1.5),Vector2(16,3.4)]
]
const STREET = [
	[Vector2(-4.65,.65),Vector2(-1.9,.65)],
	[Vector2(.6,.18),Vector2(3.85,.18)],
	[Vector2(11.4,2.5),Vector2(13.2,2.5)],
	[Vector2(-8.8,8),Vector2(-6.6,8)]
]
var routes: Array
var artists = []
var sprites = []
var shadows = []
var time = 0.0
# Individual clocks let a curious animal stop without jumping on resume.
var clocks = PackedFloat64Array()
var watching = PackedByteArray()

func setup(world,recipes: Array,street: bool):
	routes = STREET if street else HILL
	clocks.resize(routes.size())
	watching.resize(routes.size())
	for i in routes.size():
		var artist = Animals.new(recipes[i])
		clocks[i] = i*1.47
		artists.append(artist)
		var sprite = world.portrait(artist.frame(0,0,''),artist.pixel_size())
		var shadow = world.caster(sprite,world.sun_yaw)
		sprite.reparent(self,false)
		shadow.reparent(self,false)
		sprites.append(sprite)
		shadows.append(shadow)

func tick(delta: float,quarter: int,player = Vector2.INF,minute = 720,rain = false):
	time += delta
	for i in artists.size():
		var artist = artists[i]
		var start: Vector2 = routes[i][0]
		var end: Vector2 = routes[i][1]
		# Count whole strides so the paws settle at each end of the route.
		var walk = artist.interval('walk')*24
		var run = artist.interval('run')*16
		var rest = artist.interval('')*8
		# Foxes quicken at dusk; wet weather slows the whole troupe.
		var nocturnal = artist.species == 3
		var night = minute >= 1080 or minute < 360
		var pace = .35 if night != nocturnal else 1.0
		if rain: pace *= .55
		var previous = sprites[i].position
		var toward: Vector2 = player-Vector2(previous.x,previous.z)
		if previous.y > 0:
			watching[i] = int(toward.length_squared() < (1.96 if watching[i] else 1.0))
		var step = 0.0 if watching[i] else delta*pace
		clocks[i] += step
		var t = fposmod(clocks[i],walk+run+2*rest)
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
		if watching[i]:
			action = ''
			t = time
			if absf(toward.x) > absf(toward.y): direction = 1 if toward.x > 0 else 3
			else: direction = 0 if toward.y > 0 else 2
		var view = posmod(direction-quarter,4)
		var sprite = sprites[i]
		var shadow = shadows[i]
		# Keep the soles level with the asphalt even when breeds have different pixel sizes.
		var next = Vector3(pos.x,.055-sprite.pixel_size,pos.y)
		if sprite.position != next:
			sprite.position = next
			shadow.position = next
		var interval = artist.interval(action)
		# Feet touch down on frames 0 and 4; rabbits land once per hop, on 4.
		if action and step > 0:
			var rabbit = artist.species == 2
			var contact = t-4*interval if rabbit else t
			if contact >= 0 and fposmod(contact,interval*(8 if rabbit else 4)) < step:
				footfall.emit(pos,artist.species,action == 'run')
		var texture = artist.frame(2 if view%2 else view/2,int(t/interval)%8,action)
		if sprite.texture != texture:
			sprite.texture = texture
			sprite.material_override.set_shader_parameter('pigment',texture)
			shadow.mesh.material.set_shader_parameter('mask',texture)
		if sprite.flip_h != (view == 3):
			sprite.flip_h = view == 3
			shadow.mesh.material.set_shader_parameter('mirror',sprite.flip_h)
