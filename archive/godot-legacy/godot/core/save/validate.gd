extends 'res://core/save/schema.gd'

const Wilderness = preload('res://core/save/wilderness.gd')
const Bag = preload('res://bag.gd')
const Cabin = preload('res://cabin.gd')
const Fields = preload('res://fields.gd')
const Street = preload('res://street.gd')
const Looks = preload('res://looks.gd')
const Pasture = preload('res://pasture.gd')
const Planner = preload('res://gameplay/life/planner.gd')
const STACK = {id=TYPE_INT,count=TYPE_INT,quality=TYPE_INT,durability=TYPE_INT,locked=TYPE_BOOL}
const PIECE = {kind=TYPE_INT,rect=TYPE_RECT2I,turn=TYPE_INT,level=TYPE_INT,opened=TYPE_BOOL,finish=TYPE_INT,sill=TYPE_INT,panes=TYPE_INT,inscription=TYPE_STRING}
const PLOT = {tilled=TYPE_BOOL,watered=TYPE_INT,fertility=TYPE_INT,fertilized=TYPE_BOOL,idle=TYPE_INT,vine=TYPE_INT}
const CROP = {seed=TYPE_INT,planted=TYPE_INT,progress=TYPE_INT,cycle=TYPE_INT,picks=TYPE_INT,stress=TYPE_INT,vigor=TYPE_INT,quality=TYPE_INT,neighbor=TYPE_INT}

static func snapshot(data: Dictionary,wilderness: bool) -> bool:
	if not fields(data,{minutes=TYPE_FLOAT,speed=TYPE_FLOAT,street=TYPE_BOOL,street_floor=TYPE_INT,precinct=TYPE_DICTIONARY}): return false
	if data.minutes<0 or data.speed<=0 or not index(data.get('quarter'),4) or not index(data.get('outfit'),Looks.FIELDS.outfit.size()): return false
	if not sequence(data.get('positions'),TYPE_VECTOR2,2) or not sequence(data.get('shrine'),TYPE_INT,2) or not index(data.shrine[0],4): return false
	var p = data.precinct
	if not fields(p,{active=TYPE_BOOL,other=TYPE_BOOL,inside=TYPE_BOOL,pos=TYPE_VECTOR2,stage=TYPE_INT,last_repair=TYPE_INT,last_dance=TYPE_INT,layout=TYPE_DICTIONARY}): return false
	if not index(p.stage,5) or not sequence(p.get('seals'),TYPE_STRING): return false
	if not index(p.get('lodging_floor',0),2): return false
	if p.layout:
		if not _cabin(p.layout) or not mapping(p.layout.get('switches'),TYPE_VECTOR3I,TYPE_BOOL): return false
		if p.layout.has('layout_ramp') and not p.layout.layout_ramp is Vector3i: return false
	if wilderness:
		if p.active == data.street or (data.street and (p.other or p.inside)): return false
		if not _story(data.get('story')) or data.story.errands.cash < 0: return false
		if not _community(data.get('community'),floori(data.minutes/1440)): return false
		if not _bag(data.get('bag')) or data.bag.building or not Wilderness.valid(data.get('wild')): return false
		var lots = data.wild.build.get('lots')
		if not lots is Dictionary: return false
		for side in lots:
			if not index(side,2) or not _cabin(lots[side]): return false
		return true
	if data.has('wild') or not _bag(data.get('bag')) or not _cabin(data.get('cabin')) or not _farm(data.get('farm')) or not _life(data.get('life')): return false
	var s = data.get('supplies')
	if not fields(s,{day=TYPE_INT}) or not sequence(s.get('seeded'),TYPE_VECTOR2) or not mapping(s.get('depleted'),TYPE_VECTOR2,TYPE_BOOL): return false
	if not mapping(s.get('growing'),TYPE_INT,TYPE_INT) or not mapping(s.get('removed'),TYPE_INT,TYPE_BOOL): return false
	return _story(data.get('story'))

static func _community(c,day: int) -> bool:
	if not fields(c,{last_fair=TYPE_INT}) or not sequence(c.get('friendship'),TYPE_INT,3) or c.friendship.min()<0: return false
	if not mapping(c.get('completed'),TYPE_INT,TYPE_INT): return false
	for key in c.completed:
		if key not in [3,4,5] or not index(c.completed[key],day+1): return false
	return c.last_fair == -1 or (index(c.last_fair,day+1) and c.last_fair%28 == 7)

static func _story(story) -> bool:
	if not fields(story,{day=TYPE_INT,state=TYPE_STRING,choice=TYPE_BOOL,text=TYPE_STRING,calendar=TYPE_BOOL,opening=TYPE_STRING,witness=TYPE_STRING,reported_day=TYPE_INT}): return false
	if not index(story.get('slot'),Street.STOPS.size()) or not sequence(story.get('clues'),TYPE_STRING): return false
	if story.witness and story.witness not in Street.REVISITS: return false
	return fields(story.get('errands'),{cash=TYPE_INT,delivered=TYPE_BOOL}) and sequence(story.errands.get('bought'),TYPE_STRING)

static func _cabin(c) -> bool:
	if not fields(c,{stair_grid=TYPE_BOOL,pieces=TYPE_ARRAY,panes=TYPE_INT,sill=TYPE_INT,cursor=TYPE_VECTOR2I,turn=TYPE_INT,level=TYPE_INT,snap=TYPE_BOOL,storey=TYPE_INT,position=TYPE_VECTOR2,ramp=TYPE_INT}): return false
	if not index(c.turn,4) or not index(c.level,Cabin.LEVELS) or not index(c.storey,Cabin.LEVELS): return false
	if c.ramp!=-1 and not index(c.ramp,c.pieces.size()): return false
	if not sequence(c.get('sizes'),TYPE_VECTOR2I,Cabin.SIZES.size()) or not mapping(c.get('finishes'),TYPE_INT,TYPE_INT): return false
	for kind in c.finishes:
		if kind not in Cabin.FINISHES or not index(c.finishes[kind],Cabin.FINISHES[kind].size()): return false
	for piece in c.pieces:
		if not fields(piece,PIECE) or not index(piece.kind,Cabin.SIZES.size()) or not index(piece.turn,4) or not index(piece.level,Cabin.LEVELS): return false
		if piece.rect.size.x<=0 or piece.rect.size.y<=0: return false
		if piece.kind in Cabin.FINISHES and not index(piece.finish,Cabin.FINISHES[piece.kind].size()): return false
	return true

static func _bag(b) -> bool:
	if not fields(b,{coins=TYPE_INT,flow=TYPE_VECTOR2I,building=TYPE_BOOL,held=TYPE_INT,seed_choice=TYPE_INT,blueprint=TYPE_INT}): return false
	if not sequence(b.get('ledger'),TYPE_STRING) or not sequence(b.get('unlocked'),TYPE_STRING) or not sequence(b.get('plans'),TYPE_INT): return false
	if not mapping(b.get('tool_level'),TYPE_INT,TYPE_INT) or not b.tool_level.has_all(Bag.TOOLS): return false
	if not index(b.held,Bag.NAMES.size()) or b.seed_choice not in Bag.SEEDS or b.blueprint not in b.plans: return false
	for plan in b.plans:
		if not index(plan-Bag.BOARD,Cabin.SIZES.size()): return false
	for name in ['carried','storage','shipping','fridge','wardrobe','granary']:
		var box = b.get(name)
		if not fields(box,{active=TYPE_INT,stacks=TYPE_ARRAY}) or box.stacks.is_empty(): return false
		if box.active!=-1 and (not index(box.active,box.stacks.size()) or box.stacks[box.active]==null): return false
		for stack in box.stacks:
			if stack==null: continue
			if not fields(stack,STACK) or stack.count<=0 or not index(stack.id,Bag.NAMES.size()) or not index(stack.quality,Bag.QUALITY.size()): return false
			if stack.id in Bag.TOOLS and (stack.count!=1 or not index(stack.durability,Bag.USES+1)): return false
	return true

static func _farm(f) -> bool:
	if not fields(f,{day=TYPE_INT,weather=TYPE_STRING,season=TYPE_STRING,cells=TYPE_ARRAY,facilities=TYPE_DICTIONARY}): return false
	if f.cells.size() not in [Fields.COLS*Fields.ROWS,Fields.SALE]: return false
	for plot in f.cells:
		if not fields(plot,PLOT) or not plot.has('crop'): return false
		var c = plot.crop
		if c!=null and (not fields(c,CROP) or c.seed not in Fields.SPECIES or c.cycle<=0): return false
	var facilities = f.facilities
	if not fields(facilities,{scraps=TYPE_INT,water=TYPE_INT,honey=TYPE_INT,nectar=TYPE_INT,batches=TYPE_DICTIONARY}) or not mapping(facilities.get('built'),TYPE_STRING,TYPE_BOOL): return false
	for key in facilities.batches:
		var batch = facilities.batches[key]
		if not key is String or not fields(batch,{item=TYPE_INT,count=TYPE_INT,quality=TYPE_INT,ready=TYPE_BOOL}): return false
		if not index(batch.item,Bag.NAMES.size()) or not index(batch.quality,Bag.QUALITY.size()) or not batch.get('days',1) is int: return false
	return true

static func _life(life) -> bool:
	if not fields(life,{pasture=TYPE_DICTIONARY,last_fair=TYPE_INT,blossoms=TYPE_INT,bench=TYPE_INT,banquet=TYPE_INT,archive_solved=TYPE_BOOL}): return false
	if not sequence(life.get('friendship'),TYPE_INT,3) or not sequence(life.get('visits'),TYPE_INT,3) or not mapping(life.get('completed'),TYPE_INT,TYPE_INT): return false
	for id in life.pasture:
		if id not in Pasture.ANIMALS or not fields(life.pasture[id],{fed=TYPE_INT,ready=TYPE_INT}): return false
	if not fields(life.get('planner'),{goal=TYPE_INT,reports=TYPE_ARRAY}) or not index(life.planner.goal,Planner.GOALS.size()): return false
	for report in life.planner.reports:
		if not fields(report,{day=TYPE_INT,flow=TYPE_VECTOR2I,balance=TYPE_INT,orders=TYPE_INT}): return false
	return true
