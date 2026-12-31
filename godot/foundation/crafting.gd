extends RefCounted

const BOOKS = {
	'start':['山居入门','start'],
	'work':['农具与木作','work'],
	'stonework':['山林石器','work'],
	'carpentry':['地板与墙','work'],
	'house':['木屋营造','house'],
	'furniture':['桌椅手作','house'],
	'hearth':['砌灶指南','kitchen'],
	'kitchen':['田园食谱','kitchen']
}
const UNLOCKS = {
	'start':'随身携带的第一本制造书', 'work':'摆好第一张初级加工台',
	'house':'在原有平台外铺好 3 块木地板', 'kitchen':'亲手收获一次蔬菜'
}
const STATIONS = {'hand':'随身制作','bench':'初级加工台','stove':'简易灶台'}
const RECIPES = {
	'bench':{'at':'hand','book':'start','cost':{'twig':4,'stone':2}},
	'hoe':{'at':'bench','book':'work','cost':{'twig':2,'stone':1}},
	'can':{'at':'bench','book':'work','cost':{'twig':1,'stone':2}},
	'axe':{'at':'bench','book':'stonework','cost':{'twig':2,'stone':2}},
	'pick':{'at':'bench','book':'stonework','cost':{'twig':2,'stone':2}},
	'hammer':{'at':'bench','book':'work','cost':{'twig':2,'stone':1}},
	'board':{'at':'bench','book':'carpentry','cost':{'twig':2},'yield':4},
	'wall':{'at':'bench','book':'carpentry','cost':{'twig':2},'yield':4},
	'door':{'at':'bench','book':'house','cost':{'twig':2,'stone':1}},
	'window':{'at':'bench','book':'house','cost':{'twig':1,'stone':1}},
	'roof':{'at':'bench','book':'house','cost':{'stone':2},'yield':4},
	'stairs':{'at':'bench','book':'house','cost':{'twig':3,'stone':1}},
	'table':{'at':'bench','book':'furniture','cost':{'twig':2}},
	'chair':{'at':'bench','book':'furniture','cost':{'twig':1}},
	'stove':{'at':'bench','book':'hearth','cost':{'stone':3,'twig':1}},
	'soup':{'at':'stove','book':'kitchen','cost':{'turnip':1,'carrot':1}}
}

# Saves track milestones. All volumes in a set become available together.
var books := ['start']

func owns(id: String) -> bool:
	return BOOKS[id][1] in books

func recipes(station: String) -> Array:
	var result := []
	for id in RECIPES:
		var recipe: Dictionary = RECIPES[id]
		if recipe.at == station and owns(recipe.book): result.append(id)
	return result

func learn(id: String) -> String:
	if id in books: return ''
	books.append(id)
	var titles := PackedStringArray()
	for book in BOOKS:
		if BOOKS[book][1] == id: titles.append(BOOKS[book][0])
	return '获得制造书：'+'、'.join(titles)

func craft(pack,station: String,id: String,preview := false) -> String:
	if not RECIPES.has(id): return '没有这种配方'
	var recipe: Dictionary = RECIPES[id]
	if not owns(recipe.book): return '尚未获得制造书'
	if recipe.at != station: return '请在%s制作' % STATIONS[recipe.at]
	if id in pack.TOOLS and pack.count(id): return '已经有%s了' % pack.NAMES[id]
	return pack.exchange(recipe.cost,{id:recipe.get('yield',1)},preview)
