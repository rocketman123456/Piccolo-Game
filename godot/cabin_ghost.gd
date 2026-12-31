extends 'res://art.gd'

# Stable overlay and translucent volume batches. Only grow GPU storage when a
# larger gesture needs it; smaller previews hide the unused tail.
var batches = []
var local_grid: MeshInstance3D
var volume = false

func _init():
	for transparent in [false,true]:
		var mat = StandardMaterial3D.new()
		mat.vertex_color_use_as_albedo = true
		mat.vertex_color_is_srgb = true
		mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		# Window bars are recessed inside the supporting wall until placement
		# cuts the opening. Keep the whole draft visible through existing solids.
		mat.no_depth_test = true
		mat.render_priority = 0 if transparent else 1
		if transparent: mat.albedo_color.a = .48
		var mesh = BoxMesh.new()
		mesh.material = mat
		var batch = MultiMesh.new()
		batch.transform_format = MultiMesh.TRANSFORM_3D
		batch.use_colors = true
		batch.mesh = mesh
		var instance = MultiMeshInstance3D.new()
		instance.multimesh = batch
		instance.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(instance)
		batches.append(batch)

func reset():
	volume = false
	for batch in batches: batch.visible_instance_count = 0

func begin_volume():
	finish()
	volume = true

func finish():
	var batch: MultiMesh = batches[int(volume)]
	if batch.instance_count < transforms.size(): batch.instance_count = maxi(transforms.size(),batch.instance_count*2)
	for i in transforms.size():
		batch.set_instance_transform(i,transforms[i])
		var color := colors[i]
		if color.a < 0: color.a = 1
		batch.set_instance_color(i,color)
	batch.visible_instance_count = transforms.size()
	transforms.clear()
	colors.clear()
