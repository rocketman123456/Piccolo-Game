extends Sprite3D

const Pixels = preload('res://pixels.gd')
var shadow: MeshInstance3D

func mount(world,frame: Texture2D):
	world.add_child(self)
	pixel_size = Pixels.PIXEL_SIZE
	texture = frame
	offset.y = frame.get_height()*.5
	material_override.set_shader_parameter('pigment',frame)
	shadow = world.caster(self,world.sun_yaw)

func pose(frame: Texture2D):
	if texture == frame: return
	texture = frame
	material_override.set_shader_parameter('pigment',frame)
	shadow.mesh.material.set_shader_parameter('mask',frame)

func orient(direction: Vector2) -> int:
	var side := absf(direction.x) > absf(direction.y)
	var mirror := side and direction.x < 0
	if mirror != flip_h:
		flip_h = mirror
		shadow.mesh.material.set_shader_parameter('mirror',mirror)
	return 2 if side else int(direction.y < 0)
