"""Interior kits. All positions are in metres relative to a floor's entrance."""
from geometry import box, collider, puff, rings


def fixture(x,y,z,w,d,h,color):
    box(x,y,z,w,d,h,color)
    collider(x,y,z,w,d,h)


def market_room(plan,kind,trim,door_x):
    for u,v,z in pendants(plan):
        box(u,v,z+.38,.032,.032,.76,'ink')
        box(u,v,z,1.43,.35,.1,'ivory')
    if plan.grid is not None:
        return
    for floor in range(1,plan.floors):
        base=floor*plan.storey
        for v in (2.65,6.9):
            fixture(1.73,v,base+.39,1.62,.92,.78,'wood')
            for s in (-1,1):
                fixture(1.73,v+s*.83,base+.24,1.37,.48,.48,trim)
                if kind in (0,3):
                    rings(1.73,v+s*.23,[(base+.78,.16,.16),(base+.88,.2,.2)],'ivory')
                else:
                    for j in range(3):
                        box(1.73+s*.4,v,base+.82+j*.078,.47,.31,.075,('ivory','pine','red')[(j+floor)%3])
    box(door_x,.7,.008,1.91,1,.012,trim)
    for side in (-1,1):
        box(door_x,.7+side*.39,.016,1.83,.045,.006,'cream')
    fixture(1.49,4.1,.46,2.38,.78,.92,'wood')
    box(1.49,4.1,.946,2.45,.87,.08,'cream')
    box(1.49,3.694,.62,2.26,.035,.32,trim)
    box(.94,4,1.1,.53,.38,.24,'slate')
    box(.94,4.08,1.29,.37,.14,.2,'ivory')
    box(.94,3.999,1.29,.29,.03,.12,'ink')
    # Wall display, trim and framed menu behind the till.
    fixture(1.51,9.89,1.14,2.46,.5,2.28,'beam')
    for row in range(3):
        z=.76+row*.48
        box(1.51,9.59,z,2.42,.25,.065,'cedar')
        for col in range(7):
            x=.55+col*.315
            color=('ivory','blue','clay','pine','gold','cream')[(col+row*3+kind)%6]
            if kind in (0,3,6):
                rings(x,9.57,[(z+.032,.094,.094),(z+.27,.094,.094),(z+.32,.046,.046),(z+.4,.046,.046)],
                      'ivory' if kind==6 else color,6)
                box(x,9.483,z+.17,.1,.022,.09,trim)
            elif kind==4:
                puff(x,9.57,z+.15,.15,.127,.126,'clay' if col%3 else 'gold')
            else:
                box(x,9.57,z+.2,.26,.18,.34,color)
                box(x,9.47,z+.28,.22,.022,.022,'ivory')
    box(1.68,5.46,1.86,1.75,.14,1.36,'beam')
    box(1.68,5.36,1.86,1.57,.07,1.2,'pine')
    for row in range(5):
        box(1.49,5.31,1.47+.19*row,.76+.17*(row%2),.02,.041,'ivory')
        box(2.19,5.31,1.47+.19*row,.18,.02,.041,'gold')
    fixture(1.68,5.46,.58,.12,.12,1.16,'wood')
    collider(1.68,5.46,1.86,1.75,.14,1.36)
    if kind in (0,3):
        fixture(1.51,7.21,.39,1.48,.92,.78,'wood')
        box(1.51,7.21,.8,1.56,.98,.085,'cream')
        for s in (-1,1):
            fixture(1.51,7.21+s*.93,.24,1.36,.56,.48,trim)
            rings(1.51+s*.49,7.21,[(.845,.19,.19),(.877,.216,.216)],'ivory')
            rings(1.51+s*.32,7.52,[(.84,.077,.077),(.99,.089,.089)],trim)
    elif kind==2:
        box(2.66,7.41,1.64,.1,2.27,2.6,'blueCloth')
        fixture(2.09,7.41,.24,.53,.53,.48,'wood')
        for s in (-1,1):
            fixture(.5,7.41+s*.42,.57,.07,.08,1.14,'steel')
        box(.5,7.41,1.31,.34,.93,.42,'ink')
        box(.72,7.41,1.31,.15,.33,.33,'steel')
        box(.81,7.41,1.31,.06,.23,.23,'glass')
    else:
        fixture(1.53,7.26,.43,2.03,1.06,.86,'wood')
        box(1.53,7.26,.89,2.13,1.16,.08,'glint' if kind==5 else 'cream')
        for i in range(3):
            for j in range(3):
                x,y=.89+i*.64,6.93+j*.33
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


def stall_goods(kind,trim):
    fixture(0,1.09,.51,3.91,.28,1.02,'wood')
    fixture(0,-.69,.46,3.86,.91,.92,'cedar')
    box(0,-.69,.91,4,.99,.088,'wood')
    box(0,-1.16,.6,3.84,.045,.44,trim)
    box(0,-1.19,.47,3.84,.015,.044,'ivory')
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


def pendants(plan):
    for floor in range(plan.floors):
        for v in (2.9,plan.depth-3.1):
            yield -plan.stair_side*.95,v,(floor+1)*plan.storey-.76


def street_rooms(plan,x,y,side,kind):
    for u,v,z in pendants(plan):
        box(x+u,y+side*v,z+.38,.028,.028,.76,'ink')
        rings(x+u,y+side*v,[(z,.36,.36),(z+.24,.11,.11)],'brass')
        puff(x+u,y+side*v,z,.17,.17,.1,'white')
    if plan.grid is not None:
        return
    for floor in range(plan.floors):
        theme = kind if not floor or kind=='books' and floor%2==0 else 'home' if floor%2 else 'study'
        furnish(x,y,side,floor*plan.storey,plan.width,theme,floor)


def furnish(x,y,side,base,width,kind,floor):
    # Keep the entrance and stair return clear. Mirror the room, not the furniture scale.
    def item(u,v,z,w,d,h,color,solid=False):
        box(x+u,y+side*v,base+z,w,d,h,color)
        if solid:
            collider(x+u,y+side*v,base+z,w,d,h)

    def table(u,v,w,d,z):
        item(u,v,z,w,d,.12,'wood')
        collider(x+u,y+side*v,base+z/2,w,d,z)
        for i in (-1,1):
            for j in (-1,1):
                item(u+i*(w/2-.1),v+j*(d/2-.1),z/2,.105,.105,z,'beam')

    def shelves(v):
        u=-width/2+.56
        item(u,v,1.03,.7,3.18,2.06,'beam',True)
        for row in range(4):
            z=.26+row*.46
            item(u+.4,v,z,.24,3.12,.075,'cedar')
            for j in range(10):
                color=('red','cream','pine','gold','blue','mint')[(row*3+j+floor)%6]
                height=.23+.035*((row+j)%4) if kind=='books' else .24
                item(u+.41,v-1.35+j*.3,z+.05+height/2,.2,.23,height,color)
                item(u+.52,v-1.35+j*.3,z+.16,.023,.22,.047,'white')

    if kind in ('market','books','study'):
        shelves(3.2)
        if kind!='study':
            shelves(7.6)
        table(-.88,5.2,2.3,.89,.89)
        if not floor:
            item(-.21,5.23,1.1,.56,.47,.32,'stone')
            item(-.21,4.99,1.16,.39,.035,.13,'ink')
            for i in range(5):
                item(-1.8+i*.24,5.02,1.06,.17,.22,.19,'gold' if i%2 else 'red')
        else:
            item(-1,5.16,.98,.65,.42,.04,'ivory')
            item(-1,5.92,.26,.6,.55,.52,'wood',True)
            item(-1,6.17,.78,.6,.065,.56,'beam')
    elif kind=='studio':
        item(-1.4,8.4,1.31,3.52,.11,2.59,'blueCloth',True)
        item(-1.52,7,.53,.75,.65,1.06,'wood',True)
        for u in (-2.88,-.18):
            item(u,5.98,.91,.08,.08,1.82,'steel',True)
            puff(x+u,y+side*5.98,base+1.98,.52,.25,.51,'chalk')
        table(-1.52,3.75,.75,.56,1.16)
        item(-1.52,3.75,1.38,.56,.33,.37,'ink')
        item(-1.52,4.01,1.38,.28,.24,.24,'slate')
    elif kind=='cafe':
        for v in (2.6,5.45,8.3):
            table(-1.88,v,1.65,1.03,.74)
            for j in (-1,1):
                item(-1.88,v+j*.78,.27,1.56,.41,.54,'clay',True)
                rings(x-1.88,y+side*(v+j*.25),[(base+.81,.12,.12),(base+.91,.18,.18)],'white')
            item(-2.48,v,.95,.11,.11,.28,'red')
    else:
        for j in range(3):
            item(-1.48,3.75+j*1.61,.02,3.22,1.6,.03,'grass')
            item(-1.48,3.75+j*1.61,.041,3.13,1.51,.018,'cream')
        table(-1.48,5.36,1.91,1.13,.41)
        for j in (-1,1):
            item(-1.48,5.36+j*.98,.13,.64,.68,.13,'blueCloth' if floor<2 else 'redCloth')
        puff(x-1.48,y+side*5.36,base+.58,.19,.16,.15,'pine')
        item(-2.1,8.91,.58,1.61,.78,1.16,'wood',True)
        for j in range(3):
            item(-2.1,8.5,.24+j*.34,1.46,.06,.27,'cedar')
            item(-2.1,8.45,.24+j*.34,.13,.04,.05,'brass')
