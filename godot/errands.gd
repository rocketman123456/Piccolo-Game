extends RefCounted

const OFFERS = {'麦子':['软吐司',120],'茂叔':['蜜柑',80],'美晴':['洗烘衬衫',200],'自动贩卖机':['热咖啡',110]}
var cash := 600
var bought := []
var delivered := false

func snapshot():
	return {cash=cash,bought=bought.duplicate(),delivered=delivered}

func restore(data):
	cash = data.get('cash',600)
	bought = data.get('bought',[]).duplicate()
	delivered = data.get('delivered',false)

func morning(allowance = true):
	if allowance: cash += 300
	bought.clear()
	delivered = false

func status(w = null):
	var hint = '去麦穗面包房买软吐司'
	if delivered: hint = '今天的面包已送到'
	elif (w.count('面包') if w else '软吐司' in bought): hint = '把吐司送到一号楼前的千代婆婆手里'
	elif w and '软吐司' in bought: hint = '今天吐司已售完，也可自己烤面包送去一号楼'
	return '零花钱  ¥%d\n%s' % [cash,hint]

func trade(who: String,town = null) -> String:
	var w = town.wild if town else null
	if w and (not town.mystery or w.other or town.story.target(town.player) != who): return '请走到对方面前再交易。'
	if who == '千代婆婆':
		if delivered: return '今天已经送过了。明早再来吧。'
		if w:
			if not w.take('面包'): return '请带一份面包。可以自己烤，也可以去麦穗面包房找麦子。'
		elif '软吐司' not in bought: return '去麦穗面包房，问麦子买一份软吐司吧。'
		delivered = true
		cash += 200
		if w: w.market.record(w,'送面包',200)
		return '千代婆婆收下了吐司，塞给你 200 日元。'
	var offer = OFFERS[who]
	if offer[0] in bought: return '今天已经买过了，明天再来吧。'
	if cash < offer[1]: return '零钱不够。去商店街卖点山货吧。' if w else '零钱不够。明早能领到 300 日元。'
	cash -= offer[1]
	bought.append(offer[0])
	if w:
		w.market.record(w,offer[0],-offer[1])
		match who:
			'麦子':
				w.give('面包')
				return '软吐司放入背包 · 面包 ×1，可食用或送去一号楼。'
			'茂叔':
				w.food = minf(100,w.food+25)
				return '吃下蜜柑 · 饱食 %d / 100' % w.food
			'美晴':
				w.effect('保暖',360)
				return '换上烘干的衬衫 · 保暖 6 小时'
			'自动贩卖机':
				w.energy = minf(100,w.energy+30)
				return '喝下热咖啡 · 体力 %d / 100' % w.energy
	return {'麦子':'软吐司装进纸袋，趁热送去一号楼吧。','美晴':'衬衫洗好烘干了，袖口还有肥皂香。','茂叔':'剥开一颗蜜柑，酸得眯起了眼。','自动贩卖机':'咔嗒。握着刚掉下来的咖啡，手心暖了。'}[who]

func visit(town,who: String):
	var actions = {}
	var label = '送软吐司　·　跑腿费 ¥200' if who == '千代婆婆' else '%s　·　¥%d' % OFFERS[who]
	if town.wild:
		label += '　·　'+{'麦子':'面包 ×1','千代婆婆':'背包面包 %d' % town.wild.count('面包'),'茂叔':'饱食 +25','美晴':'保暖 6 小时','自动贩卖机':'体力 +30'}[who]
	actions[label] = trade.bind(who,town)
	actions['查看售货机' if who == '自动贩卖机' else '闲聊'] = town.converse.bind(who) if town.wild else town.story.open.bind(who)
	actions['离开'] = Callable()
	town.menu('%s　·　零钱 ¥%d' % [who,cash],actions,visit.bind(town,who))
