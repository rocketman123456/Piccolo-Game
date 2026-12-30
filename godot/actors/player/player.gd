extends Sprite3D

const Pixels = preload('res://pixels.gd')
var shadow: MeshInstance3D

var _silhouette: ShaderMaterial

func show_silhouette(enabled: bool):
	var pass_material = _silhouette if enabled else null
	if material_override.next_pass != pass_material: material_override.next_pass = pass_material

func mount(world,frame: Texture2D,street_player := false):
	world.add_child(self)
	pixel_size = Pixels.PIXEL_SIZE
	texture = frame
	offset.y = frame.get_height()*.5
	material_override.set_shader_parameter('pigment',frame)
	shadow = world.caster(self,world.sun_yaw)
	if street_player:
		_silhouette = ShaderMaterial.new()
		_silhouette.shader = preload('res://actors/player/occluded.gdshader')
		_silhouette.render_priority = 1
		_silhouette.set_shader_parameter('pigment',frame)

func pose(frame: Texture2D):
	if texture == frame: return
	texture = frame
	material_override.set_shader_parameter('pigment',frame)
	shadow.mesh.material.set_shader_parameter('mask',frame)
	if _silhouette: _silhouette.set_shader_parameter('pigment',frame)

func orient(direction: Vector2) -> int:
	var side := absf(direction.x) > absf(direction.y)
	var mirror := side and direction.x < 0
	if mirror != flip_h:
		flip_h = mirror
		shadow.mesh.material.set_shader_parameter('mirror',mirror)
	return 2 if side else int(direction.y < 0)
