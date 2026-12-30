extends RefCounted

const Pixels = preload('res://pixels.gd')
const Looks = preload('res://looks.gd')
const COLORS = {'旧公会堂':'53647a','朝雾长屋':'845846','参道市集':'437668','松风旅舍':'624f70'}
const PEOPLE = {'梢':[3,4],'澄江':[2,3],'晴人':[3,2],'琴':[1,9],'旅人0':[1,5],'旅人1':[2,7]}
var faces := {}

func _portrait(a,who,x,y,z):
	if not who in faces:
		var look = Looks.preset(PEOPLE[who][0])
		look.coat = PEOPLE[who][1]
		look.cut = PEOPLE.keys().find(who)
		faces[who] = Pixels.new(look).frame(0,0,'')
	var actor = a.sprite(faces[who],Vector3(x,y,z),Pixels.PIXEL_SIZE*.86)
	actor.offset.y = actor.texture.get_height()*.5

func site(a,k,y,id,opened,crowd,festival):
	var x = k.x
	var z = k.z
	a.box(x,y-.09,z,2.85,.48,1,'796b60')
	for dx in [-1.3,1.3]:
		a.box(x+dx,y+1.02,z,.14,2.1,.98,'75432c')
	if not opened:
		for i in 3: a.box(x,y+.3+.41*i,z+.42,2.94,.14,.1,'d6aa67')
		a.sign_text('施工中',Vector3(x,y+1.1,z+.48),.16)
		return
	var color = COLORS[id]
	a.box(x,y+1,z,2.55,1.84,.91,'ead9ac')
	for dx in [-.87,.87]:
		a.box(x+dx,y+1.08,z+.48,.68,.85,.06,'875d42')
		for i in 3:
			a.box(x+dx+(i-1)*.2,y+1.07,z+.52,.15,.68,.04,'ffd884' if crowd else '90b4ba')
	a.box(x,y+.83,z+.49,.78,1.53,.09,'5e4032')
	for i in 4:
		a.box(x,y+2+.13*i,z,2.97,.16,1.47-i*.34,color)
		a.box(x+(i-1.5)*.19,y+1.22,z+.56,.17,.55,.04,color)
	a.box(x,y+1.8,z+.56,1.56,.36,.1,'563b30')
	a.sign_text(id,Vector3(x,y+1.8,z+.62),.22)
	if id=='参道市集':
		for i in 7: a.box(x+(i-3)*.39,y+1.58,z+.7,.39,.1,.56,color if i%2==0 else 'fff1d3')
	if festival:
		for dx in [-1.29,1.29]:
			a.box(x+dx,y+1.59,z+.72,.27,.47,.22,'e64c37')
			a.box(x+dx,y+1.6,z+.72,.28,.09,.23,'ffd675')
	for i in crowd.size(): _portrait(a,crowd[i],x+(-.87 if i==0 else .87),y+.06,z+1)
