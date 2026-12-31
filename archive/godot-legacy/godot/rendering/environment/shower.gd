extends MultiMeshInstance3D

# One draw for the entire rain volume; only the wrapping origin follows the camera.
func _init():
	var quad = QuadMesh.new()
	var material = ShaderMaterial.new()
	material.shader = preload('res://rendering/environment/shower.gdshader')
	quad.material = material
	var drops = MultiMesh.new()
	drops.transform_format = MultiMesh.TRANSFORM_3D
	drops.mesh = quad
	drops.instance_count = 4600
	for i in drops.instance_count: drops.set_instance_transform(i,Transform3D.IDENTITY)
	drops.custom_aabb = AABB(Vector3(-15,-7,-15),Vector3(30,16,30))
	multimesh = drops
	cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF

func configure(amount: float,frost: float):
	multimesh.visible_instance_count = roundi(2400*amount if amount > 0 else 3300*frost)
	multimesh.mesh.material.set_shader_parameter('rate',amount)
