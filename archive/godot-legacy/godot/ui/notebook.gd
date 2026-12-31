extends RefCounted

# Each page is rebuilt on return: the current region determines which actions exist.
var town

func _init(scene):
	town = scene

func open():
	var w = town.wild
	var pages = {'今日':today,'地图':maps,'委托':agenda}
	if w:
		pages['制作'] = craft
		pages['经营'] = business
		pages['图鉴'] = collection
	pages['系统设置'] = system
	town.menu('鸣坂手帐',pages,open)
	var region = '里世界' if town.precinct.other else town.travel.REGIONS[town.travel.current()]
	var minute = town.street_time()
	town.commands.feedback.text = '%s　%02d:%02d　%s　·　%s' % [region,minute/60,minute%60,town.weather(town.today()),'前往 '+town.minimap.target if town.minimap.route else '明天'+town.weather(town.today()+1)]

func today():
	var w = town.wild
	if not w:
		town.life.planner.menu(town)
		return
	var options = {'随身背包　·　%d 种物品'%w.items.size():w.ui.inventory.bind(w)}
	if town.mystery:
		var shop = w.market.shop_name(w)
		if shop: options[shop+'　·　交易'] = w.market.shop.bind(w)
		options['调查手册　·　'+town.story.objective()] = town.story.notebook.bind(town)
		options['奈绪日历'] = calendar
		options['等待下一时段'] = town.key.bind(KEY_T)
	else:
		options['日历与休息　·　明天'+town.weather(w.days+1)] = town.calendar_menu
		options['进食与使用'] = w.forge._meals.bind(w)
		if not town.precinct.inside and not w.build.upstairs(w):
			options['农田播种与树木'] = w.flora.menu.bind(w)
			options['牧场动物与昆虫'] = w.beasts.menu.bind(w)
			options['水利灌溉与捕鱼'] = w.water.menu.bind(w)
			options['采矿挖掘与矿点导航'] = w.mines.menu.bind(w)
			options['田间巡查与设备状态'] = w.trials.survey.bind(w)
	town.menu('今日　·　体力 %d　饱食 %d　¥%d'%[w.energy,w.food,town.story.errands.cash],options,today)

func craft():
	var w = town.wild
	var options = {}
	if town.mystery:
		options['住宅平面图　·　北山试建场'] = housing
		options['前往北山　·　制作与建造'] = town.travel.go.bind(0)
	else:
		options['现在可做'] = w.forge._list.bind(w,'现在可做')
		options['制作、加工与料理'] = w.forge.menu.bind(w)
		options['工具制作与修理'] = w.forge._tools.bind(w)
		options['住宅平面图与设施'] = w.build.menu.bind(w)
		if not town.precinct.inside:
			options['工坊排程与仓储物流　·　加工中 %d 处'%w.forge.data.size()] = w.forge.logistics.bind(w)
	options['物品用途与快捷栏'] = w.ui._category.bind(w)
	town.menu('制作　·　'+('手持 '+w.held if w.held else '空手'),options,craft)

func business():
	var w = town.wild
	var options = {'直卖所与店铺':w.market.business.bind(w),'出货箱　·　午夜结算':w.market._goods.bind(w,null),
		'七日供货订单':w.market._orders.bind(w),'日账　·　顾客与收支':w.market._ledger.bind(w,false),
		'月账　·　收支汇总':w.market._ledger.bind(w,true),'居民与公共建设':w.village.menu.bind(w)}
	town.menu('经营　·　钱包 ¥%d'%town.story.errands.cash,options,business)

func collection():
	var w = town.wild
	var options = {'物品用途与快捷栏':w.ui._category.bind(w),'山林手册　·　采集与耕作':w.flora._guide.bind(w),
		'山川鱼谱　·　已捕 %d 种'%w.water.data.record.size():w.water._guide.bind(w),
		'采掘笔记　·　已发现 %d 种'%w.mines.data.seen.size():w.mines._notes.bind(w)}
	if not town.mystery and not town.precinct.inside and not w.build.upstairs(w):
		options['昆虫箱与图鉴　·　已捕 %d 种'%w.beasts.data.album.size()] = w.beasts._album.bind(w)
	town.menu('图鉴　·　已知物品 %d 种'%w.known.size(),options,collection)

func maps():
	var options = {'本地地图　·　步行导航':town.atlas.open}
	if not town.precinct.other: options['全局大地图　·　切换地区'] = town.travel.open
	if town.precinct.active: options['快速路引'] = town.precinct.travel.bind(town)
	var w = town.wild
	if w:
		options['经营与神社实习场'] = w.trials.directory.bind(w)
		var site = w.trials.at(w)
		if site: options['现场　·　'+site] = w.trials.menu.bind(w)
	if town.minimap.route: options['停止导航　·　'+town.minimap.target] = town.minimap.stop
	town.menu('地图与出行',options,maps)

func housing():
	town.menu('北山建房　·　到场打开住宅平面图',{'前往北山房屋试建场':_yard,'取消':Callable()})

func _yard():
	town.travel.go(0)
	town.minimap.guide('房屋试建场',town.wild.build.ENTRY)

func agenda():
	var w = town.wild
	var options = {}
	if w:
		options['街坊委托、祭典与商店价目'] = w.market.board.bind(w)
		if town.mystery:
			var shop = w.market.shop_name(w)
			if shop: options[shop+'　·　交易'] = w.market.shop.bind(w)
	options['调查手册　·　'+town.story.objective()] = town.story.notebook.bind(town)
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
	if town.mystery and town.wild:
		options['恢复实际天气' if town.night_rain else '预览雨夜'] = town.toggle_night_rain
	if town.development: options['调试台'] = town.development.menu.bind(town)
	town.menu('系统设置',options,system)

func toggle_music():
	town.music.toggle()
	system()
