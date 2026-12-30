extends RefCounted

# Dorsal views, noses to the right. Each silhouette is drawn across the stream
# rather than billboarded; the tail and trailing fins flex around a fixed head.
const SHAPES = {
	'岩鱼':['      rssrr','s   rcccccclr','ssrclclclccc#r','scccsccscscsccr','ssrcccsccclc#r','s   rssccssr','       sr'],
	'山女鱼':['      sssr','s    rcclcccr','ssrrccscscccl#r','sccpappapappcccr','ssrrccscscccl#r','s    rccsccsr','       rrs'],
	'香鱼':['        ss','s    rccllcccr',' scrllcclccac#r','  scscccccccaacr',' scrccsccssac#r','s    rcssccsr','        ss'],
	'河虾':['           p  p',' pp       pp p','  cscsccllcc#ppp','pprlclcllcccclppp','  scscscccss#ppp',' pp   ppp pp p','           p  p'],
	'鲤鱼':['          sr','s       rccsr    s','ss   rssccccllr s',' cssrclclclcccc#r','  sccscscscscccccr',' cssrclclclcccc#r','ss   rsscccsssr s','s       rsssr    s','          sr'],
	'鲫鱼':['       rrs','s    rcllccl','ss  rcccccccr',' scrclclclcc#r','  sccscscsccclr',' scrclclclcc#r','ss  rcccscccr','s    rsscccs','       rss'],
	'鳗鱼':['            sr','       rsscccclllr','  rrrsccccllccccc#r','rrccccclcccccscssccr','  rrrssccscssccsc#r','       rsssssssssr','            sr'],
	'锦鲤':['         ww','w      wwccww','ww   wwcccccwww',' wwccwwwccwwcc#w','  wcccwwwwwcccccw',' wwccwwcwwwwcc#w','ww   wccwwwswww','w      wwwssw','         ww'],
	'御神锦鲤':['        a ww   w','ww    aawwwww w',' ww  awccwwwccww','  wwwwwwccwwwcc#w','   wcccwwcccwwwwwc','  wwwwwccwwwwcc#w',' ww  awccwwccwww','ww    aawwwww w','        a ww   w'],
	'泥鳅':['           s    r','s    rssccscllr',' srrccsccsccc#cr','  cccsccsccsccclrr',' srrccsccsccc#cr','s    rssccscsss','           s    r'],
	'小鱼':['s    cc',' scrcllc#','  ccccsccl',' scrccsc#','s    cc'],
	'田螺':['    rrr','  rrlccr   s',' rllrrcsr s','rlcrcscscr','rccrsccscrs',' rssrrrsr s','  rssssr   s','    rr'],
	'灵鱼':['w        c   w',' cc      wc w','   cc  cwwcc',' cwwcccwcwwccw','    cwwwwccww#c','  cccwwcwwwwwccw','    cwwwwccww#c',' cwwcccwcwwccw','   cc  cwwcc',' cc      wc w','w        c   w'],
	'月光鱼':['   w      w','  ww    cwwww',' wc   cccwwwww','wwc  cwwcccwwwc','wcccwwcccsccww#w','wcccwwcccsccwwwcw','wcccwwcccsccww#w','wwc  cwwcccwwwc',' wc   cccwwwww','  ww    cwwww','   w      w']
}
var frames := {}

func sheet(id: String,pigment: String) -> Texture2D:
	if id in frames: return frames[id]
	var c = Color(pigment)
	var palette = {'c':c,'w':Color('f8efd5'),'s':c.lerp(Color('403c5c'),.48),'r':c.lerp(Color('30334b'),.69),'l':c.lerp(Color('ffefba'),.55),'#':Color('28263a'),'a':Color('eeb44b'),'p':Color('d68370')}
	var school = Image.create(24*8,16,false,Image.FORMAT_RGBA8)
	var rows = SHAPES[id]
	var length = 0
	for row in rows: length = maxi(length,row.length())
	for f in 8:
		for j in rows.size():
			var row: String = rows[j]
			for i in row.length():
				if row[i]==' ': continue
				var stroke = maxf(0.,1.-float(i)/(length*.75))
				var amplitude = 3 if id in ['鳗鱼','泥鳅'] else 2
				var bend = roundi(sin(f*PI/4.-i*.45)*stroke*amplitude) if id!='田螺' else 0
				school.set_pixel(f*24+(24-length)/2+i,(16-rows.size())/2+j+bend,palette[row[i]])
	frames[id] = ImageTexture.create_from_image(school)
	return frames[id]
