extends RefCounted

# Each page is rebuilt on return: the current region determines which actions exist.
var town

func _init(scene):
	town = scene

func open():
	var pages = {'地图与出行':maps}
	var w = town.wild
	if w:
		pages['随身背包'] = w.ui.inventory.bind(w)
		if not town.mystery: pages['采集与营造'] = field
		pages['经营与神社实习场'] = w.trials.directory.bind(w)
	pages['委托与日程' if w else '调查与日程'] = agenda
	pages['系统设置'] = system
	if town.development: pages['调试台'] = town.development.menu.bind(town)
	town.menu('鸣坂手帐',pages,open)

func maps():
	var options = {'本地地图　·　步行导航':town.atlas.open}
	if not town.precinct.other: options['全局大地图　·　切换地区'] = town.travel.open
	if town.precinct.active: options['快速路引'] = town.precinct.travel.bind(town)
	if town.minimap.route: options['停止导航　·　'+town.minimap.target] = town.minimap.stop
	town.menu('地图与出行',options,maps)

func field():
	var w = town.wild
	if w.build.upstairs(w):
		town.menu('二楼 · 下楼后可管理田地与牧场',{'制作、加工与料理':w.forge.menu.bind(w),'建造与蓝图':w.build.menu.bind(w)},field)
		return
	town.menu('采集与营造',{
		'拾取、采矿与挖掘':w.mines.menu.bind(w), '树木、野草与农田':w.flora.menu.bind(w),
		'动物、牧场与昆虫':w.beasts.menu.bind(w), '水系、灌溉与捕鱼':w.water.menu.bind(w),
		'制作、加工与料理':w.forge.menu.bind(w), '建造与蓝图':w.build.menu.bind(w)},field)

func agenda():
	var w = town.wild
	var options = {}
	if w:
		options['街坊委托、祭典与商店价目'] = w.market.board.bind(w)
		if town.mystery:
			var shop = w.market.shop_name(w)
			if shop: options[shop+'　·　交易'] = w.market.shop.bind(w)
	options['调查手册　·　失约'] = town.story.notebook.bind(town)
	if town.mystery:
		options['奈绪日历'] = calendar
		options['等待下一时段'] = town.key.bind(KEY_T)
	else: options['日历、等待与睡眠'] = town.calendar_menu
	town.menu('委托与日程' if w else '调查与日程',options,agenda)

func calendar():
	town.commands.suspend()
	town.key(KEY_J)

func system():
	var options = {}
	if town.persistence: options['保存与读取'] = town.save_menu
	options['画质设置'] = town.quality_menu
	options['开启配乐' if town.music.muted else '关闭配乐'] = toggle_music
	if town.street_visit:
		options['恢复晴天' if town.night_rain else '预览雨夜'] = town.toggle_night_rain
		options['返回春日手帐'] = town._switch_scene.bind('res://town.tscn')
	town.menu('系统设置',options,system)

func toggle_music():
	town.music.toggle()
	system()
