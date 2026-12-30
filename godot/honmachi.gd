extends RefCounted

const Rail = preload('res://station_yard.gd')
const River = preload('res://honmachi_river.gd')
const Yard = preload('res://estate_yard.gd')
const Plan = preload('res://estate_plan.gd')
const TRACKS = Rect2(Plan.TOWN.position,Vector2(Plan.TOWN.size.x,11))
const FIELD = Rect2(-122,-33,18,12)
const STREETS = [Rect2(-124,-4,108,9),Rect2(-80,-29,10,25),Rect2(-80,5,10,7),
	Rect2(-88,-39,26,10),Rect2(-105,-36,17,6),Rect2(-62,-36,46,6),
	Rect2(-101,-18,21,6),Rect2(-70,-18,54,6),Rect2(-122,-37,17,4),
	Rect2(-104,-30,3,11),Rect2(-122,-9,25,5),Rect2(-98,-37,4,1),Rect2(-56,-37,4,1),
	Rect2(-36,-12,6,8),Rect2(-115,5,8,7),Rect2(-32,5,6,7),
	Rect2(-79,28,8,20),Rect2(-97,39,18,6),Rect2(-71,39,54,6),Rect2(-30,28,2,11)]
const LAMPS = [Vector2(-121,-3),Vector2(-110,-3),Vector2(-97,-3),Vector2(-81,-3),Vector2(-68,-3),Vector2(-48.5,-3),Vector2(-35,-3),Vector2(-21,-3),Vector2(-79,-20),Vector2(-71,-12),Vector2(-106,-35),Vector2(-42,-32),Vector2(-78,42),Vector2(-37,42)]
const TREES = [Vector2(-121,-35),Vector2(-109,-35),Vector2(-103,-21),Vector2(-87,-29),Vector2(-63,-29),Vector2(-59,-37),Vector2(-45,-37),Vector2(-20,-34),Vector2(-20,-10),Vector2(-119,7),Vector2(-103,7),Vector2(-96,7),Vector2(-87,7),Vector2(-65,7),Vector2(-58,7),Vector2(-51,7),Vector2(-44,7),Vector2(-23,7),Vector2(-96,46),Vector2(-81,46),Vector2(-70,46),Vector2(-37,46)]
static var SIGHTS = {'高校球场':Vector2(-118,-27),'通学车棚':Vector2(-101,-29),'返却箱':Vector2(-95,-35),'本町路牌':Vector2(-69,4.6),'河堤长椅':Vector2(-95,9.8)}
static var NOTES = {'高校球场':'白灰线还没画完，球门柱上贴着一张油印纸：雨天改在二楼教室开会。','通学车棚':'最后一辆车的后架夹着旧英语课本。书脊上写着「三年二组」。','返却箱':'闭馆后请从这里还书。录音带请交回二楼阅览室，别忘了倒回开头。','本町路牌':'北往鸣坂站，南往河堤公园。去旧商街请在全局地图选择传送。','河堤长椅':'长椅背面刻着三座桥，最西边的那座旁边，还有一只小小的蜻蜓。'}
static var BLOCKS = [TRACKS,Rect2(-103.4,-31.8,4.8,2.4),Rect2(-95.6,-36.3,1.2,.8),Rect2(-69.3,3.7,.6,.6),Rect2(-96.1,8.7,2.2,.8)]
static var cells = {}

static func _static_init():
	for part in [Rail,River]:
		SIGHTS.merge(part.SIGHTS)
		NOTES.merge(part.NOTES)
		BLOCKS.append_array(part.BLOCKS)
	for p in LAMPS: BLOCKS.append(Rect2(p,Vector2.ZERO).grow(.24))
	for p in TREES: BLOCKS.append(Rect2(p,Vector2.ZERO).grow(.32))
	for x in [-120,-106]: BLOCKS.append(Rect2(x-.2,-29.3,.4,4.6))
	for lot in Plan.lots():
		if lot.section != Plan.HONMACHI or lot.kind != 'villa': continue
		for side in [-1,1]:
			var p = lot.center+lot.facing*6.2+Vector2(side*2.8,0)
			BLOCKS.append(Rect2(p-Vector2(1.62,.18),Vector2(3.24,.36)))
	for r in BLOCKS:
		for x in range(floori(r.position.x/8),ceili(r.end.x/8)):
			for z in range(floori(r.position.y/8),ceili(r.end.y/8)):
				var key = Vector2i(x,z)
				if not cells.has(key): cells[key] = []
				cells[key].append(r)

static func blocked(p: Vector2) -> bool:
	var key = Vector2i((p/8).floor())
	if key in cells:
		for r in cells[key]:
			if r.has_point(p): return true
	return false

static func surface(p: Vector2) -> String:
	if p.y >= 12 and p.y < 28: return 'wood' if p.y >= 16 and p.y < 24 and absf(p.x+75)>5 else 'stone'
	for r in STREETS:
		if r.has_point(p): return 'stone'
	return 'dirt' if FIELD.has_point(p) or p.y > 28 and p.x < -98 else 'grass'

static func draw(a):
	for i in STREETS.size():
		var road = STREETS[i]
		a._street_surface(road,.025 if i < 9 else .02,false)
	for lot in Plan.lots():
		if lot.section != Plan.HONMACHI or lot.kind != 'villa': continue
		var p = lot.center+lot.facing*7
		a._street_surface(Rect2(p-Vector2(1,2),Vector2(2,4)),.016,false)
		for side in [-1,1]:
			var x = p.x+side*2.8
			for k in 5: a.box(x+(k-2)*.64,.135,p.y-lot.facing.y*.8,.62,.25,.23,'898783')
			a.wildflowers(x,p.y)
	for i in LAMPS.size():
		var p = LAMPS[i]
		Yard._lamp(a,p.x,p.y,'%02d' % (i+1))
	for i in TREES.size():
		var p = TREES[i]
		a.tree(p.x,p.y,3.7+i%4*.44,i%3==0 or p.y==7)
		a.wildflowers(p.x+.47,p.y)
	for i in 27:
		a.tree(-122+i*4,50+i%3,5+i%4,i%7==0)
	for i in 22:
		if i < 6 or i > 13: a.tree(-14,-46+i*4.5,4.3+i%3,i%7==0)
	a.finish()
	_high_school(a)
	Yard._shelter(a,-101,-30.6)
	Yard._bench(a,-95,9.1)
	a.box(-95,.62,-35.9,1.12,1.19,.71,'4e7875')
	a.box(-95,.97,-35.53,.87,.13,.036,'263847')
	a.box(-95,.111,-35.9,1.17,.163,.77,'394f53')
	a.box(-95,1.247,-35.9,1.19,.08,.79,'304955')
	a.box(-95,1.087,-35.495,.971,.06,.15,'89a49a')
	a.box(-95,1.051,-35.461,.817,.022,.039,'fff0b832')
	a.box(-95,.391,-35.532,.932,.37,.046,'36585b')
	a.box(-95,.391,-35.505,.871,.31,.023,'618881')
	a.box(-94.663,.456,-35.479,.059,.066,.033,'c8ac6e')
	for side in [-1,1]:
		a.box(-95+side*.474,.323,-35.473,.039,.139,.057,'bfbdac')
	a.sign_text('本の返却',Vector3(-95,.69,-35.51),.17)
	a.box(-69,1.41,4,.12,2.78,.12,'4c5355')
	a.box(-69,.188,4,.354,.32,.353,'83837e')
	for y in [.51,.77]: a.box(-69,y,4,.135,.108,.135,'efb451')
	a.box(-69,2.86,4,2.46,.082,.412,'394859')
	for side in [-1,1]:
		a.box(-69+side*.784,2.368,3.893,.072,.898,.064,'748789')
		a.box(-69,2.801,4+side*.149,2.22,.039,.07,'fff3c526')
	for i in 2:
		var y = 2.6-i*.46
		a.box(-69,y,4,2.32,.43,.15,'245375')
		a.sign_text(['↑  鳴坂駅','↓  河堤公園'][i],Vector3(-69,y,4.081),.231)
	# Continue the station approach across the boulevard without raised kerbs.
	for i in 10: a.box(-75,.035,-3.53+i*.884,4.64,.014,.391,'e3dac4')
	for side in [-1,1]:
		a.box(-75+side*3.2,.035,.5,.212,.014,8.53,'e3dac4')
		for j in 8: a.box(-76.75+j*.5,.035,.5+side*4.83,.48,.014,.41,'d5a649')
	for i in int(Plan.TOWN.size.x)-2:
		var x = Plan.TOWN.position.x+.5+i
		if absf(x+75)<5: continue
		a.box(x,.033,-1.49,.99,.012,.18,'444750')
		for j in 8: a.box(x-.438+j*.125,.042,-1.49,.074,.01,.165,'818483')
		if i%4==0: a.box(x,.033,-2.18,3.98,.012,.18,'ca9f48')
	a.finish()
	Rail.draw(a)
	a.finish()
	River.draw(a)
	a.finish()

static func _high_school(a):
	var c = FIELD.get_center()
	a.box(c.x,.001,c.y,FIELD.size.x,.035,FIELD.size.y,'b49874')
	for side in [-1,1]:
		a.box(c.x,.023,c.y+side*5,14,.008,.08,'eee3ce')
		var x = c.x+side*7
		a.box(x,.024,c.y,.08,.008,10,'eee3ce')
		a.box(x,2.1,c.y,.093,.093,4.24,'ede6d1')
		for z in [c.y-2.1,c.y+2.1]:
			a.box(x,1.06,z,.09,2.1,.09,'ece2c9')
			a.box(x,.115,z,.24,.183,.245,'756a60')
			for y in [.38,1.83]: a.box(x,y,z,.102,.117,.102,'984333')
		a.box(x,.075,c.y,.081,.091,4.2,'c2bdad')
		a.box(x,1.387,c.y+2.1,.34,.432,.122,'e7d6ac')
		for i in 4: a.box(x,1.516-i*.073,c.y+2.17,.251,.021,.024,'974234' if not i else '685949')
		for j in 20: a.box(x,1.06,c.y-2+j*.21,.012,2.04,.012,'a1b4ad')
		for j in 10: a.box(x,.15+j*.2,c.y,.012,.012,4.16,'a1b4ad')
	a.box(c.x,.025,c.y,.076,.008,10,'eee3ce')
	for i in 40:
		var v = Vector2.from_angle(i*TAU/40)*2
		var w = Vector2.from_angle((i+1)*TAU/40)*2
		Yard._beam(a,Vector3(v.x+c.x,.026,v.y+c.y),Vector3(w.x+c.x,.026,w.y+c.y),.012,'efe3d5',.08)
