extends RefCounted

const Bag = preload('res://bag.gd')
const Transaction = preload('res://core/simulation/transaction.gd')
const HERD = preload('res://data/animals/town_pasture.tres')
static var ANIMALS := {}

static func _static_init():
	# Catalog order is the priority for automatic and bulk feeding.
	for spec in HERD.entries:
		assert(spec.product not in ANIMALS)
		ANIMALS[spec.product] = {title=spec.title,price=spec.price,ration=spec.ration,z=spec.z,animal=spec.animal}

# Feed covers one night only. Missed days never consume food or lose produce.
var stalls = {}

func snapshot() -> Dictionary:
	return stalls.duplicate(true)

func restore(data: Dictionary):
	stalls = data.duplicate(true)

func dawn(day: int,granary = null):
	for id in ANIMALS:
		if id not in stalls: continue
		var stall = stalls[id]
		if stall.fed >= 0 and stall.fed < day:
			stall.ready += 1
			stall.fed = -1
		if granary: feed_stall(id,day,granary)

func overview() -> Dictionary:
	var summary := {hungry=0,feed=0,ready=0}
	for id in stalls:
		var stall = stalls[id]
		summary.ready += stall.ready
		if stall.fed < 0:
			summary.hungry += 1
			summary.feed += ANIMALS[id].ration
	return summary

func purchase_stall(bag,id: int) -> bool:
	var spec = ANIMALS[id]
	if id in stalls or not bag.purchase(spec.price,'领养'+spec.title): return false
	stalls[id] = {fed=-1,ready=0}
	return true

func feed_stall(id: int,day: int,source: Bag.Chest) -> bool:
	if stalls[id].fed >= 0: return false
	if not Transaction.exchange({Bag.FEED:ANIMALS[id].ration},{},source.available,source.debit,source.credit): return false
	stalls[id].fed = day
	return true

func _ready(id: int) -> int:
	return stalls[id].ready

func _withdraw(id: int,n: int):
	stalls[id].ready -= n

func _take_produce(bag,id: int) -> int:
	var amount := mini(stalls[id].ready,bag.carried.room(id,0))
	if not amount: return 0
	if not Transaction.exchange({id:amount},{id:amount},_ready,_withdraw,bag.carried.credit): return 0
	bag.sync()
	return amount
