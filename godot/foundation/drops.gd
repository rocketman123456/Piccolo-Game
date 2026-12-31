extends RefCounted

const Pack = preload('res://foundation/pack.gd')
const FALL = .26
const PULL = .16
const RANGE = 1.65
var items: Array = []
var sprites: Array[Sprite3D] = []

func restore(data) -> bool:
	if not data is Array: return false
	for entry in data:
		if not entry is Dictionary or not Pack.NAMES.has(entry.get('id')): return false
		if not entry.get('amount') is int or entry.amount <= 0 or entry.amount > Pack.LIMIT: return false
		if not entry.get('at') is Vector2 or not entry.at.is_finite(): return false
	items = data
	return true

func mount(game):
	sprites.clear()
	for item in items: _show(game,item,false)

func scatter(game,origin: Vector2,goods: Dictionary):
	var offset := -.24*(goods.size()-1)
	for id in goods:
		var item := {id=id,amount=goods[id],at=origin+Vector2(offset,0)}
		items.append(item)
		_show(game,item,true)
		offset += .48

func _show(game,item: Dictionary,fall: bool):
	var icon: Sprite3D = game.world.sprite(game.ui.item_texture(item.id),Vector3(item.at.x,.25,item.at.y),.031)
	icon.shaded = false
	icon.set_meta('age',0.0 if fall else FALL)
	sprites.append(icon)

func tick(game,dt: float):
	for i in range(items.size()-1,-1,-1):
		var item: Dictionary = items[i]
		var icon := sprites[i]
		var age: float = icon.get_meta('age')
		if age < FALL:
			age = minf(FALL,age+dt)
			icon.set_meta('age',age)
			icon.position.y = .25+.38*(1-age/FALL)+.36*sin(PI*age/FALL)
			continue
		if icon.get_meta('full',-1) == game.pack.revision: continue
		if game.player.distance_squared_to(item.at) > RANGE*RANGE or game.house.storey or game.house.ramp:
			icon.position = Vector3(item.at.x,.25,item.at.y)
			icon.set_meta('age',FALL)
			continue
		age += dt
		icon.set_meta('age',age)
		var t := smoothstep(FALL,FALL+PULL,age)
		icon.position = Vector3(item.at.x,.25,item.at.y).lerp(game.actor.position+Vector3.UP*.86,t)
		if age < FALL+PULL: continue
		var issue = game.pack.exchange({},{item.id:item.amount})
		if issue:
			icon.set_meta('full',game.pack.revision)
			icon.set_meta('age',FALL)
			icon.position = Vector3(item.at.x,.25,item.at.y)
			game.ui.tell(issue)
			continue
		items.remove_at(i)
		sprites.remove_at(i)
		icon.free()
		game.sounds.play('gather',-9.0)
		game.ui.tell('%s  +%d' % [Pack.NAMES[item.id],item.amount])
		game.ui.refresh_hud()
