"""Narusaka's cross streets, shrine ridge and lower fish quay."""
from math import atan2, ceil, cos, hypot, sin
from random import Random
from geometry import box, collider, drape, face, puff, rings, sway

# Record only emissive inserts; the fixtures are part of their local static blocks.
windows = []
lamps = []
# Walkable footprints in world metres, emitted alongside the matching geometry.
map_areas = []
navigation = []


def footprint(kind,x,y,w,d,*,floor=None):
    bounds=[round(x-w/2,3),round(y-d/2,3),round(x+w/2,3),round(y+d/2,3)]
    map_areas.append([kind,*bounds])
    if floor is not None:
        # Surface heights at minimum and maximum Y, including the full inclined approach.
        navigation.append([*bounds,*floor])


def lantern(x,y,z,cool=False,lit=True):
    box(x,y,z,.33,.33,.54,'ivory' if cool else 'red')
    for k in (-1,1):
        box(x,y,z+k*.29,.38,.38,.065,'beam')
    windows.append((x,y,z,.34,.34,.53,'neon' if cool else 'paper'))
    if lit:
        lamps.append((x,y,z,(99,202,286) if cool else (394,214,96)))


def facades(x,s,height,sign,kind):
    # Street-facing blinds, linen scallops, shop displays. Back windows face the ridge.
    trim = {'market':'redCloth','cafe':'blueCloth','books':'greenCloth','studio':'blueCloth'}.get(kind,'brownCloth')
    if sign:
        for i in range(15):
            a=x+(i-7)*.486
            color=trim if i%2==0 else 'whiteCloth'
            box(a,s*3.773,2.736,.484,1.15,.048,color,s*.28)
            cloth=drape(2.588,.252,.045)
            box(a,s*3.224,2.478,.484,.061,.22,color,wind=cloth)
            box(a,s*3.223,2.356,.385,.063,.04,color,wind=cloth)
        # Hinged shutter and a small menu board in the recess beside the door.
        a=x+s*1.32
        box(a,s*3.97,1.53,.48,.11,.71,'cedar')
        box(a,s*3.903,1.53,.41,.04,.63,'pine')
        for i in range(5):
            box(a,s*3.877,1.73-i*.094,.32 if i%2==0 else .23,.02,.022,'ivory' if i else 'gold')
        for j in (-1,1):
            a=x+j*2.34
            box(a,s*3.923,.88,2.15,.32,.1,'wood')
            for i in range(5):
                b=a-.75+i*.375
                if kind=='cafe':
                    rings(b,s*3.88,[(.93,.083,.083),(1.06,.12,.12)],'ivory',6)
                    box(b,s*3.88,1.067,.15,.15,.02,'wood')
                else:
                    box(b,s*3.885,1.036,.262,.156,.21+.065*(i%2),('blue','cream','gold','pine','red')[i])
                    box(b,s*3.8,1.032,.196,.018,.062,'ivory')
    else:
        # Outdoor A/C unit with a slotted grille and copper pipework.
        box(x-2.5,s*3.8,2.93,1.17,.32,.56,'chalk')
        for i in range(6):
            box(x-2.6,s*3.63,2.75+.068*i,.79,.03,.025,'slate')
        box(x-3.13,s*4.01,1.45,.065,.075,2.9,'cedar')
    if height>4:
        box(x,s*10.4,3.57,5.5,.45,.15,'beam')
        box(x,s*10.57,4.56,5.5,.05,.05,'steel')
        for k in range(5):
            box(x-1.8+k*.82,s*10.57,4.21,.64,.04,.71,('whiteCloth','mint','blueCloth')[k%3],wind=drape(4.56,.7,.16))


def rail(x1,y1,x2,y2,z,color='beam'):
    # Axis-aligned fence with solid continuous collision between the posts.
    width,depth=abs(x2-x1),abs(y2-y1)
    n=ceil((width+depth)/2)
    if not n:
        return
    x,y=(x1+x2)/2,(y1+y2)/2
    collider(x,y,z+.65,width+.12,depth+.12,1.3)
    for h in (.38,.98):
        box(x,y,z+h,width+.11,depth+.11,.083,color)
    for i in range(n+1):
        a,b=x1+(x2-x1)*i/n,y1+(y2-y1)*i/n
        box(a,b,z+.54,.145,.145,1.08,color)
        box(a,b,z+1.094,.166,.166,.043,'brass')


def junction(x,s,z):
    # Tilt about X. Offset centres along the slab normal so its TOP joins both flat decks.
    run=13.8
    angle=atan2(s*z,run)
    length=hypot(run,z)
    y=s*11.1
    def ramp(a,offset,w,h,c,solid=False):
        b=y-offset*sin(angle)
        height=z/2+offset*cos(angle)
        box(a,b,height,w,length,h,c,angle)
        if solid:
            collider(a,b,height-.03,w,length,h,angle)
    ramp(x,-.15,6,.3,'stone' if s>0 else 'road',True)
    footprint('ramp',x,y,5,run,floor=(0,z) if s>0 else (z,0))
    for edge in (-1,1):
        a=x+edge*2.76
        ramp(a,.105,.48,.21,'slate',True)
        ramp(a,1.025,.14,.115,'red' if s>0 else 'white')
        ramp(a,.52,.088,.075,'beam' if s>0 else 'steel')
        collider(a,y,z/2+.64,.26,length+.2,1.38,angle)
        ramp(a-edge*.42,.005,.106,.01,'chalk')
        for i in range(8):
            t=i/7
            box(a,s*(4.2+run*t),z*t+.535,.123,.123,1.07,'beam')
            if i in (1,6):
                box(a,s*(4.2+run*t),z*t+1.51,.106,.106,1.19,'beam')
                lantern(a,s*(4.2+run*t),z*t+2.25,s<0,edge==-1)
        # Retaining banks close the gap between the inclined path and neighbouring lots.
        a=x+edge*4
        for i in range(6):
            t=(i+.5)/6
            top=max(z*t+.45,.16)
            box(a,s*(4.2+t*run),top/2-1.35,2,run/6,top+2.7,'stone')
            box(a,s*(4.2+t*run),top+.08,2,run/6,.16,'grass')
            puff(a,s*(4.2+t*run),top+.44,.88,.93,.54,('leaf','lime','pine')[i%3],wind=sway(top+.16,.82,.105))
        collider(a,s*4.32,1,2,.26,2.6)
    for j in range(1,24):
        t=j/24
        box(x,s*(4.2+t*run),z*t+.007,4.45,.027,.008,'road' if s>0 else 'stone',angle)
    # Colour-coded gateway and a small vertical sign showing the destination.
    for edge in (-1,1):
        box(x+edge*2.77,s*4.5,1.87,.21,.21,3.74,'red' if s>0 else 'blue')
    box(x,s*4.5,3.64,6.36,.32,.26,'beam' if s>0 else 'white')
    box(x,s*4.5,3.89,6.67,.55,.25,'tile')
    box(x-2.28,s*4.5,2.83,.44,.22,1.26,'鳴坂港' if s<0 else 'pine')
    if s>0:
        for i in (-1,1):
            box(x-2.28+i*.072,s*4.36,2.81,.053,.07,.33,'gold')
        for h in (2.88,2.99):
            box(x-2.28,s*4.36,h,.31,.07,.046,'gold')


def deck(x1,x2,y1,y2,z,c):
    x,y=(x1+x2)/2,(y1+y2)/2
    w,d=x2-x1,abs(y2-y1)
    box(x,y,z-.26,w,d,.52,c)
    collider(x,y,z-.29,w,d,.52)
    footprint('ridge' if y>0 else 'quay',x,y,w,d,floor=(z,z))


def blossom(x,y,z,rng):
    box(x,y,z+.29,2.36,1.98,.58,'stone')
    footprint('blossom',x,y,2.36,1.98)
    collider(x,y,z+1.2,2.36,1.98,2.4)
    box(x,y,z+.58,2.42,2.03,.093,'grass')
    wind=sway(z+.6,5.52,.45)
    rings(x,y,[(z+.6,.27,.26),(z+3.7,.14,.15)],'beam',wind=wind)
    for i in range(9):
        a=i*2.4
        puff(x+1.43*cos(a),y+1.36*sin(a),z+3.17+i*.215,1.56,1.47,1.26,
             ('pink','cream','pink','cloud')[i%4],wind=wind)
    for i in range(32):
        box(x+rng.uniform(-2.6,2.6),y+rng.uniform(-2.4,2.4),z+.017,.083,.059,.009,'pink')


def shrine(z):
    deck(39,51,26,34,z,'stone')
    rail(39,26,39,34,z)
    rail(51,26,51,34,z)
    rail(39,34,51,34,z)
    for s in (-1,1):
        a=45+s*2.5
        rings(a,25,[(z,.24,.24),(z+4.3,.17,.17)],'red')
        collider(a,25,z+2,.48,.48,4)
        rings(a,25,[(z,.31,.31),(z+.57,.29,.29)],'ink')
        for i in range(3):
            a=45+s*4.21
            b=26+i*2.45
            box(a,b,z+.66,.33,.33,1.32,'stone')
            collider(a,b,z+.8,.55,.55,1.6)
            box(a,b,z+1.34,.68,.68,.14,'slate')
            lantern(a,b,z+1.68,False,i==1)
            rings(a,b,[(z+2,.64,.64),(z+2.34,.14,.14)],'tile',4)
    for h,w,d,c in ((3.23,6.69,.22,'red'),(4.06,7.28,.49,'red'),(4.34,7.71,.63,'ink')):
        box(45,25,z+h,w,d,.245,c)
    box(45,25,z+3.71,.69,.32,1.06,'beam')
    box(45,24.81,z+3.71,.51,.09,.87,'brass')
    windows.append((45,24.756,z+3.71,.42,.029,.78,'honey'))
    lamps.append((45,23.76,z+2.61,(264,106,48)))
    for j in range(11):
        box(42.8+j*.44,25,z+2.97,.14,.035,.35,'whiteCloth',wind=drape(z+3.145,.35,.13))
    box(45,32,z+1.39,6,3.92,2.78,'wood')
    collider(45,32,z+1.5,6,3.92,3)
    footprint('shrine',45,32,6,3.92)
    for i in range(15):
        box(42.2+i*.4,29.97,z+1.46,.105,.18,2.7,'red')
    for s in (-1,1):
        box(45,32+s*1.47,z+3.37,7.82,3.32,.35,'tile',-s*.38)
        for i in range(16):
            box(41.32+i*.49,32+s*1.47,z+3.57,.12,3.37,.11,'slate',-s*.38)
    box(45,32,z+4.13,8,.48,.44,'ink')
    box(45,29.27,z+.61,2.71,1.02,1.22,'cedar')
    collider(45,29.27,z+.61,2.71,1.02,1.22)
    for i in range(12):
        box(43.79+i*.22,29.27,z+1.24,.095,1.12,.085,'beam')
    rings(45,29.18,[(z+2,.055,.055),(z+3.16,.055,.055)],'cream')
    puff(45,29.18,z+1.96,.19,.19,.18,'brass')


def market(z):
    for i,x in enumerate((37,42,47,52,57,71,76)):
        trim=('redCloth','blueCloth','greenCloth')[i%3]
        for j in (-1,1):
            box(x+j*1.73,-24.7,z+1.28,.105,.105,2.56,'beam')
        for j in range(9):
            a=x+(j-4)*.432
            c=trim if j%2==0 else 'whiteCloth'
            box(a,-24.63,z+2.59,.431,2.29,.12,c,-.18)
            box(a,-23.51,z+2.28,.431,.09,.29,c,wind=drape(z+2.425,.29,.064))
        box(x,-24.45,z+.47,3.72,1.21,.94,'cedar')
        collider(x,-24.55,z+1.11,3.79,1.53,2.22)
        footprint('stall',x,-24.55,3.79,1.53)
        box(x,-23.825,z+.61,3.72,.08,.33,trim)
        for j in range(3):
            a=x+(j-1)*1.17
            box(a,-24.47,z+.98,1.12,1,.14,'cream')
            for k in range(3):
                b=-24.76+k*.29
                if i%2:
                    box(a,b,z+1.137,.72,.18,.143,'glint')
                    box(a+.29,b+.08,z+1.188,.043,.043,.046,'ink')
                    box(a-.36,b,z+1.136,.17,.25,.086,'slate')
                else:
                    for m in range(3):
                        box(a+(m-1)*.32,b,z+1.16,.268,.245,.236,('gold','red','lime')[j])
        lantern(x+1.57,-23.65,z+1.91,False,i%2==0)
    # Pier, mooring ropes and a small trawler beside it.
    deck(60,66,-26,-37,z,'cedar')
    for i in range(24):
        box(63,-26.2-i*.45,z+.009,6,.018,.012,'beam')
    for a in (60,66):
        rail(a,-26,a,-37,z,'white')
        for b in (-27,-31,-36):
            rings(a,b,[(z-1.2,.18,.18),(z+.41,.18,.18)],'beam')
    rail(60,-37,66,-37,z,'white')
    box(70,-32,z-.33,6.51,2.36,1,'blue')
    box(70,-32,z+.21,6.52,2.39,.12,'white')
    box(69,-32,z+1,2.38,2,1.5,'ivory')
    box(69,-32,z+1.25,2.45,2.05,.61,'glass')
    box(69,-32,z+1.81,2.8,2.23,.18,'red')
    box(70,-32,z+2.15,.08,.08,4.3,'ink')
    # A two-sided flag with a rigid hoist and a loose fly edge.
    def flag(x,y,h):
        return -.32 * (y+32)/.9
    for j in range(6):
        y=-32+j*.15
        for k in range(3):
            h=z+3.72+k*.18
            p=[(70,y,h),(70,y+.15,h),(70,y+.15,h+.18),(70,y,h+.18)]
            face('gold',*p,wind=flag)
            face('gold',*p[::-1],wind=flag)
    # The beacon is visible from both the market and the high path across town.
    for i in range(5):
        r=1.54-i*.14
        rings(86,-24,[(z+i*1.61,r,r),(z+(i+1)*1.61,r-.14,r-.14)],'red' if i%2 else 'chalk',12)
    collider(86,-24,z+4,2.99,2.99,8)
    footprint('tower',86,-24,2.99,2.99)
    for i in range(4):
        box(86,-22.56-i*.14,z+1+i*1.62,.41,.14,.59,'glass')
    rings(86,-24,[(z+8,1.64,1.64),(z+8.3,1.64,1.64)],'beam',12)
    rings(86,-24,[(z+8.3,.85,.85),(z+9.7,.85,.85)],'glint')
    windows.append((86,-24,z+9,1.63,1.63,1.34,'lamp'))
    rings(86,-24,[(z+9.7,1.27,1.27),(z+10.58,.11,.11)],'red',12)
    for i in range(8):
        box(86+.93*cos(i*.7854),-24+.93*sin(i*.7854),z+9,.088,.088,1.45,'ink')


def lanes(s,layout,flush):
    north=s>0
    side='North' if north else 'South'
    z=layout['heights'][str(s)]
    exits=[x for kind,x,*_ in layout[side.lower()] if kind=='lane']
    start,end=exits[0]-5,exits[-1]+5
    rng=Random(side)
    deck(start,end,s*18,s*26,z,'stone' if north else 'cedar')
    for a in (start,end):
        rail(a,s*18,a,s*26,z)
    gap=(39,51) if north else (60,66)
    rail(start,s*26,gap[0],s*26,z,'red' if north else 'white')
    rail(gap[1],s*26,end,s*26,z,'red' if north else 'white')
    left=start
    for x in exits:
        rail(left,s*18,x-2.66,s*18,z)
        left=x+2.66
    rail(left,s*18,end,s*18,z)
    for x in range(start,end):
        box(x,s*22,z+.005,.024,7.97,.01,'road' if north else 'beam')
    for y in (18.66,23):
        box((start+end)/2,s*y,z+.012,end-start,.12,.024,'chalk' if north else 'gold')
    for x in range(start+2,end,8):
        a=next((p-3.7 if x<p else p+3.7 for p in exits if abs(x-p)<3.7),x)
        box(a,s*18.56,z+1.55,.104,.104,3.1,'beam')
        collider(a,s*18.56,z+1.55,.15,.15,3.1)
        box(a,s*18.95,z+3.1,.113,.93,.09,'beam')
        lantern(a,s*19.28,z+2.76,not north)
    for x in range(start+9,end-3,20):
        box(x,s*19.03,z+.49,2.45,.61,.135,'cedar')
        box(x,s*18.78,z+.863,2.45,.08,.36,'wood')
        collider(x,s*19.03,z+.51,2.45,.61,1.02)
        for j in (-1,1):
            box(x+j*.87,s*19.03,z+.25,.16,.55,.5,'steel')
    flush(side+'Walk')
    # Banks and terraced orchards between the paths and the shop backs.
    for kind,x,*_ in layout[side.lower()]:
        if kind=='lane':
            continue
        box(x,s*7.44,-1.55,10,6.62,2.56,'stone')
        for j in range(3):
            top=(j+1)*z/3-.12
            y=s*(11.95+2.42*j)
            box(x,y,top/2-1.45,10,2.42,top+2.9,'stone')
            box(x,y,top+.06,10,2.42,.12,'grass')
            if north:
                for k in (-3,0,3):
                    wind=sway(top,2.8,.21)
                    rings(x+k,y,[(top,.14,.14),(top+1.45,.08,.08)],'wood',6,wind=wind)
                    puff(x+k,y,top+1.53,1.39,1.15,1.28,rng.choice(('pine','leaf','lime')),wind=wind)
                    for d in (-1,1):
                        box(x+k+d*.61,y+.96,top+1.66,.185,.19,.19,'gold',wind=wind)
    if north:
        flush('NorthOrchard')
        shrine(z)
        for x in (14,23,34,55,65,76,90):
            blossom(x,24.5,z,rng)
        for x in range(-5,101,10):
            for j in (0,1):
                top=4.2+j*2.1+1.33*sin(x)
                if 39<=x<=51:
                    continue
                box(x,29+j*6,top/2-1.3,10,6,top+2.6,'stone')
                box(x,29+j*6,top+.13,10,6,.26,'grass')
                puff(x,30+j*6,top+1.36,4,2.5,2.64,'pine' if j else 'leaf',wind=sway(top+.26,3.7,.22))
        flush('NorthShrine')
    else:
        market(z)
        flush('SouthMarket')


def waterfront():
    box(45,-67,-2.65,112,98,.5,'sea')
    rng=Random(1996)
    for i in range(145):
        box(rng.uniform(-8,100),rng.uniform(-53,-26.6),-2.39,rng.uniform(.46,3.13),.093,.009,'glint')


def night_details(light):
    for panel in windows:
        box(*panel)
    for i,(x,y,z,flux) in enumerate(lamps):
        light(f'LaneLamp{i}',x,y,z-.36,flux,False)
    for i in range(39):
        box(86+sin(i*3.1)*.77,-26.3-i*.28,-2.378,.24+abs(sin(i))*.63,.09,.012,'reflection' if i%3 else 'distant')
