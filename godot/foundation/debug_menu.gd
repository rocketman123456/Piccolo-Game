extends RefCounted

const Pack = preload('res://foundation/pack.gd')
const PAGES = {'supplies':'领取物品','weather':'切换天气','clock':'调整时间'}
const GROUPS = {'tools':'工具','parts':'建筑成品','resources':'原料','seeds':'种子','food':'收获与料理'}
var goods := {
	'tools':Pack.TOOLS,'parts':Pack.House.PARTS.keys(),
	'resources':['twig','stone'],'seeds':['turnip_seed','carrot_seed','tree_seed'],'food':['turnip','carrot','soup']}
const ACTIONS = {'claim':'领取所选','all':'领取全部物品','clear':'清空选择','toggle':'全选 / 取消本类'}
const SKIES = ['晴','多云','阴','雾','小雨','雨','大雨','雷雨','雪','大雪']
const TIMES = ['清晨','正午','黄昏','夜晚','提前一小时','推后一小时']
const HOURS = [6,12,17,21]
var selected := {}
const PAGE_SIZE = 8
var sheet := 0

func pages(page: String) -> int:
	return ceili(float(goods[page].size())/PAGE_SIZE) if goods.has(page) else 1

func parent(page: String) -> String:
	if GROUPS.has(page): return 'supplies'
	if PAGES.has(page): return 'debug'
	return ''

func entries(page: String) -> Array:
	match page:
		'debug': return PAGES.keys()
		'supplies': return GROUPS.keys()+['claim','all','clear']
		'weather': return SKIES
		'clock': return TIMES
	var first := sheet*PAGE_SIZE
	return goods[page].slice(first,first+PAGE_SIZE)+['toggle','claim']

const AMOUNT = 10

func caption(id: String) -> String:
	if Pack.NAMES.has(id): return ('已选  ' if selected.has(id) else '')+'%s × %d' % [Pack.NAMES[id],AMOUNT]
	return PAGES.get(id,GROUPS.get(id,ACTIONS.get(id,id)))

func describe(ui,id: String):
	var game = ui.game
	ui.section.text = '调试   /   %02d:00   ·   %s' % [game.hour,game.weather]
	ui.confirm.text = caption(id)
	match ui.page:
		'debug':
			ui.detail.text = '按分类选择物品，或一次领取全部。\n\n物品会随进度保存。' if id == 'supplies' else '即时调整场景光照和氛围。\n\n仅本次游戏有效，不改变日期或作物生长。'
		'weather','clock': ui.detail.text = '当前：%02d:00  ·  %s\n\n选择后立即生效，返回即可查看场景。\n\n不会推进日期。' % [game.hour,game.weather]
		_:
			ui.section.text = '领取物品   /   跨分类已选 %d 种' % selected.size()
			if Pack.NAMES.has(id):
				ui.detail.text = '%s   ·   已有 %d\n每次领取 %d 件。勾选后可跨页、跨分类一起领取。' % [Pack.NAMES[id],game.pack.count(id),AMOUNT]
			else:
				var help := '选择分类后勾选物品，可跨页、跨分类领取。'
				match id:
					'all': help = '领取全部分类的物品，不限于已选项。'
					'claim': help = '领取所有页面中勾选的 %d 种物品。' % selected.size()
					'clear': help = '取消所有分类的勾选。'
					'toggle': help = '全选或取消本类所有页的物品。'
				ui.detail.text = help+'\n每种增加 10 件，空间不足时整批取消。'

func activate(ui,id: String):
	var game = ui.game
	if PAGES.has(id) or GROUPS.has(id):
		ui.open(id)
		return
	elif ui.page == 'weather': game.set_environment(game.hour,id)
	elif ui.page == 'clock':
		var i := TIMES.find(id)
		game.set_environment(HOURS[i] if i < HOURS.size() else posmod(game.hour+(-1 if i == 4 else 1),24),game.weather)
	elif id == 'clear': selected.clear()
	elif id == 'toggle':
		var group: Array = goods[ui.page]
		var remove := group.all(func(key): return selected.has(key))
		for key in group:
			if remove: selected.erase(key)
			else: selected[key] = AMOUNT
	elif id in ['claim','all']:
		var output := {}
		for key in Pack.NAMES:
			if id == 'claim' and not selected.has(key): continue
			output[key] = AMOUNT
		if not output:
			ui.error('请先选择物品')
			return
		var held = game.pack.held()
		var issue = game.pack.exchange({},output)
		if issue:
			ui.error(issue)
			return
		if held != game.pack.held(): game.equip_slot(game.pack.current)
		selected.clear()
		ui.tell('已领取 %d 种物品' % output.size())
	elif not selected.erase(id): selected[id] = AMOUNT
	ui.refresh_menu()
