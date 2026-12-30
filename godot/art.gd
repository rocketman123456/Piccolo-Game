extends Node3D

# Static details share a single instanced cube surface per editable layer.
var transforms: Array[Transform3D] = []
var colors: Array[Color] = []
var canopy: Array[Transform3D] = []
var tones: Array[Color] = []
var cube: BoxMesh
var sight: ShaderMaterial
static var halo: Texture2D
var halos: Array[Sprite3D] = []
var lamps: Array[OmniLight3D] = []

# Forward+ passes floating-point instance colors. Reserve negative alpha for
# surface finishes; ordinary RGBA palettes keep their backlight strength.
static func pigment(color: String) -> Color:
	if color.begins_with('@'): return Color(Color(color.substr(1)),-1.0)
	if color.begins_with('~'): return Color(Color(color.substr(1)),-2.0)
	if color.begins_with('='): return Color(Color(color.substr(1)),-3.0)
	return Color(color)

func box(x: float, y: float, z: float, w: float, h: float, d: float, color: String):
	transforms.append(Transform3D(Basis.from_scale(Vector3(w,h,d)), Vector3(x,y,z)))
	colors.append(pigment(color))

func _surface() -> ShaderMaterial:
	if not sight:
		sight = ShaderMaterial.new()
		sight.shader = preload('res://sightline.gdshader')
	return sight

func _batch(mesh: PrimitiveMesh, count: int) -> MultiMesh:
	var batch = MultiMesh.new()
	batch.transform_format = MultiMesh.TRANSFORM_3D
	batch.use_colors = true
	batch.mesh = mesh
	batch.instance_count = count
	var instance = MultiMeshInstance3D.new()
	instance.multimesh = batch
	if mesh.material is StandardMaterial3D or mesh is TextMesh or mesh is QuadMesh:
		instance.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(instance)
	return batch

func finish():
	if transforms.is_empty(): return
	if not cube:
		cube = BoxMesh.new()
		cube.material = _surface()
	var batch = _batch(cube,transforms.size())
	var volume := cube.material is StandardMaterial3D
	for i in transforms.size():
		batch.set_instance_transform(i, transforms[i])
		var color := colors[i]
		if volume and color.a < 0: color.a = 1
		batch.set_instance_color(i, color)
	transforms.clear()
	colors.clear()

func begin_volume():
	finish()
	cube = BoxMesh.new()
	var mat = StandardMaterial3D.new()
	mat.vertex_color_use_as_albedo = true
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.albedo_color.a = .36
	cube.material = mat

func sprite(texture: Texture2D, pos: Vector3, scale_px: float) -> Sprite3D:
	var s = Sprite3D.new()
	s.texture = texture
	s.position = pos
	s.pixel_size = scale_px
	s.texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST
	s.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	s.alpha_cut = SpriteBase3D.ALPHA_CUT_DISCARD
	s.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(s)
	return s

func portrait(texture: Texture2D,scale_px: float) -> Sprite3D:
	var actor = sprite(texture,Vector3.ZERO,scale_px)
	var material = ShaderMaterial.new()
	material.shader = preload('res://portrait.gdshader')
	material.set_shader_parameter('pigment',texture)
	actor.material_override = material
	actor.billboard = BaseMaterial3D.BILLBOARD_DISABLED
	actor.offset.y = texture.get_height()*.5
	return actor

# Only the visible sprite turns towards the camera. The cutout faces the sun.
func caster(source: Sprite3D, yaw: float) -> MeshInstance3D:
	var shadow = MeshInstance3D.new()
	var plane = QuadMesh.new()
	plane.size = source.texture.get_size()*source.pixel_size
	plane.center_offset.y = plane.size.y*.5
	var mat = ShaderMaterial.new()
	mat.shader = preload('res://silhouette.gdshader')
	mat.set_shader_parameter('mask',source.texture)
	mat.set_shader_parameter('mirror',source.flip_h)
	plane.material = mat
	shadow.mesh = plane
	shadow.rotation.y = yaw
	shadow.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_SHADOWS_ONLY
	add_child(shadow)
	return shadow

func glow(x: float, y: float, z: float, color: String, radius: float):
	if not halo:
		var img = Image.create(64,64,false,Image.FORMAT_RGBA8)
		for i in 64:
			for j in 64:
				var a = maxf(0,1.0-Vector2(i-31.5,j-31.5).length()/32)
				img.set_pixel(i,j,Color(1,1,1,a*a*.36+pow(a,8)*.52))
		halo = ImageTexture.create_from_image(img)
	var s = sprite(halo, Vector3(x,y,z),radius/32)
	s.texture_filter = BaseMaterial3D.TEXTURE_FILTER_LINEAR
	s.alpha_cut = SpriteBase3D.ALPHA_CUT_DISABLED
	s.modulate = Color(color)
	halos.append(s)
	var light = OmniLight3D.new()
	light.position = s.position
	light.light_color = Color(color)
	light.light_specular = .67
	light.light_volumetric_fog_energy = 1.45
	light.omni_attenuation = 1.32
	light.omni_range = radius*1.8
	light.light_energy = 1.8
	add_child(light)
	lamps.append(light)

func sign_text(text: String, pos: Vector3, size: float, yaw := 0.0):
	# Flat lettering uses the board's material, including its per-pixel sightline cutout.
	var sign = TextMesh.new()
	sign.text = text
	sign.font = preload('res://paper.gd').lettering()
	sign.font_size = 40
	sign.pixel_size = size/40
	sign.depth = 0.0
	sign.material = _surface()
	var batch = _batch(sign,1)
	batch.set_instance_transform(0,Transform3D(Basis(Vector3.UP,yaw),pos))
	batch.set_instance_color(0,Color('fff1bb'))
