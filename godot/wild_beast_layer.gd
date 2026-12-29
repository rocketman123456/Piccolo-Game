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
	s.shaded = not bug
	w.layer.add_child(s)
	actors[a.id] = s
	if not bug:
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
		s.alpha_cut = SpriteBase3D.ALPHA_CUT_DISABLED
		var glow = OmniLight3D.new()
		glow.omni_range = 1.25
		glow.light_color = Color(Paint.BUG[a.kind])
		glow.light_energy = .65
		s.add_child(glow)
	return s

func draw(w,a,bug: bool):
	var s: Sprite3D = actors[a.id] if a.id in actors else _make(w,a,bug)
	var key = a.kind+str(a.gene,a.marks,a.side)
	if not key in brushes: brushes[key] = Paint.new(a.kind,a.gene,a.marks,a.side == 1)
	var brush = brushes[key]
	var forward: Vector2 = a.face.rotated(w.town.quarter*PI/2)
	var side = absf(forward.x)>absf(forward.y)
	var asleep = a.state == '睡眠'
	var t = clock+a.id*1.73
	var rate = 18 if bug else (13 if a.state in ['逃跑','驱赶','追逐','骑乘'] else (4 if a.state in ['睡眠','休息','进食'] else 8))
	s.texture = brush.frame(2 if side else int(forward.y < 0),int(t*rate)%8,a.state)
	s.flip_h = side and forward.x<0
	var lift = 0.0
	var factor = 1.0
	if bug:
		if a.kind not in ['瓢虫','蚯蚓','蟋蟀','独角仙']:
			lift = .54+.18*sin(4*t)+(.45 if a.kind in ['灵火','蝉'] else 0.)
	else:
		factor = (.54+.115*mini(4,a.age))*(.91+a.build*.09)
		if a.state in ['飞行','追逐'] or (a.state == '逃跑' and a.kind in ['麻雀','乌鸦','猫头鹰']): lift = .85+.13*sin(6*t)
		if a.state == '游泳': lift = -.08+.03*sin(4*t)
		var shade = s.get_child(0)
		shade.position.y = -lift
		shade.pixel_size = brush.px*factor*1.8
	s.pixel_size = brush.px*factor
	s.scale.y = .56+.025*sin(3*t) if asleep else (.82+.05*sin(6*t) if a.state == '进食' else 1.0)
	s.position = Vector3(a.p.x,w.ground(a.p)+.04+lift,a.p.y)
	if a.state == '骑乘': s.position -= w.town.camera.basis.z*.045
