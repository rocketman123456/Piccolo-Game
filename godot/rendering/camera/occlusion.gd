extends RefCounted

const Cabin = preload('res://cabin.gd')
const CELL := 8.0
const HALF_DIAGONAL := CELL*.5*sqrt(3.0)

# Each Scenery owns its index and fades. Rebuilding a streamed forest or replacing
# cabin batches must not reset the opacity of surviving sprites.
class Chunk:
	var center: Vector3
	var radius := 0.0
	var trees: Array[Sprite3D] = []
	var halos: Array[Sprite3D] = []

class Fade:
	var sprite: Sprite3D
	var original: float
	var target: float
	var tree: bool

var _landscape := {}
var _house := {}
var _tree_count := -1
var _house_dirty := true
var _fading := {}
var _restored: Array[int] = []
var _targets := PackedVector4Array()
var _count: int
var _focal_px: float
var _half_width: float
var _slope: Vector2
var _padding: Vector2
var _limit: float

func _init():
	_targets.resize(5)

func invalidate_grove():
	_tree_count = -1

func invalidate_house():
	_house_dirty = true

func _index(chunks: Dictionary,sprites: Array[Sprite3D],trees: bool):
	for sprite in sprites:
		var cell := Vector3i((sprite.position/CELL).floor())
		var chunk: Chunk = chunks.get(cell)
		if not chunk:
			chunk = Chunk.new()
			chunk.center = (Vector3(cell)+Vector3.ONE*.5)*CELL
			chunks[cell] = chunk
		var radius := sprite.texture.get_size().length()*sprite.pixel_size*.5
		chunk.radius = maxf(chunk.radius,HALF_DIAGONAL+radius)
		if trees: chunk.trees.append(sprite)
		else: chunk.halos.append(sprite)

func update(town,camera,delta: float,editing: bool):
	var world = town.world
	# A removal without any additions also changes the count. Additions mark
	# the grove dirty even when the same number of old trees was unloaded.
	if _tree_count != world.grove.size():
		_landscape.clear()
		_index(_landscape,world.grove,true)
		_index(_landscape,world.halos,false)
		if not town.mystery and not town.precinct.active:
			_index(_landscape,town.shrine_layer.halos,false)
		_tree_count = world.grove.size()
	if _house_dirty and not town.mystery:
		_house.clear()
		_index(_house,town.house_layer.halos,false)
		if town.mountain_house_layer: _index(_house,town.mountain_house_layer.halos,false)
		_house_dirty = false
	_focal_px = town.VIEW.y*camera.lens
	_half_width = town.VIEW.x*.5
	_slope = Vector2(town.VIEW)*.5/_focal_px
	_padding = Vector2(sqrt(1+_slope.x*_slope.x),sqrt(1+_slope.y*_slope.y))
	var blend := 1.0 if delta == 0 else minf(1.0,delta*camera.fade_rate)
	_project_targets(town,camera,editing)
	_fade_actors(town,camera.npc_opacity,blend)
	_visit(_landscape,camera)
	_visit(_house,camera)
	_apply_fades(blend)

# A single subject, either the player or the current construction footprint.
func focus_on(world,camera,center: Vector3,radius: float):
	if _tree_count != world.grove.size():
		_landscape.clear()
		_index(_landscape,world.grove,true)
		_index(_landscape,world.halos,false)
		_tree_count = world.grove.size()
	_focal_px = camera.VIEW.y*camera.lens
	_half_width = camera.VIEW.x*.5
	_slope = Vector2(camera.VIEW)*.5/_focal_px
	_padding = Vector2(sqrt(1+_slope.x*_slope.x),sqrt(1+_slope.y*_slope.y))
	_count = 1
	_targets[0] = _target(camera,center,radius)
	_limit = _targets[0].z
	_visit(_landscape,camera)
	_apply_fades(1.0)
	return _targets[0]

func _target(camera: Camera3D,center: Vector3,radius: float) -> Vector4:
	var pixel := camera.unproject_position(center)
	var depth := camera.basis.z.dot(camera.position-center)
	return Vector4(pixel.x,pixel.y,depth,radius*_focal_px/maxf(camera.near,depth))

func _project_targets(town,camera,editing: bool):
	_count = town.actors.size()
	_limit = 0.0
	for i in _count:
		var actor: Sprite3D = town.actors[i]
		var radius := actor.offset.y*actor.pixel_size
		_targets[i] = _target(camera,actor.position+actor.basis.y*radius,radius)
		_limit = maxf(_limit,_targets[i].z)
	if editing:
		var bounds: Rect2 = town.cabin.focus_bounds()
		var c := bounds.get_center()
		var center := Vector3(c.x,town.plan_height(town.cabin.cell_at(c)),c.y)
		_targets[_count] = _target(camera,center,bounds.size.length()*.64)
		_limit = maxf(_limit,_targets[_count].z)
		_count += 1
	if town.precinct.other:
		var player := _targets[0]
		var radius: float = camera.veil_radius*_focal_px/maxf(camera.near,player.z)
		var vertical := radius*lerpf(.5,1.,sin(-camera.rotation.x))
		town.grade.set_shader_parameter('veil',Vector4(player.x,player.y,1./radius,1./vertical))
	var silhouette: bool = town.mystery and not town.indoors
	var cutout := Vector4.ZERO if silhouette else _targets[0]
	town.world.sight.set_shader_parameter('player_screen',cutout)
	town.grade.set_shader_parameter('player_screen',cutout)
	if town.mystery:
		town.actors[0].show_silhouette(silhouette)
		town.world.shops.glazing.set_shader_parameter('player_screen',cutout)
	town.world.sight.set_shader_parameter('actor_count',0 if editing else town.actors.size())

func _fade_actors(town,opacity: float,blend: float):
	var player := _targets[0]
	for i in range(1,town.actors.size()):
		var npc: Sprite3D = town.actors[i]
		var gap := Vector2(_targets[i].x-player.x,_targets[i].y-player.y).abs()
		var overlap := gap.x < player.w and gap.y < player.w*1.9
		var target := opacity if overlap and _targets[i].z < player.z else 1.0
		npc.modulate.a = move_toward(npc.modulate.a,target,blend)
		npc.material_override.set_shader_parameter('opacity',npc.modulate.a)
		if overlap:
			var label = town.hud.names[i-1]
			label.position.y = minf(label.position.y,player.y-player.w-42)

func _visit(chunks: Dictionary,camera):
	# Conservative sphere/plane tests: crowns may cross a screen edge even
	# when the entire cell of tree centers is outside the viewing frustum.
	var view: Transform3D = camera.transform.inverse()
	for key in chunks:
		var chunk: Chunk = chunks[key]
		var p := view*chunk.center
		var depth := -p.z
		if depth+chunk.radius < camera.near or depth-chunk.radius >= _limit: continue
		var extent := _slope*depth+_padding*chunk.radius
		if absf(p.x) > extent.x or absf(p.y) > extent.y: continue
		for tree in chunk.trees:
			var z: float = camera.basis.z.dot(camera.position-tree.position)
			if z <= camera.near or z >= _limit or not tree.is_visible_in_tree(): continue
			var center: Vector2 = camera.unproject_position(tree.position)
			var radius := tree.pixel_size*tree.texture.get_width()*.5*_focal_px/maxf(z,.5)
			var edge := absf(center.x-_half_width)-radius
			var frame := smoothstep(2.0,5.0,_targets[0].z-z)*(1.0-smoothstep(310.0,540.0,edge))
			var opacity := lerpf(1.0,camera.foliage_opacity,frame)
			for i in _count:
				var t := _targets[i]
				if t.z <= z: continue
				var gap := center.distance_to(Vector2(t.x,t.y))-radius
				var cover := smoothstep(0,1.6,t.z-z)*(1.0-smoothstep(.45*t.w,2*t.w,gap))
				opacity = minf(opacity,lerpf(1.0,camera.cover_opacity,cover))
			if opacity < 1.0: _fade(tree,opacity,true)
		for halo in chunk.halos:
			var z: float = camera.basis.z.dot(camera.position-halo.position)
			if z <= camera.near or z >= _limit or not halo.is_visible_in_tree(): continue
			var center: Vector2 = camera.unproject_position(halo.position)
			for i in _count:
				var t := _targets[i]
				if z < t.z and center.distance_squared_to(Vector2(t.x,t.y)) < 4*t.w*t.w:
					_fade(halo,0.0,false)
					break

func _fade(sprite: Sprite3D,opacity: float,tree: bool):
	var id := sprite.get_instance_id()
	var fade: Fade = _fading.get(id)
	if not fade:
		fade = Fade.new()
		fade.sprite = sprite
		fade.original = sprite.modulate.a
		fade.tree = tree
		_fading[id] = fade
	fade.target = fade.original*opacity

func _apply_fades(blend: float):
	# Unvisited cells and hidden layers recover too, without scanning them.
	for id in _fading:
		var fade: Fade = _fading[id]
		if not is_instance_valid(fade.sprite):
			_restored.append(id)
			continue
		var alpha := fade.sprite.modulate.a
		alpha = lerpf(alpha,fade.target,blend) if fade.tree else move_toward(alpha,fade.target,blend)
		if is_equal_approx(alpha,fade.original):
			alpha = fade.original
			_restored.append(id)
		fade.sprite.modulate.a = alpha
		fade.target = fade.original
	for id in _restored: _fading.erase(id)
	_restored.clear()
