extends RefCounted

const COLS := 6
const ROWS := 5
const BEDS := Rect2(1,-2,COLS,ROWS)
const SALE := COLS * ROWS
const STORAGE := SALE+1
const CHESTS := [Vector2(6.5,-2.8),Vector2(4.5,-2.8)]
const HALF_CHEST := Vector2(0.46, 0.33)
const NAMES := ["白萝卜", "胡萝卜"]
const SECONDS := [5.0, 8.0]

enum { FALLOW, TILLED, SOWN, SPROUT, RIPE }

class Plot:
	var stage: int = 0
	var crop: int = 0
	var remaining: float = 0.0

var plots: Array[Plot] = []
const Bag = preload('res://bag.gd')
var bag: Bag
var _target := -1
var _dirty := false

func _init(inventory = Bag.new()) -> void:
	bag = inventory
	for i in range(SALE):
		var plot := Plot.new()
		plots.append(plot)
		# The east beds are tended; the west edge by the path is unbroken.
		if i % COLS >= 2 and i % 7 != 0:
			plot.crop = (i + floori(float(i) / COLS)) % 2
			plot.stage = [RIPE, SPROUT, RIPE, TILLED, SOWN][i % 5]

func _nearest(p: Vector2) -> int:
	var col := clampi(floori(p.x - 1.0), 0, COLS - 1)
	var row := clampi(floori(p.y + 2.0), 0, ROWS - 1)
	var bed_dist := p.distance_squared_to(Vector2(1.5 + col, -1.5 + row))
	var nearest = -1
	for i in CHESTS.size():
		var distance = p.distance_squared_to(CHESTS[i])
		if distance <= 1.15*1.15 and distance < bed_dist:
			nearest = SALE+i
			bed_dist = distance
	if nearest >= 0: return nearest
	return row * COLS + col if bed_dist <= 1.05 * 1.05 else -1

func tick(delta: float, p: Vector2) -> bool:
	var target := _nearest(p)
	var redraw := _dirty or target != _target
	_dirty = false
	_target = target
	for plot in plots:
		if plot.remaining > 0.0:
			plot.remaining = maxf(0.0, plot.remaining - delta)
			if plot.remaining == 0.0:
				plot.stage += 1
				redraw = true
	return redraw

func action(p: Vector2) -> String:
	var target = _nearest(p)
	if target < 0: return ''
	if target >= SALE: return 'chest'
	var plot = plots[target]
	if plot.remaining > 0: return 'interact'
	return ['hoe','sow','water','water','harvest'][plot.stage]

func target_point(p: Vector2) -> Vector2:
	var i = _nearest(p)
	return CHESTS[i-SALE] if i >= SALE else Vector2(1.5+i%COLS,-1.5+i/COLS)

func chest_at(p: Vector2):
	match _nearest(p):
		SALE: return bag.shipping
		STORAGE: return bag.storage
	return null

func key(code: int, p: Vector2) -> String:
	if code == KEY_C:
		var seed = Bag.CARROT_SEED if bag.seed_choice == Bag.RADISH_SEED else Bag.RADISH_SEED
		return bag.equip(bag.slots.find(seed))
	var target := _nearest(p)
	if target < 0 or target >= SALE or code != KEY_F: return ''
	var plot := plots[target]
	if plot.remaining > 0: return "土还湿润 · 再等%d秒" % ceili(plot.remaining)
	var reason = bag.requirement(action(p))
	if reason: return reason
	bag.items[bag.selected] -= 1
	match plot.stage:
		FALLOW:
			plot.stage = TILLED
			_dirty = true
			return "土垄已翻好，可以播种"
		TILLED:
			plot.crop = bag.selected-Bag.RADISH_SEED
			plot.stage = SOWN
			_dirty = true
			return "已播%s，记得浇水" % NAMES[plot.crop]
		SOWN, SPROUT:
			plot.remaining = SECONDS[plot.crop]
			_dirty = true
			return "已浇水 · %d秒后%s" % [ceili(plot.remaining), "出苗" if plot.stage == SOWN else "成熟"]
		RIPE:
			bag.items[Bag.RADISH+plot.crop] += 1
			plot.stage = TILLED
			_dirty = true
			return "收获%s ×1 · 北侧木箱可出售" % NAMES[plot.crop]
	return ""

func hint(p: Vector2) -> String:
	var target := _nearest(p)
	if target < 0:
		return ""
	var action: String
	if target >= SALE:
		action = '打开卖货箱' if target == SALE else '打开储物箱'
	else:
		var plot := plots[target]
		match plot.stage:
			FALLOW: action = "翻地"
			TILLED: action = '播'+NAMES[bag.selected-Bag.RADISH_SEED] if bag.selected in [Bag.RADISH_SEED,Bag.CARROT_SEED] else '播种'
			SOWN, SPROUT: action = "查看长势" if plot.remaining > 0.0 else "浇水"
			RIPE: action = "收" + str(NAMES[plot.crop])
	return action

func status() -> String:
	return "种子 %d / %d   收成 %d   ¥ %d" % [bag.items[Bag.RADISH_SEED],bag.items[Bag.CARROT_SEED],bag.items[Bag.RADISH]+bag.items[Bag.CARROT],bag.coins]

func blocked(p: Vector2) -> bool:
	for point in CHESTS:
		var offset = (p-point).abs()-HALF_CHEST
		if Vector2(maxf(offset.x,0),maxf(offset.y,0)).length_squared() < .19*.19: return true
	return false

func draw(art) -> void:
	var center = BEDS.get_center()
	art.box(center.x, 0.011, center.y, COLS+.04, 0.022, ROWS+.04, "80523d")
	for i in range(SALE):
		var x := 1.5 + i % COLS
		var z := -1.5 + floori(float(i) / COLS)
		var plot := plots[i]
		var wet := plot.remaining > 0.0
		var tone: String = ["c89765", "c18d60", "b88359"][(i * 7) % 3]
		if plot.stage == FALLOW:
			art.box(x, 0.034, z, 0.97, 0.042, 0.96, tone)
			art.box(x - 0.21, 0.064, z + 0.13, 0.17, 0.023, 0.065, "dcad77")
			art.box(x + 0.25, 0.064, z - 0.21, 0.085, 0.023, 0.12, "ad794e")
		else:
			art.box(x, 0.042, z, 0.95, 0.06, 0.92, "694334" if wet else "9e6344")
			for r in range(-1, 2):
				art.box(x, 0.088, z + r * 0.28, 0.87, 0.07, 0.19, "855641" if wet else tone)
			art.box(x - 0.19, 0.125, z + 0.31, 0.32, 0.009, 0.03, "b39678" if wet else "ddb07c")
			if plot.stage == SOWN:
				for dx in [-0.2, 0.2]:
					art.box(x + dx, 0.145, z, 0.082, 0.045, 0.07, "dfb97f")
			elif plot.stage >= SPROUT:
				_plant(art, x, z, plot)
		if i == _target:
			_marker(art, x, z, 0.14, 0.46, 0.46)
	# Survey pegs and a carved root-crop sign frame the beds, without blocking paths.
	for x in [1.06, 6.94]:
		for z in [-1.95, 2.94]:
			art.box(x, 0.14, z, 0.105, 0.28, 0.105, "866247")
			art.box(x, 0.286, z, 0.11, 0.027, 0.11, "dfb480")
	art.box(1.45, 0.22, -2.12, 0.09, 0.44, 0.09, "845e43")
	art.box(1.45, 0.46, -2.12, 0.47, 0.26, 0.08, "c49867")
	art.box(1.45, 0.45, -2.071, 0.106, 0.1, 0.021, "fff1ca")
	art.box(1.48, 0.52, -2.071, 0.07, 0.06, 0.021, "648552")
	for i in CHESTS.size(): _chest(art,CHESTS[i],SALE+i)

func _plant(art, x: float, z: float, plot: Plot) -> void:
	var ripe := plot.stage == RIPE
	var carrot := plot.crop == 1
	var leaf_y := 0.17
	if ripe:
		var root := "dd8549" if carrot else "e5d8af"
		art.box(x, 0.18, z, 0.16 if carrot else 0.27, 0.13, 0.16 if carrot else 0.25, root)
		art.box(x, 0.265, z, 0.22 if carrot else 0.33, 0.12, 0.20 if carrot else 0.29, "f4994c" if carrot else "fff0c9")
		art.box(x - 0.06, 0.33, z + 0.025, 0.08, 0.025, 0.14, "ffc06c" if carrot else "fff7db")
		leaf_y = 0.33
	var scale := 1.0 if ripe else 0.67
	var leaf_w := 0.09 if carrot else 0.155
	art.box(x, leaf_y + 0.07 * scale, z, 0.09, 0.14 * scale, 0.08, "56764a")
	art.box(x - 0.1 * scale, leaf_y + 0.12 * scale, z + 0.024, 0.19 * scale, 0.072, leaf_w, "77a55a")
	art.box(x + 0.096 * scale, leaf_y + 0.16 * scale, z - 0.022, 0.19 * scale, 0.083, leaf_w, "558a4b")
	art.box(x + 0.15 * scale, leaf_y + 0.21 * scale, z - 0.03, 0.11 * scale, 0.06, leaf_w, "98b465")
	if ripe:
		art.box(x - 0.035, leaf_y + 0.2, z - 0.05, leaf_w, 0.13, 0.07, "87ab5b")

func _chest(art,point: Vector2,target: int) -> void:
	var x := point.x
	var z := point.y
	art.box(x, 0.23, z, 0.86, 0.45, 0.61, "77503b")
	for i in range(3):
		art.box(x, 0.09 + i * 0.14, z + 0.31, 0.86, 0.116, 0.03, "bb8352" if i != 1 else "ac744c")
	art.box(x, 0.48, z, 0.92, 0.07, 0.66, "d8aa70")
	for i in 4: art.box(x,.522,z-.24+i*.16,.9,.018,.148,'c89158' if i%2 else 'e3b675')
	for dx in [-0.34, 0.34]:
		art.box(x + dx, 0.24, z + 0.31, 0.075, 0.46, 0.04, "6f6250")
		art.box(x + dx, 0.535, z, 0.075, 0.025, 0.65, "665347")
	var trim = 'ffbd51' if target == SALE else '74cabb'
	art.box(x,.41,z+.34,.18,.21,.045,'543b32')
	art.box(x,.39,z+.37,.11,.12,.035,trim)
	art.box(x,.397,z+.394,.035,.06,.015,'543b32')
	art.box(x,.54,z,.24,.025,.16,trim)
	if _target == target:
		_marker(art, x, z, 0.54, 0.44, 0.31)

func _marker(art, x: float, z: float, y: float, w: float, d: float) -> void:
	for sx in [-1, 1]:
		for sz in [-1, 1]:
			art.box(x + sx * (w - 0.07), y, z + sz * d, 0.19, 0.025, 0.05, "fff2a9")
			art.box(x + sx * w, y, z + sz * (d - 0.07), 0.05, 0.025, 0.19, "fff2a9")
