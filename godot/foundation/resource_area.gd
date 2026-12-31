extends 'res://scenery.gd'

const Art = preload('res://art.gd')
const PORTAL = -2
var spawn := Vector2(0,1)
var portal: Vector2
var bounds: Rect2
var points: Array[Vector2] = []
var loose_count: int
var material_id: String
var tool_id: String
var nodes: Array[Node3D] = []
var wood_sight := ShaderMaterial.new()
var depleted := 0
var nearest := -1

func passage(z: float,title: String):
	for side in [-1,1]:
		box(side*1.13,1.1,z,.26,2.2,.32,'68412e')
		for y in [.25,1.85]: box(side*1.13,y,z,.29,.16,.36,'414051')
		box(side*.87,1.58,z+.17,.17,.29,.16,'ffcf70')
		glow(side*.87,1.58,z+.32,'ffb855',1.6)
	box(0,2.26,z,2.94,.32,.42,'885637')
	box(0,2.28,z+.24,1.62,.48,.09,'452e2a')
	sign_text(title,Vector3(0,2.26,z+.30),.31)
	for i in 5: box(0,.012,z+i*.39,1.47,.025,.16,'80543d')
	for side in [-1,1]: box(side*.46,.04,z+.8,.055,.06,1.92,'98959b')

func draw_stone(rock):
	rock.box(0,.085,0,.35,.16,.26,'98929c')
	rock.box(-.02,.18,0,.25,.05,.21,'e3d8c6')
	rock.box(.23,.06,.12,.14,.12,.17,'b7b1ac')

func refresh():
	for i in nodes.size(): nodes[i].visible = (depleted & (1 << i)) == 0

func point(i: int) -> Vector2:
	return points[i]

func resource(_i: int) -> String:
	return material_id

func required(i: int) -> String:
	return '' if i < loose_count else tool_id

func blocked(p: Vector2) -> bool:
	if not bounds.has_point(p): return true
	for i in range(loose_count,nodes.size()):
		if nodes[i].visible and p.distance_squared_to(points[i]) < .42: return true
	return false

func update_player(p: Vector2):
	nearest = PORTAL if p.distance_squared_to(portal) <= 1.44 else -1
	if nearest == PORTAL: return
	var best := 1.0
	for i in nodes.size():
		if not nodes[i].visible: continue
		var d := p.distance_to(points[i])
		if i >= loose_count: d -= .48
		if d < best:
			nearest = i
			best = d

func gather(pack) -> String:
	var tool = required(nearest)
	if tool and pack.held() != tool: return '请在工具栏选中'+pack.NAMES[tool]
	if tool != 'axe':
		var error = pack.exchange({},{resource(nearest):8 if tool else 2})
		if error: return error
		if tool_id == 'pick': depleted |= 1 << nearest
	nodes[nearest].hide()
	return ''
