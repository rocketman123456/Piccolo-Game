extends RefCounted

const Windows = preload('res://shop_windows.gd')
enum { MEALS, FARM, CRAFT, TOOLS, FISH, CLOTHING, TEA, SERVICE }
const INK = [['a43e2c','80392d'],['397449','647730'],['a26531','914467'],['425063','615044'],
	['1c6487','227577'],['764986','475290'],['af495e','7a5539'],['346373','4d5378']]
const LIGHT = ['ffba69','c9f878','ffdd89','ffc047','78e7ff','ffc7ea','ffbcac','a3e7fc']
const DYES = ['d65743','efae43','83af58','5095af','a879a7','ebab83']

static func ink(stall):
	return INK[stall.group][stall.title.hash()%2]

static func furnish(home,group):
	match group:
		MEALS, TEA:
			home.put(home.STOVE,5,1)
			home.put(home.FRIDGE,16,1)
			home.put(home.CHAIR,2,8)
			home.put(home.TABLE,1,10)
			home.put(home.CHAIR,2,13,0,2)
		FARM, FISH:
			home.put(home.FRIDGE,5,1)
			home.put(home.PLANTER if group == FARM else home.FRIDGE,15,1)
			home.put(home.TABLE,1,8)
			home.put(home.TABLE,1,12)
		CRAFT, TOOLS:
			home.put(home.CABINET,5,1)
			home.put(home.BOOKCASE,15,1)
			home.put(home.TABLE,1,8)
			home.put(home.BENCH,1,12,0,2)
		CLOTHING, SERVICE:
			home.put(home.CABINET,5,1)
			home.put(home.BENCH,14,1)
			home.put(home.SCREEN if group == CLOTHING else home.SOFA,1,8,0,3)
			home.put(home.LAMP,1,15)

# One shallow lightbox in front of the parapet. The end badges reuse the
# window silhouettes, leaving the centre clear for the original nameplate.
static func sign(a,group,h,trim,tube):
	var width = 4.18+.16*(group%4)
	a.box(0,h+.175,.592,width,.486,.46,'38424a')
	a.box(0,h+.175,.838,width-.068,.422,.04,trim+'88')
	a.box(0,h+.387,.861,width-.068,.029,.034,tube)
	for side in [-1,1]:
		var x = side*(width*.5-.29)
		a.box(x,h+.175,.868,.391,.369,.025,'33333d')
		product(a,group,x,h+.054,.975,group)

# A single folded hood and two panes per bay, in the same rain and glass
# batches as the other shops. Goods sit behind the outer pane.
static func window(a,home,item,axes,stall,side,trim,tube):
	var sill = item.sill*home.CELL
	var h = item.panes*home.CELL
	var w = a.width
	var top = sill+h
	var panes = Windows.batch(a,home.glazing,2)
	Windows.pane(panes,0,axes,0,sill+h*.5,.362,w-.04,h-.05)
	Windows.pane(panes,1,axes,0,(top-home.DECK)*.5,.958,w+.33,top+home.DECK,true)
	for s in [-1,1]: a.box(s*(w*.5-.023),sill+h*.5,.128,.046,h,.49,trim)
	a.box(0,top+.105,.504,w+.33,.086,.89,trim)
	a.box(0,top+.043,.922,w+.33,.086,.057,trim)
	a.box(0,top+.025,.953,w+.29,.024,.009,tube)
	a.box(0,top,.132,w,.069,.49,'594639')
	a.box(0,top-.042,.269,w-.086,.018,.054,'fff1c119')
	var seed = stall.item.hash()+int(side>0)*2
	for row in 2:
		var y = sill+row*h*.45
		a.box(0,y,.158,w-.05,.056,.393,'c69562')
		_stock(a,stall.group,y+.028,.173,seed+row)

static func display(a,stall,item,shelf):
	var trim = ink(stall)
	var seed = stall.item.hash()+item.rect.position.y
	if shelf:
		a.box(0,.8,-.216,.973,1.6,.053,'644638')
		for s in [-1,1]: a.box(s*.47,.8,0,.05,1.6,.48,trim)
		for row in 4:
			var y = .139+row*.374
			a.box(0,y,0,.9,.05,.464,'c79361')
			_stock(a,stall.group,y+.025,.036,seed+row)
		a.box(0,1.625,0,.99,.057,.49,trim)
	else:
		a.box(0,.262,0,.908,.524,.637,trim)
		a.box(0,.551,0,.985,.054,.729,'d4ad79')
		_stock(a,stall.group,.578,0,seed)

static func _stock(a,group,y,z,seed):
	for i in 3: product(a,group,(i-1)*.29,y,z,seed+i)

# Each sample fits a 28 cm bay and uses only the building's box batch.
static func product(a,group,x,y,z,seed):
	var dye = DYES[seed%DYES.size()]
	match group:
		MEALS: # Lacquer bowl, rice and garnish
			a.box(x,y+.049,z,.184,.098,.163,'ae3928')
			a.box(x,y+.112,z,.252,.04,.215,'352b32')
			a.box(x,y+.155,z,.204,.05,.173,'ffedc0')
			a.box(x,y+.196,z,.094,.034,.098,'e27634' if seed%2 else '799942')
		FARM:
			a.box(x,y+.046,z,.22,.092,.201,'b47642')
			a.box(x,y+.151,z,.178,.121,.166,dye)
			a.box(x+.034,y+.233,z,.092,.046,.075,'83b344')
		CRAFT: # Glazed jars
			a.box(x,y+.082,z,.193,.164,.181,dye)
			a.box(x,y+.193,z,.109,.058,.109,'fff1ca')
			a.box(x,y+.23,z,.141,.024,.136,dye)
		TOOLS:
			a.box(x,y+.101,z,.052,.202,.055,'da974d')
			a.box(x,y+.205,z,.222,.093,.104,'@afbfc5')
			a.box(x-.101,y+.205,z,.043,.112,.116,'@728797')
		FISH:
			a.box(x,y+.037,z,.264,.074,.199,'b3e4ee')
			a.box(x-.031,y+.126,z,.188,.106,.107,'559bbb' if seed%2 else 'ee9678')
			a.box(x+.094,y+.126,z,.063,.146,.08,'427896')
			a.box(x-.083,y+.139,z+.058,.024,.024,.013,'26303b')
		CLOTHING:
			a.box(x,y+.115,z,.166,.23,.103,dye)
			a.box(x,y+.18,z,.266,.09,.099,dye)
			a.box(x,y+.216,z+.054,.075,.032,.013,'fff0bd')
		TEA:
			a.box(x,y+.093,z,.154,.186,.15,dye)
			a.box(x,y+.196,z,.181,.026,.177,'fff3d8')
			a.box(x+.034,y+.239,z,.019,.061,.019,'d74d45')
		SERVICE: # Bound job folders
			a.box(x,y+.113,z,.21,.226,.157,dye)
			a.box(x,y+.187,z+.082,.161,.045,.01,'fff4cc')
			a.box(x,y+.089,z+.085,.112,.033,.021,'433b43')
