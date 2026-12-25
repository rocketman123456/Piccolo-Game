"""Standalone market square. Uses the district's baked palette, rig and light swatches."""
from math import cos, sin, pi
from random import Random
from character_asset import component, url
from geometry import box, collider, drape, puff, rings, sway, transform, vec


# Sign, awning, vendor, pitch. Local front is -Y, like the character rig.
GOODS = [
    ('鳴坂商店','greenCloth','果蔬','今天的蜜柑很甜，挑沉一点的，汁水多。'),
    ('魚屋','blueCloth','鲜鱼','这筐竹荚鱼刚从港口送来，烤的时候撒一点盐就够了。'),
    ('パン','brownCloth','面包','红豆面包还有一炉，等会儿就能闻到香味。'),
    ('ラムネ','redCloth','汽水','拇指按着瓶口，等气泡消下去再松手。'),
    ('氷','blueCloth','刨冰','西瓜味还是蜜瓜味？两种糖浆都要也行。'),
    ('牛乳','greenCloth','牛奶','空瓶放到右手边的木箱里，我给你退押金。'),
]
COLUMNS = (3, 8, 13, 21, 26, 31)
ROWS = (3.6, 10.7, 17.8, -3.6, -10.7, -17.8)
STRINGS = (2, 8, 14, 20, 26, 32)


def stall(kind):
    sign,trim,_,_ = GOODS[kind]
    # Booth opens at both sides behind the counter. The back bench closes the rear.
    for side in (-1,1):
        for y in (-1.04,1.04):
            box(side*1.94,y,1.36,.11,.11,2.72,'beam')
            collider(side*1.94,y,1.36,.11,.11,2.72)
        box(0,side*1.04,2.52,4.05,.11,.13,'wood')
        box(side*1.94,0,2.52,.1,2.42,.11,'wood')
    box(0,1.09,.51,3.91,.28,1.02,'wood')
    collider(0,1.09,.51,3.91,.28,1.02)
    box(0,1.06,1.96,3.78,.06,1.02,trim)
    box(0,-.69,.45,3.86,.91,.9,'cedar')
    collider(0,-.69,.46,3.86,.91,.92)
    box(0,-.69,.91,4,.99,.088,'wood')
    box(0,-1.16,.6,3.84,.045,.44,trim)
    box(0,-1.19,.47,3.84,.015,.044,'ivory')
    for i in range(11):
        x = (i-5)*.4
        cloth = 'whiteCloth' if i%2 else trim
        for side in (-1,1):
            box(x,side*.77,2.84,.4,1.63,.088,cloth,-side*.32)
            box(x,side*1.54,2.44,.397,.045,.32,cloth,wind=drape(2.60,.32,.042))
    box(0,-1.59,2.52,1.81,.09,.57,'beam')
    box(0,-1.646,2.52,1.72,.03,.49,sign)
    for side in (-1,1):
        x=side*1.68
        box(x,-1.33,2.31,.032,.032,.53,'ink')
        rings(x,-1.33,[(1.82,.11,.11),(1.94,.17,.17),(2.16,.17,.17),(2.28,.11,.11)],'red' if side<0 else 'cream')
        for z in (1.82,2.28):
            box(x,-1.33,z,.22,.22,.055,'ink')
    for i,x in enumerate((-1.24,0,1.24)):
        box(x,-.69,.98,1.14,.82,.08,'cream')
        for side in (-1,1):
            box(x+side*.55,-.69,1.065,.045,.78,.14,'cedar')
        for j in range(3):
            y=-.95+j*.26
            if kind==1:
                box(x,y,1.1,.68,.16,.13,'glint')
                box(x-.39,y,1.1,.15,.24,.07,'slate')
                box(x+.26,y,1.175,.05,.05,.022,'ink')
            elif kind==2:
                rings(x,y,[(1.01,.47,.107),(1.13,.47,.11),(1.19,.39,.071)],'clay' if i==1 else 'gold')
                for k in (-1,0,1):
                    box(x+k*.21,y,1.19,.039,.125,.012,'cream')
            else:
                for k in (-1,0,1):
                    a=x+.32*k
                    if kind==0:
                        puff(a,y,1.13,.15,.133,.141,('red','gold','lime')[i])
                        box(a+.033,y,1.27,.095,.055,.025,'leaf')
                    elif kind==4:
                        rings(a,y,[(1.01,.065,.065),(1.14,.127,.127)],'ivory')
                        puff(a,y,1.18,.112,.11,.11,('pink','lime','sky')[i])
                    else:
                        c='ivory' if kind==5 else ('glass','mint','blue')[i]
                        rings(a,y,[(1.02,.088,.088),(1.26,.088,.088),(1.34,.045,.045),(1.41,.045,.045)],c,6)
                        box(a,y,1.42,.099,.097,.035,('red','gold','blue')[i])
                        box(a,y-.086,1.16,.11,.013,.094,'chalk')
        box(x,-1.24,.79,.38,.035,.225,'ivory')
        for k in range(i+1):
            box(x-.1+.084*k,-1.261,.79,.043,.008,.1,'red')


def square(rng):
    box(17,0,-.18,48,48,.36,'stone')
    collider(17,0,-.53,48,48,1)
    for i in range(1,24):
        box(-7+i*2,0,.001,.018,48,.002,'slate')
        box(17,-24+i*2,.002,48,.018,.002,'slate')
    for side in (-1,1):
        for y in ROWS[:3]:
            box(17,side*(y-1.52),.006,38,.115,.008,'cream')
        # Continue through the gates to a short paved lane, bounded by the next shop row.
        x=17+side*26
        box(x,0,-.18,4,12,.36,'stone')
        collider(x,0,-.53,4,12,1)
        for edge in (-1,1):
            box(x,edge*3.72,.005,4,.12,.01,'cream')
        for i in range(1,4):
            box(17+side*(24+i),0,.002,.025,12,.004,'slate')
    for i in range(18):
        a=i*pi/9
        puff(17+61*cos(a),61*sin(a),0,21,20,rng.uniform(10,22),'hill' if i%2 else 'far')


SHOPS = [('喫茶','brownCloth','cream'),('本屋','greenCloth','chalk'),('松田写真館','blueCloth','mint'),
         ('潮風食堂','redCloth','cream'),('パン','brownCloth','mint'),('魚屋','blueCloth','chalk'),
         ('牛乳','greenCloth','cream'),('鳴坂商店','redCloth','chalk')]


DEPTH = 5.8
DOOR_X = 1.23
SHOP_NAMES = ('Cafe','Bookshop','Photo studio','Diner','Bakery','Fishmonger','Dairy','General store')


def fixture(x,y,z,w,d,h,color):
    box(x,y,z,w,d,h,color)
    collider(x,y,z,w,d,h)


def interior(kind,wall,trim):
    # The right-hand passage connects the entrance to the rear counter in every layout.
    box(0,DEPTH/2,-.09,6,DEPTH,.18,'cedar' if kind not in (2,5,6) else 'stone')
    # Same 3 cm capsule clearance as the square: no invisible step at the threshold.
    collider(0,DEPTH/2,-.53,6,DEPTH,1)
    for i in range(1,12):
        box(0,.48*i,.001,5.8,.012,.002,'wood' if kind not in (2,5,6) else 'slate')
    for s in (-1,1):
        fixture(s*2.92,DEPTH/2,1.61,.16,DEPTH,3.22,wall)
        box(s*2.81,DEPTH/2,.45,.08,DEPTH,.9,'wood')
        box(s*2.78,DEPTH/2,.91,.11,DEPTH,.09,'beam')
        box(s*1.32,2.92,3.06,2.18,.35,.1,'ivory')
    fixture(0,DEPTH-.1,1.61,5.68,.2,3.22,wall)
    fixture(0,DEPTH/2,3.22,6,DEPTH,.18,'cream')
    box(DOOR_X,.7,.008,1.91,1,.012,trim)
    for side in (-1,1):
        box(DOOR_X,.7+side*.39,.016,1.83,.045,.006,'cream')
    fixture(-.34,4.1,.46,3.72,.78,.92,'wood')
    box(-.34,4.1,.946,3.85,.87,.08,'cream')
    box(-.34,3.694,.62,3.52,.035,.32,trim)
    box(.94,4,1.1,.53,.38,.24,'slate')
    box(.94,4.08,1.29,.37,.14,.2,'ivory')
    box(.94,3.999,1.29,.29,.03,.12,'ink')
    # Wall display, trim and framed menu behind the till.
    fixture(-.94,5.32,1.14,3.39,.5,2.28,'beam')
    for row in range(3):
        z=.76+row*.48
        box(-.94,5.02,z,3.34,.25,.065,'cedar')
        for col in range(10):
            x=-2.36+col*.315
            color=('ivory','blue','clay','pine','gold','cream')[(col+row*3+kind)%6]
            if kind in (0,3,6):
                rings(x,5,[(z+.032,.094,.094),(z+.27,.094,.094),(z+.32,.046,.046),(z+.4,.046,.046)],
                      'ivory' if kind==6 else color,6)
                box(x,4.913,z+.17,.1,.022,.09,trim)
            elif kind==4:
                puff(x,5,z+.15,.15,.127,.126,'clay' if col%3 else 'gold')
            else:
                box(x,5,z+.2,.26,.18,.34,color)
                box(x,4.9,z+.28,.22,.022,.022,'ivory')
    box(1.68,5.46,1.86,1.75,.14,1.36,'beam')
    box(1.68,5.36,1.86,1.57,.07,1.2,'pine')
    for row in range(5):
        box(1.49,5.31,1.47+.19*row,.76+.17*(row%2),.02,.041,'ivory')
        box(2.19,5.31,1.47+.19*row,.18,.02,.041,'gold')
    if kind in (0,3):
        fixture(-1.37,2.21,.39,1.48,.92,.78,'wood')
        box(-1.37,2.21,.8,1.56,.98,.085,'cream')
        for s in (-1,1):
            x=-1.37+s*1.06
            fixture(x,2.21,.24,.45,.56,.48,trim)
            box(x+s*.194,2.21,.7,.09,.56,.52,'beam')
            rings(-1.37+s*.49,2.21,[(.845,.19,.19),(.877,.216,.216)],'ivory')
            rings(-1.37+s*.32,2.52,[(.84,.077,.077),(.99,.089,.089)],trim)
    elif kind==2:
        box(-2.74,2.41,1.64,.1,2.27,2.6,'blueCloth')
        fixture(-2.09,2.41,.24,.53,.53,.48,'wood')
        for s in (-1,1):
            fixture(-.5,2.41+s*.42,.57,.07,.08,1.14,'steel')
        box(-.5,2.41,1.31,.34,.93,.42,'ink')
        box(-.72,2.41,1.31,.15,.33,.33,'steel')
        box(-.81,2.41,1.31,.06,.23,.23,'glass')
    else:
        fixture(-1.27,2.26,.43,2.03,1.06,.86,'wood')
        box(-1.27,2.26,.89,2.13,1.16,.08,'glint' if kind==5 else 'cream')
        for i in range(3):
            for j in range(3):
                x,y=-1.91+i*.64,1.93+j*.33
                if kind==5:
                    box(x,y,1,.42,.16,.13,'slate')
                    box(x-.23,y,1,.11,.24,.08,'glass')
                    box(x+.13,y,1.071,.04,.04,.025,'ink')
                elif kind==4:
                    rings(x,y,[(.93,.22,.12),(1.03,.27,.13),(1.11,.19,.08)],'gold')
                elif kind==6:
                    for s in (-1,1):
                        rings(x+s*.13,y,[(.93,.1,.1),(1.22,.1,.1),(1.31,.055,.055)],'ivory')
                        box(x+s*.13,y,1.32,.12,.12,.04,'red')
                else:
                    for layer in range(2+(i+j)%2):
                        box(x,y,.973+layer*.085,.43,.27,.083,'ivory')
                        box(x,y,1.012+layer*.085,.45,.29,.018,('red','blue','pine')[(i+layer)%3])


def shop(kind,lit,glazing):
    # Local storefront at y=0, with a recessed display and sliding entrance facing -Y.
    sign,trim,wall=SHOPS[kind]
    h=(5.9,6.6,7.1,6.2)[kind%4]
    if lit:
        box(2.37,-.84,2.51,.62,.035,1.92,sign)
        for s in (-1,1):
            box(s*1.32,2.92,3,2.18,.35,.025,'lamp')
        box(-1.31,.46,2.31,2.71,.12,.05,'paper')
        if kind%3:
            box(-1.34,.045,4.89,2.12,.02,1.39,'distant')
        box(-.33,-.7,2.74,3.62,.12,.06,'lamp')
        return
    interior(kind,wall,trim)
    box(0,DEPTH/2+.12,(h+3.3)/2,6,DEPTH-.24,h-3.3,wall)
    fixture(0,.12,2.81,6,.24,.84,wall)
    fixture(2.635,.12,1.2,.73,.24,2.4,wall)
    collider(-1.405,.31,1.195,3.19,.62,2.39)
    box(-1.405,.12,.285,3.19,.24,.57,'wood')
    for x in (-2.91,.12,2.34,2.91):
        box(x,.08,1.8,.14,.25,3.6,'beam')
    glazing(-1.4,.055,1.48,2.99,1.83,.09,4,'wood')
    # Leave the view through the window open above the low display.
    for j in range(2):
        z=.62+j*.73
        box(-1.4,.39,z,2.93,.42,.1,'wood')
        for i in range(8):
            x=-2.73+i*.38
            color=('clay','cream','pine','gold','blue','ivory','red')[(i+j*3+kind)%7]
            if kind in (0,5,6):
                rings(x,.38,[(z+.05,.12,.12),(z+.31,.12,.12),(z+.4,.06,.06),(z+.48,.06,.06)],color,6)
            elif kind==4:
                puff(x,.38,z+.18,.18,.14,.14,'gold' if i%2 else 'clay')
            else:
                height=.21+((i+kind+j)%4)*.065
                box(x,.38,z+.05+height/2,.31,.22,height,color)
                box(x,.26,z+.17,.17,.02,.07,'ivory')
    box(2.37,-.75,2.51,.73,.12,2.05,'beam')
    box(2.37,-.82,2.51,.62,.02,1.92,sign)
    box(2.37,-.36,3.48,.13,1.04,.14,'wood')
    for i in range(9):
        x=-2.54+i*.55
        cloth=trim if kind%2 or i%2==0 else 'whiteCloth'
        box(x,-.46,3.06,.55,1.63,.09,cloth,.28)
        box(x,-1.23,2.68,.545,.045,.34,cloth,wind=drape(2.85,.34,.032))
        box(x,-1.26,2.55,.54,.01,.036,'cream')
    for x in (-1.34,1.34):
        box(x,.21,4.89,2.35,.35,1.65,'beam')
        box(x,.07,4.89,2.12,.035,1.39,'glass' if kind%2 else 'glint')
        for dx in (-.53,0,.53):
            box(x+dx,0,4.89,.057,.09,1.45,'wood')
        box(x,-.01,5.21,2.19,.11,.065,'wood')
        box(x,-.05,4.05,2.46,.45,.11,'slate')
    box(0,.13,3.75,6,.62,.19,'wood')
    box(0,2.58,h,6,6.5,.22,'tile')
    box(0,2.58,h+.23,5.94,5.9,.24,'slate')
    if kind%2:
        box(-1.45,1.85,h+.78,1.91,1.37,.94,'stone')
        for i in range(5):
            box(-1.45,1.15,h+.48+i*.136,1.6,.06,.062,'dark')


def gate(east,lit):
    # Across the entrance: a broad central arch and two narrow side bays.
    for side in (-1,1):
        for offset in (2.03,3.58):
            x=side*offset
            if not lit:
                box(x,0,4.38,.07,.07,.67,'ink')
                for z in (3.29,4.12):
                    box(x,0,z,.44,.44,.105,'brass')
            r=.361 if lit else .35
            color=('paper' if east else 'lantern') if lit else ('cream' if east else 'red')
            rings(x,0,[(3.34,.23,.23),(3.51,r,r),(3.92,r,r),(4.07,.23,.23)],color,12)
    if lit:
        if not east:
            for side in (-1,1):
                box(0,side*1.33,5.42,.78,.03,2.12,'鳴坂商店')
        return
    for side in (-1,1):
        for offset in (2.82,4.31):
            x=side*offset
            box(x,0,.32,.76,.84,.64,'slate')
            box(x,0,2.82,.45,.52,4.62,'red')
            collider(x,0,2.59,.76,.84,5.18)
            for z in (.69,1.01,4.14,4.41):
                box(x,0,z,.53,.59,.123,'brass' if z in (.69,4.14) else 'beam')
            for i in range(3):
                box(x,0,4.92+i*.18,.72+i*.29,.81+i*.35,.18,'red' if i%2 else 'wood')
        box(side*4.73,0,5.79,1.14,2.43,.29,'tile')
        box(side*5.19,0,6.01,.29,2.45,.21,'slate')
    for z,w,d,h,c in [(4.64,9.66,.45,.32,'red'),(4.81,9.74,.52,.075,'gold'),
                      (5.37,9.94,.78,.21,'red'),(5.53,10.37,1.66,.16,'beam'),
                      (5.72,10.1,2.35,.23,'tile'),(5.96,9.27,1.63,.29,'slate'),
                      (6.16,8.64,.8,.17,'tile')]:
        box(0,0,z,w,d,h,c)
    for i in range(-9,10):
        box(i*.5,0,5.42,.125,2.03,.16,'cedar')
    if east:
        box(0,0,6.85,2.58,1.44,2.7,'beam')
        box(0,0,8.26,3.19,2.03,.32,'tile')
        box(0,0,8.52,2.64,1.55,.22,'slate')
        for side in (-1,1):
            box(0,side*.75,6.88,2.19,.12,2.19,'ivory')
            for i in range(12):
                box(.91*cos(i*pi/6),side*.83,6.88+.91*sin(i*pi/6),.103,.04,.103,'ink')
            box(0,side*.86,7.23,.076,.044,.71,'ink')
            box(side*.26,side*.86,6.88,.56,.05,.083,'ink')
    else:
        for side in (-1,1):
            box(0,side*1.22,5.42,.95,.12,2.31,'brass')
            box(0,side*1.3,5.42,.78,.03,2.12,'鳴坂商店')


def festival(lit):
    for x in STRINGS:
        for i in range(-14,15):
            # Keep a clear sightline down the central aisle to both gate signs.
            y=i*1.5
            z=4.31+.004*y*y
            if not lit:
                box(x,y,z,.035,1.53,.036,'ink',.008*y)
            if i == 0:
                continue
            if not lit:
                box(x,y,z-.13,.025,.025,.27,'beam')
                for end in (-1,1):
                    box(x,y,z-.39+end*.218,.25,.25,.053,'beam')
            c=('lantern' if i%2 else 'paper') if lit else ('red' if i%2 else 'cream')
            r=.173 if lit else .16
            rings(x,y,[(z-.59,r*.68,r*.68),(z-.5,r,r),(z-.28,r,r),(z-.19,r*.68,r*.68)],c)
        if not lit:
            for side in (-1,1):
                box(x,side*21.85,3.17,.16,.16,6.34,'wood')
                collider(x,side*21.85,3.17,.16,.16,6.34)
    if lit:
        for y in ROWS:
            side=1 if y>0 else -1
            for x in COLUMNS:
                for end in (-1,1):
                    rings(x+1.68*end,y-side*1.33,[(1.84,.13,.13),(1.94,.18,.18),(2.16,.18,.18),
                          (2.26,.13,.13)],'lantern' if end*side<0 else 'paper')


def bake_market(root,save,asset,glazing):
    rng=Random(19960406)
    objects=[]
    areas=[['square',-7,-24,41,24]]
    triggers=[]

    def instance(name,model,x=0,y=0,yaw=0,scale=1):
        pose=transform(x,y,0)
        pose['rotation'].update(w=cos(yaw/2),z=sin(yaw/2))
        pose['scale']=vec(scale,scale,scale)
        objects.append(dict(name=name,definition=url+model+'.object.json',
                            instanced_components=[component('Transform',transform=pose)]))

    instance('Ritsu','Ritsu',yaw=pi/2)
    square(rng)
    asset('MarketSquare')
    instance('MarketSquare','MarketSquare')
    for kind in range(len(SHOPS)):
        for lit in (False,True):
            shop(kind,lit,glazing)
            asset(f'MarketShop{kind}' + ('Lights' if lit else ''))

    def place(name,model,x,y,yaw):
        instance(name,model,x,y,yaw)
        instance(name+'Lights',model+'Lights',x,y,yaw)

    def storefront(name,kind,x,y,yaw):
        place(name,f'MarketShop{kind}',x,y,yaw)
        c,s=round(cos(yaw)),round(sin(yaw))
        def at(u,v):
            return x+c*u-s*v,y+s*u+c*v
        ax,ay=at(-3,0)
        bx,by=at(3,DEPTH)
        areas.append(['shop',min(ax,bx),min(ay,by),max(ax,bx),max(ay,by)])
        door=name+'Door'
        dx,dy=at(DOOR_X,-.19)
        instance(door,'SlidingDoor',dx,dy,yaw)
        title=SHOP_NAMES[kind]
        triggers.append(dict(center=vec(dx,dy,0),radius=1.95,target=door,offset=vec(-2.14*c,-2.14*s,0),
                             duration=.52,prompt='Open  /  '+title,reverse_prompt='Close  /  '+title,
                             clearance=vec(3.55,.49,2.4) if c else vec(.49,3.55,2.4),
                             blocked_prompt='Step clear of the doorway'))
        lx,ly=at(.45,2.55)
        objects.append(dict(name=name+'Lamp',definition=url+'Lamp.object.json',instanced_components=[
            component('Transform',transform=transform(lx,ly,2.87)),
            component('PointLight',flux=vec(438,317,202),cast_shadows=False)]))

    for side in (-1,1):
        for i in range(8):
            storefront(f'Arcade{side}_{i}',(i+side)%8,-4+6*i,side*24,0 if side>0 else pi)
        yaw=-side*pi/2
        for i,y in enumerate((-21,-15,-9,-3,3,9,15,21)):
            x=17+side*(28 if abs(y)==3 else 24)
            storefront(f'Lane{side}_{i}',(3*i+side)%8,x,y,yaw)
        areas.append(['square',17+side*26-2,-6,17+side*26+2,6])
        name='MarketGateEast' if side>0 else 'MarketGateWest'
        for lit in (False,True):
            gate(side>0,lit)
            asset(name+('Lights' if lit else ''))
        place(name,name,17+side*22,0,yaw)
    for kind in range(len(GOODS)):
        stall(kind)
        asset('MarketStall'+str(kind))
    for lit in (False,True):
        festival(lit)
        name='MarketLights' if lit else 'MarketLanterns'
        asset(name)
        instance(name,name)
    # Pair the trees with the ends of the stall rows, outside the cross aisles and hanging wires.
    for x in (-2.7,36.7):
        for y in (-18.8,-10.7,10.7,18.8):
            fixture(x,y,.23,1.48,1.48,.46,'stone')
            box(x,y,.46,1.55,1.55,.09,'wood')
            box(x,y,.52,1.3,1.3,.07,'grass')
            collider(x,y,1.99,.38,.38,3)
            areas.append(['blossom',x-.74,y-.74,x+.74,y+.74])
            wind=sway(.5,4.7,.15)
            rings(x,y,[(.51,.19,.19),(3.68,.105,.105)],'beam',wind=wind)
            for i in range(7):
                puff(x+.79*cos(i*2.4),y+.79*sin(i*2.4),2.96+i*.23,.98,.98,.91,
                     'cream' if i%3==1 else 'pink',wind=wind)
    asset('MarketBlossoms')
    instance('MarketBlossoms','MarketBlossoms')
    residents={}
    opening=dict(objective='逛逛周末集市，和摊主或街坊聊聊')
    for i,x in enumerate(STRINGS):
        objects.append(dict(name=f'AisleLight{i}',definition=url+'Lamp.object.json',instanced_components=[
            component('Transform',transform=transform(x,0,3.65)),
            component('PointLight',flux=vec(512,314,175),cast_shadows=False)]))
    merchants=('Gen','MarketApron','Ren','MarketCap','MarketBaker','MarketTea')
    for row,y in enumerate(ROWS):
        side=1 if y>0 else -1
        for col,x in enumerate(COLUMNS):
            kind=(col+row*5)%len(GOODS)
            index=row*len(COLUMNS)+col
            instance(f'Booth{index+1:02}',f'MarketStall{kind}',x,y,0 if side>0 else pi)
            areas.append(['stall',x-2,y-1.22,x+2,y+1.22])
            name=f'Vendor{index+1:02}'
            instance(name,merchants[(col+2*row)%len(merchants)],x,y+side*.35,0 if side>0 else pi)
            residents[name]=dict(label=f'{GOODS[kind][2]}摊主 · {row+1}排{col+1}号',speed=0,range=0,width=0,wait=0)
            opening[name]=dict(text=GOODS[kind][3])
            lamp=component('PointLight',flux=vec(328,190,89) if kind not in (1,4) else vec(155,226,300),cast_shadows=False)
            objects.append(dict(name=f'StallLight{index+1:02}',definition=url+'Lamp.object.json',
                                instanced_components=[component('Transform',transform=transform(x,y-side*1.56,2.19)),lamp]))
    buyers=('MarketBlue','MarketRose','Aki','MarketMint','Mio','MarketAmber','MarketPlum','MarketSky','Nao','MarketGreen')
    remarks=('转过那排蓝棚子就能看见鱼摊，早点去还能挑到大的。','我每次都和妹妹约在东边的大钟底下见面。',
             '闻到了吗？刚烤好的面包。','这些灯笼是附近的孩子们一起挂的。','今天人真多，差点就找不到回去的路了。',
             '我爸说他小时候这儿还是一块晒网的空地。','先走一圈再买吧，不然两只手都不够用。',
             '每周六我都来帮外婆买菜，她最喜欢这里的蜜柑。','汽水瓶里的弹珠，小时候我总想把它倒出来。',
             '你听，风一吹，棚子上的布就像船帆一样响。')
    for lane,center in enumerate((0,7.15,-7.15,14.25,-14.25)):
        for j in range(12):
            n=12*lane+j
            x=round(2.3+j*2.95+rng.uniform(-.5,.5),2)
            y=round(center+(-1 if j%2 else 1)*rng.uniform(.43,1.42),2)
            if n==0:
                x,y=1.73,1.02
            name=f'Shopper{n+1:02}'
            instance(name,buyers[(j+lane*3)%len(buyers)],x,y,rng.uniform(-pi,pi),round(rng.uniform(.95,1.056),3))
            residents[name]=dict(label=f'逛集市的街坊 · {n+1:02}',speed=round(rng.uniform(.71,1.32),2),
                                 range=round(min(4.8,x+3.3,37-x),2),center_y=center,width=1.69,
                                 wait=3.5 if n==0 else round(rng.uniform(.12,4.5),2))
            opening[name]=dict(text=remarks[(n*3+lane)%len(remarks)])
    exchanges=[['今天的蜜柑甜吗？','挑一个尝尝吧。','那就给我来一袋。'],
               ['这鱼是早上送来的吗？','对，都是今天的。'],
               ['还有红豆面包吗？','最后两个，刚出炉。'],
               ['汽水要冰的吗？','要两瓶冰的，谢谢！'],
               ['想吃什么味的刨冰？','西瓜味，多加点糖。'],
               ['昨天的空瓶带来了吗？','带了，放在木箱里了。']]
    chatter=[]
    for row,y in enumerate(ROWS):
        lane=(0,1,3,0,2,4)[row]
        for col,x in enumerate(COLUMNS):
            j=min(range(12),key=lambda j: abs(2.3+j*2.95-x)+(j%2 if y>0 else 1-j%2)*3)
            kind=(col+row*5)%len(GOODS)
            buyer,vendor=f'Shopper{lane*12+j+1:02}',f'Vendor{row*6+col+1:02}'
            a,b=(buyer,vendor) if kind<3 else (vendor,buyer)
            chatter.append(dict(a=a,b=b,lines=exchanges[kind]))
    story=dict(clock=dict(start='1996-04-06 16:50',seconds_per_minute=6,night_hour=20),initial='market',
               minimap='asset/maps/market.minimap.json',residents=residents,chatter=chatter,
               legacy_no_doors=True,states=dict(market=opening))
    save(root/'scripts/market_story.json',story)
    save(root/'maps/market.minimap.json',dict(areas=areas,labels=[[-3,0,'西门'],[17,0,'中央通道'],[38,0,'钟楼']]))
    for time,suffix in [('day',''),('night','_night')]:
        name='market'+suffix
        level=dict(character_name='Ritsu',gravity=vec(0,0,-15),story_url='asset/scripts/market_story.json',
                   time_of_day=time,objects=objects,triggers=triggers)
        path=f'level/{name}.level.json'
        save(root/path,level)
        save(root/f'world/{name}.world.json',dict(name='Narusaka Market '+time.title(),
             default_level_url='asset/'+path,level_urls=['asset/'+path]))
