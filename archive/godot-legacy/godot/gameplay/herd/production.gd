extends RefCounted

const Needs = preload('res://gameplay/herd/needs.gd')

static func store_quality(record,quality,n):
	if not quality or not n: return
	var grades = record.get_or_add('quality',{})
	grades[quality] = grades.get(quality,0)+n

static func _stock(a,id,n=1,quality=0):
	var before = a.stock.get(id,0)
	n = mini(12-before,n)
	a.stock[id] = before+n
	if quality and n: store_quality(a.get_or_add('batches',{}).get_or_add(id,{}),quality,n)

static func quality(a,day: int,housed: bool) -> int:
	if a.food<60 or a.health<75 or a.water<maxi(0,day-1): return 0
	var rich = a.get('rich',-2)>=day-1
	if rich and a.trust>=80 and housed and a.pet>=maxi(0,day-1): return 2
	return int(rich or (a.trust>=70 and housed))

static func produce(a,species,day: int,winter: bool,storm: bool,housed: bool,sheltered: bool,nest: bool):
	if not a.owned or not Needs.healthy(a): return
	if species.manure: _stock(a,'粪肥',species.manure)
	if storm and not sheltered: return
	if species.product and (day+a.id)%species.interval==0:
		var n = 1+int(a.yielding and a.trust>=80 and a.age<90)+int(nest and species.nest_bonus)
		_stock(a,species.product,n,quality(a,day,housed))
	if not species.byproduct or (day+a.id)%species.byproduct_interval: return
	match species.condition:
		'warm':
			if winter: return
		'spirit':
			if not a.side: return
		'following':
			if a.mode!='跟随': return
	_stock(a,species.alternate if species.alternate and day%2 else species.byproduct)
