extends Node3D

const Art = preload('res://art.gd')
var amount := 0.0
var hold := 0.0
var opening := false
var wooden := false

func mount(a,axes,wood: bool,trim):
	wooden = wood
	transform = axes
	a.art.add_child(self)
	for s in [-1,1]:
		var leaf = Art.new()
		leaf.cube = a.art.cube
		leaf.sight = a.art.sight
		add_child(leaf)
		if wood:
			leaf.box(0,.92,0,.91,1.84,.069,'945942')
			for face in [-1,1]:
				leaf.box(0,1.24,face*.041,.76,.87,.018,'edc18e')
				for i in [-1,0,1]: leaf.box(i*.19,1.24,face*.058,.034,.87,.022,'774836')
				leaf.box(-s*.36,.81,face*.06,.05,.24,.05,'@d8ac65')
		else:
			for edge in [-1,1]: leaf.box(edge*.426,.92,0,.055,1.84,.065,trim)
			for y in [.22,1.785]: leaf.box(0,y,0,.85,.44 if y < 1 else .11,.06,'754233')
			for j in 9: leaf.box((j-4)*.09,.22,.035,.081,.35,.02,'98603b')
			leaf.box(0,1.32,.032,.33,.22,.018,'fff2cd')
			for j in 3: leaf.box(0,1.37-j*.05,.044,.23-j*.03,.018,.01,trim)
			leaf.box(-s*.34,.9,.07,.035,.34,.08,'@ffcf7c')
		leaf.finish()
		for mesh in leaf.get_children(): mesh.layers |= 2
	_pose()

func _pose():
	var gap = .455+.905*smoothstep(0.,1.,amount)
	for i in 2: get_child(i).position = Vector3((2*i-1)*gap,0,-.165 if wooden else .19)

func advance(player: Vector3,delta: float,sounds):
	var p = transform.affine_inverse()*player
	var near = absf(p.y)<.85 and absf(p.x)<1.13 and absf(p.z)<(1.55 if wooden else 1.85)
	if near: hold = .85
	elif hold > 0: hold = maxf(0,hold-delta)
	var wanted = near or hold > 0
	if wanted != opening:
		opening = wanted
		if opening: sounds.play('open',-3,1.0 if wooden else 1.16)
	var next = move_toward(amount,1.0 if opening else 0.0,delta/(.23 if opening else .42))
	if near and absf(p.z)<.45: next = 1.0
	if next == amount: return
	amount = next
	_pose()
	if amount == 0 and p.length_squared() < 64: sounds.play('close',-4,1.0 if wooden else 1.16)
