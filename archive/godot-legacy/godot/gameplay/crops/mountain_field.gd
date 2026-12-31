extends RefCounted

const Growth = preload('res://gameplay/crops/growth.gd')
const Species = preload('res://data/crops/wild_crop.gd')
static var crops: Dictionary[String,Species] = {}

static func _static_init():
	for crop in preload('res://data/crops/wild.tres').entries:
		assert(not crops.has(crop.id))
		crops[crop.id] = crop

static func bed() -> Dictionary:
	return {'type':'田','id':'','age':0,'water':0,'fert':0,'idle':0,'rack':false,'pest':false,'poll':false}

static func blooming(r: Dictionary) -> bool:
	if not r.id: return false
	var days: int = crops[r.id].days
	return r.age >= days-2 and r.age < days

static func ripe(r: Dictionary) -> bool:
	return r.id and r.age >= crops[r.id].days

static func rotation(r: Dictionary,id: String) -> int:
	var previous = r.get('previous','')
	if not previous: return 0
	return -1 if crops[previous].habit == crops[id].habit else 1

static func sow(r: Dictionary,id: String,line: int):
	r.line = line
	r.stress = 0
	r.symbiosis = false
	r.soil = clampi(r.get('soil',2)+rotation(r,id),0,4)
	r.id = id
	r.age = 0
	r.idle = 0
	r.poll = false
	r.pest = false

static func fertilize(r: Dictionary):
	r.soil = mini(4,r.get('soil',2)+2)
	r.fert = 3

static func fallow(r: Dictionary) -> bool:
	r.idle += 1
	if r.idle%2 == 0:
		r.soil = mini(4,r.get('soil',2)+1)
		r.erase('previous')
	return r.idle >= 8 and not r.rack

# Request expensive habitat queries only after checking moisture and dormancy.
static func begin_growth(r: Dictionary,season: String,flooded: bool) -> bool:
	var crop: Species = crops[r.id]
	if r.age >= crop.days or not crop.suitable(season): return false
	if r.water and (not crop.aquatic() or flooded): return true
	r.stress = mini(2,r.get('stress',0)+1)
	return false

static func grow(r: Dictionary,fish: bool,guarded: bool,pollen: bool,infestation: bool):
	var crop: Species = crops[r.id]
	if fish: r.symbiosis = true
	if fish or guarded: r.pest = false
	if r.pest:
		r.stress = mini(2,r.get('stress',0)+1)
		return
	if pollen: r.poll = true
	r.age = Growth.advance(r.age,crop.days,r.fert>0)
	if r.age < crop.days and infestation and not fish and not guarded: r.pest = true
	r.fert = maxi(0,r.fert-1)

static func quality(r: Dictionary) -> int:
	var score = r.get('soil',2)+r.get('line',0)+int(r.poll)+int(r.get('symbiosis',false))-r.get('stress',0)
	return Growth.quality(score,3,5)

static func harvest(r: Dictionary,select: bool) -> Dictionary:
	var crop: Species = crops[r.id]
	var grade := quality(r)
	var line: int = r.get('line',0)
	if select and grade <= line: return {}
	var n := 2+int(r.poll)+int(r.fert>0)-int(r.get('soil',2)==0)-int(select)
	var result := {item=crop.bundle if crop.bundle else crop.id,amount=n,grade=grade,
		seed=crop.id+'种子',line=line+int(select),straw=crop.habit in ['谷','稻']}
	r.previous = crop.id
	r.soil = clampi(r.get('soil',2)+(2 if crop.habit=='豆' else -1),0,4)
	if crop.repeat: r.age = maxi(1,crop.days-crop.repeat)
	else:
		r.id = ''
		r.age = 0
	r.idle = 0
	r.poll = false
	r.pest = false
	r.stress = 0
	r.symbiosis = false
	return result
