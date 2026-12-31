extends RefCounted

const Paint = preload('res://wild_beast_art.gd')
var actors := {}
var brushes := {}
var shadow: Texture2D
var clock := 0.0

func reset():
	for s in actors.values():
		if is_instance_valid(s): s.queue_free()
	actors.clear()
	clock = 0.0

func hide(id: int):
	if actors.has(id):
		actors[id].queue_free()
		actors.erase(id)

func _make(w,a,bug: bool) -> Sprite3D:
	var s = Sprite3D.new()
	s.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	s.texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST
	s.alpha_cut = SpriteBase3D.ALPHA_CUT_DISCARD
	s.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	s.offset.y = 23
	w.layer.add_child(s)
	actors[a.id] = s
	if not bug:
		s.billboard = BaseMaterial3D.BILLBOARD_DISABLED
		var material = ShaderMaterial.new()
		material.shader = preload('res://portrait.gdshader')
		s.material_override = material
		if not shadow:
			var im = Image.create(24,16,false,Image.FORMAT_RGBA8)
			for i in 24:
				for j in 16:
					var d = Vector2((i-11.5)/12,(j-7.5)/8).length_squared()
					if d < 1: im.set_pixel(i,j,Color(.10,.07,.15,.56*(1-d)))
			shadow = ImageTexture.create_from_image(im)
		var shade = Sprite3D.new()
		shade.rotation.x = -PI/2
		shade.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		shade.texture = shadow
		s.add_child(shade)
	elif a.kind in ['萤火虫','灵火']:
		# The luminous abdomen and its translucent halo share the animated frame.
		var luminous = StandardMaterial3D.new()
		luminous.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
		luminous.texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST
		luminous.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		luminous.albedo_color = Color(.35,.35,.35)
		luminous.roughness = .85
		luminous.metallic_specular = .1
		luminous.emission_enabled = true
		s.material_override = luminous
		var glow = OmniLight3D.new()
		glow.omni_range = 1.25
		glow.light_color = Color(Paint.BUG[a.kind])
		glow.light_energy = .65
		s.add_child(glow)
	else:
		var shell = ShaderMaterial.new()
		shell.shader = preload('res://field_sprite.gdshader')
		shell.set_shader_parameter('roughness',.48)
		shell.set_shader_parameter('fill',.28)
		s.material_override = shell
	return s

func draw(w,a,bug: bool):
	var s: Sprite3D = actors[a.id] if a.id in actors else _make(w,a,bug)
	var key = a.kind+str(a.gene,a.marks,a.side)
	if not key in brushes: brushes[key] = Paint.new(a.kind,a.gene,a.marks,a.side == 1)
	var brush = brushes[key]
	var forward: Vector2 = a.face.rotated(w.town.quarter*PI/2)
	var side = absf(forward.x)>absf(forward.y)
	var ground: float
	var state = a.state
	if state=='游泳' and w.water.pond(w.key(a.p)):
		ground = w.water.swimmer_height(w,w.key(a.p),a.p)
	else:
		ground = w.ground(a.p)
		if state=='游泳': state = '散步'
	var t = clock+a.id*1.73
	var rate = 8
	if bug:
		match a.kind:
			'蜻蜓','蜜蜂': rate = 22
			'蝴蝶','蝉': rate = 13
			'萤火虫','灵火','蚯蚓': rate = 6
	elif state in ['逃跑','驱赶','追逐','骑乘','飞行']: rate = 13
	elif state in ['睡眠','休息','进食']: rate = 4
	var texture = brush.frame(2 if side else int(forward.y < 0),int(t*rate)%8,state)
	if s.texture != texture:
		s.texture = texture
		var material = s.material_override
		if material is StandardMaterial3D:
			material.albedo_texture = texture
			material.emission_texture = texture
		else:
			material.set_shader_parameter('pigment',texture)
	s.flip_h = side and forward.x<0
	var lift = 0.0
	var factor = 1.0
	if bug:
		if a.kind=='蟋蟀': lift = .12*maxf(0.,sin(8*t))
		elif a.kind not in ['瓢虫','蚯蚓','独角仙']:
			lift = .54+.13*sin(4*t)+(.45 if a.kind in ['灵火','蝉'] else 0.)
			if state=='寻花': lift *= clampf(a.p.distance_to(a.goal),.42,1.)
			if a.kind in ['灵火','萤火虫']: s.get_child(0).light_energy = .52+.25*sin(4.7*t)
	else:
		# The pigment shader replaces Sprite3D's billboard. Match the town's
		# upright basis and cancel the vertical stretch on the shadow offset.
		var camera = w.town.camera
		var upright = Basis(Vector3.UP,camera.rotation.y)
		upright.y /= camera.basis.y.y
		s.basis = upright
		factor = (.54+.115*mini(4,a.age))*(.91+a.build*.09)
		if state in ['飞行','追逐','逃跑'] and a.kind in ['麻雀','乌鸦','猫头鹰']: lift = .85+.13*sin(6*t)
		if state=='游泳': lift = -.025+.012*sin(4*t)
		var shade = s.get_child(0)
		shade.visible = state!='游泳'
		shade.position.y = -lift*camera.basis.y.y
		shade.pixel_size = brush.px*factor*1.55
	s.pixel_size = brush.px*factor
	s.position = Vector3(a.p.x,ground+.04+lift,a.p.y)
	if a.state == '骑乘': s.position -= w.town.camera.basis.z*.045
