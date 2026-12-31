extends 'res://animal_canvas.gd'

const BUG = {'蜜蜂':'efaa28','蝴蝶':'e98273','蜻蜓':'d9543c','蝉':'85714d','萤火虫':'ecff85','蚯蚓':'df9275','独角仙':'784534','瓢虫':'d94935','蟋蟀':'977041','灵火':'76ffff'}
const GLASS = Color('a4caca')
const BODIES = {
	'蜜蜂':['  # #',' ####','#lccs#','#c##s#','#lccs#',' ####','  ##','  #'],
	'蝴蝶':['#   #',' # #','  #',' #r#',' #s#',' #s#','  #','  #'],
	'蜻蜓':[' ## ##','#llcll#','#cc#cc#',' ##c##','  rcr','  rlr','  rcr','  rsr','   c','   s','   c','   s','   c','   s','   #'],
	'蝉':[' #     #','#l#####l#','##ccccc##',' rllcccr',' rcssssr','  rcccr','  rsssr','   rcr','   ###'],
	'独角仙':['   # #','   #s#','    #','   rc#','   rc#','  #rsr#',' #lcccs#',' #cccss#',' #######','rlcc#ccsr','rlcc#ccs#','rlcc#css#','rccc#css#',' rss#ss#','  #####'],
	'瓢虫':['  ###',' #w#w#','rll#ccr','rlc#cc#','rc##c##','rcc#cs#','r#c##s#',' rsss#','  ###'],
	'蟋蟀':[' #   #','  # #',' #lcs#',' #ccs#',' rlcsr',' rlcsr','  rcs#','  rss#','   rs#','    #'],
	'萤火虫':['  # #','  ###',' #ppp#',' #r#r#',' #s#s#',' #aaa#','  waw','   w']
}
var kind: String
var c: Color
var view: int
var glow: Image

func _init(name: String,other: bool):
	kind = name
	c = Color(BUG[name])
	if kind in ['灵火','萤火虫']:
		glow = Image.create(64,48,false,Image.FORMAT_RGBA8)
		for i in range(-11,12):
			for j in range(-11,12):
				var k = maxf(0.,1.-Vector2(i,j).length()/11.)
				glow.set_pixel(32+i,36+j,Color(c,k*k*.72))
	elif other: c = c.lerp(Color('a8e7df'),.43)

# The specimen sheet faces up. Turn the complete pattern, including the legs,
# around its thorax without filtering or changing the ground anchor.
func _print(x: int,y: int,rows: Array,dye: Color,accent: Color,d := 1):
	var inks = {'#':INK,'r':edge(dye),'l':light(dye),'s':shade(dye),'c':dye,'a':accent,'w':IVORY,'p':ROSE}
	var cy = 36 if kind in ['灵火','萤火虫'] else (39 if kind in ['瓢虫','蚯蚓','蟋蟀','独角仙'] else 35)
	for i in rows.size():
		var row: String = rows[i]
		for j in row.length():
			if row[j]==' ': continue
			var u = x+d*j
			var v = y+i
			var dye_pixel = inks[row[j]]
			match view:
				0: bar(32-u,cy-v,1,dye_pixel)
				1: bar(32+u,cy+v,1,dye_pixel)
				2: bar(32-v,cy+u,1,dye_pixel)

func frame(direction: int,step: int,state: String) -> Texture2D:
	view = 1 if kind=='灵火' else direction
	var pollen = kind=='蜜蜂' and state=='返巢'
	var key = Vector3i(view,step,int(pollen))
	if frames.has(key): return frames[key]
	begin()
	var beat = WAVE[step]
	var flap = absi(beat)
	if glow:
		image.blit_rect(glow,Rect2i(21,25,23,23),Vector2i(21,25))
		var gleam = Color('f8ffd8')
		if kind=='灵火':
			_print(-1+beat,-8,['  c',' cc',' sc','cs'],c,gleam)
			_print(-4,-5,['     c','   cc  c','  scc cc',' sccccc',' scccccs','sccaacccs','sccaawacs',' sccaacs','  scccs','   sss'],c,gleam)
			bar(26,34+beat,1,IVORY)
		else:
			for d in [-1,1]: _print(d,-1,['ssl',' ss'],GLASS,c,d)
			_print(-3,-4,BODIES[kind],c,gleam if beat>0 else shade(c))
		return finish(key)
	if kind=='蚯蚓':
		for i in 11:
			var u = WAVE[(i+step)%8]
			_print(u-1,i-5,['rls' if i in [1,4,5,9] else 'rcs'],c,c)
		return finish(key)
	for d in [-1,1]:
		var march = int(beat*d>0)
		match kind:
			'蝴蝶':
				if flap==0:
					_print(d,-8,['      ####','   ###www#','  #llcc##','#llccc#c#','#lcc##cc#','#cc#ccs#','#s#ccs#','##sss#','#ccsa#','#lcaa#','#ccss#',' #ss#',' ## #'],c,Color('efc65b'),d)
				elif flap==1: _print(d,-8,['    ##','  ##w#',' #llc#','#lccc#','#lc#s#','#c#cs#','##ss#','#aa#','#ccs#',' #s#','  #'],c,IVORY,d)
				else: _print(d,-8,['  #',' #w#',' #c#','#lc#','#cs#','#cs#','#s#','#a#','#s#',' #'],c,IVORY,d)
			'蜜蜂':
				_print(d*2,-5+flap,['  rr',' rlcr','rlccr','rcssr',' rr'] if flap<2 else [' rr','rllr',' rsr'],GLASS,c,d)
				if pollen: _print(d*3,1,['aa','aa'],c,IVORY,d)
			'蜻蜓':
				_print(d,-3-flap,['   rrrrrrrr',' rllcllcccs#','rcssssrrr','rrr'],GLASS,c,d)
				_print(d,-1+flap,['rrrr',' sllcccccr','   rsssssr'],GLASS,c,d)
			'蝉': _print(d*2,-2+march,['rr','rlr','rclr','rccsr',' rccsr',' rscsr','  rcsr','   rsr','    r'],Color('879c8b'),c,d)
			'蟋蟀':
				_print(d,-8,['   #','  #',' #','#'],c,c,d)
				_print(d*2,-2+march,['  rr',' rlc#','rlc#','rs# #','#   #','     ##'],c,c,d)
			'独角仙','瓢虫':
				for i in 3: _print(d*2,-3+i*3+march,['   #','###'],c,c,d)
	var rows = BODIES[kind]
	var center = 4 if kind=='独角仙' else rows[0].length()/2
	_print(-center,-rows.size()/2,rows,c,GLASS)
	return finish(key)
