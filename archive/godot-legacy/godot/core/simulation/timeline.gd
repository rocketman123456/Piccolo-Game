extends RefCounted

const DAY = 1440.0

# Settle the outgoing interval before running the new day's consumers.
static func advance(town,amount: float,w=null):
	if amount<0 or not is_finite(amount): return
	var clock = town.clock
	var start = clock.minutes
	var target = start+amount
	var midnight = (clock.today()+1)*DAY
	var crossed = target>=midnight
	var regrown = false
	while target>=midnight:
		if w:
			_interval(w,midnight)
			_dawn(w)
			clock.day_changed.emit(clock.today())
			w.dirty()
		else:
			town.life.planner.close_day(town)
			clock.minutes = midnight
			var day = clock.today()
			town.farm.new_day(day,clock.weather(day),clock.season(day))
			if town.supplies.new_day(day,town.positions[0] if town.mystery or town.precinct.active else town.player): regrown = true
			town.life.new_day(town)
		midnight += DAY
	if crossed: town.autosave_due = true
	if w:
		_interval(w,target)
		if floori(target/60)!=floori(start/60): w.market.settle(w)
		if int(start)!=int(target) and (town.story.sync_clock(target) or crossed) and town.mystery:
			town.controls_dirty = true
			town.minimap.refresh()
	else:
		if crossed:
			town.refresh_farm()
			town.refresh_life()
			if regrown and not town.mystery and not town.precinct.active: town.supply_layer = town.redraw(town.supplies,town.supply_layer)
			town.controls_dirty = true
			clock.day_changed.emit(clock.today())
		clock.minutes = target

static func _dawn(w):
	w.water.day(w)
	w.mines.day(w)
	w.flora.day(w)
	w.beasts.day(w)
	w.village.day(w)
	w.market.day(w)
	w.town.story.errands.morning(false)
	w.town.story.sync_clock(w.minutes)

static func _interval(w,end: float):
	var duration = end-w.minutes
	if duration>0:
		var warm = clampf(w.effects.get('保暖',0)-w.minutes,0,duration) if w.season=='冬' else duration
		var fed = minf(warm,w.food/.025)
		w.food = maxf(0,w.food-warm*.025)
		var cold = duration-warm
		fed += minf(cold,w.food/.0375)
		w.food = maxf(0,w.food-cold*.0375)
		var rested = clampf(w.effects.get('耐力',0)-w.minutes,0,duration)
		w.energy = minf(100,w.energy+duration*.015+fed*.075+rested*.09)
		w.town.minutes = end
	w.forge.update(w)
