"""Narusaka's cross streets, shrine ridge and lower fish quay."""
from math import atan2, ceil, cos, hypot, sin
from random import Random
from geometry import box, collider, drape, face, puff, rings, sway
from buildings import component, emit_component, sloped_panel
from landmarks import emit_landmark

# Record only emissive inserts; the fixtures are part of their local static blocks.
windows = []
lamps = []
# Walkable footprints in world metres, emitted alongside the matching geometry.
FRONT = 4.25
map_areas = []
navigation = []


def lot_bounds(lots):
    # The first pair of street lots is only nine metres apart. Split shared ground at midpoints.
    xs = sorted(row[1] for row in lots)
    cuts = [(a+b)/2 for a,b in zip(xs,xs[1:])]
    return {x:(max(x-5,left),min(x+5,right))
            for x,left,right in zip(xs,[xs[0]-5,*cuts],[*cuts,xs[-1]+5])}


def tree_spaces(lots):
    # Keep the trunk on its grass lot. Reserve 25 cm for the pitched roof ridge
    # and 5 cm of clearance even when the tree bends towards either house.
    ordered=sorted(lots,key=lambda row:row[1])
    spaces={}
    for i,(kind,x,*style) in enumerate(ordered):
        if kind=='lane':
            continue
        left=x+style[0].width/2+.30
        right=x+6.5
        center=x+4.75
        if i+1<len(ordered):
            neighbor,nx,*other=ordered[i+1]
            if neighbor=='house':
                right=nx-other[0].width/2-.30
                center=(left+right)/2
            else:
                right=min(right,nx-3.4)  # Gateway roof
        spaces[x]=(center,min(center-left,right-center))
    return spaces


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


def awning_width(plan):
    # Span between the inside edges of the two corner posts.
    return plan.width-.63


def facades(x,s,plan,sign,kind):
    # Street-facing blinds, linen scallops, shop displays. Back windows face the ridge.
    trim = {'market':'redCloth','cafe':'blueCloth','books':'greenCloth','studio':'blueCloth'}.get(kind,'brownCloth')
    if sign:
        pitch=awning_width(plan)/15
        for i in range(15):
            a=x+(i-7)*pitch
            color=trim if i%2==0 else 'whiteCloth'
            sloped_panel(a,pitch-.002,(s*3.224,2.636),(s*FRONT,min(2.928,plan.storey-.18)),.048,color)
            cloth=drape(2.588,.252,.045)
            box(a,s*3.1935,2.478,pitch-.002,.061,.22,color,wind=cloth)
            box(a,s*3.1935,2.352,.385,.061,.032,color,wind=cloth)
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
    if plan.floors>1:
        rear=FRONT+plan.depth
        line=plan.storey+1.55
        box(x,s*(rear+.225),plan.storey+.72,5.5,.45,.15,'beam')
        box(x,s*(rear+.32),line,5.5,.05,.05,'steel')
        for k in range(5):
            box(x-1.8+k*.82,s*(rear+.32),line-.35,.64,.04,.71,
                ('whiteCloth','mint','blueCloth')[k%3],wind=drape(line,.7,.16))


def rail(x1,y1,x2,y2,z,color='beam',*,posts=(True,True),offset=0):
    # Axis-aligned fence with solid continuous collision between the posts.
    width,depth=abs(x2-x1),abs(y2-y1)
    n=ceil((width+depth)/2)
    if not n:
        return
    x,y=(x1+x2)/2,(y1+y2)/2
    collider(x,y,z+.65,width+.12,depth+.12,1.3)
    y+=offset
    for h in (.38,.98):
        box(x,y,z+h,width-.145 if width else .11,depth-.145 if depth else .11,.083,color)
    for i in range(0 if posts[0] else 1,n+int(posts[1])):
        a,b=x1+(x2-x1)*i/n,y1+(y2-y1)*i/n+offset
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
            box(x-2.28,s*4.315,h,.31,.02,.046,'gold')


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


def shrine(z,spec):
    deck(39,51,26,34,z,'stone')
    rail(39,26,39,34,z,posts=(False,True))
    rail(51,26,51,34,z,posts=(False,True))
    rail(39,34,51,34,z,posts=(False,False),offset=.045)
    for s in (-1,1):
        a=45+s*2.5
        rings(a,25,[(z+.57,.23,.23),(z+4.3,.17,.17)],'red')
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
    emit_landmark('shrine',z,spec)
    footprint('shrine',45,32,6,3.92)


def quay_stall(x,z,spec):
    trim=spec['trim']
    box(x,-24.45,z+.47,3.72,1.21,.94,'cedar')
    box(x,-23.805,z+.61,3.72,.08,.33,trim)
    for j in (-1,1):
        emit_component(component('build_wall',.125,.125,2.56,spec['post']),x+j*1.75,-24.7,z)
    for j in range(9):
        a=x+(j-4)*.432
        c='whiteCloth' if spec['striped'] and j%2 else trim
        sloped_panel(a,.431,(-25.76,z+2.855),(-23.5,z+2.445),.12,c)
        box(a,-23.455,z+2.28,.431,.09,.29,c,wind=drape(z+2.425,.29,.064))
    emit_component(component('build_roof',3.75,1.5,.12,'beam'),x,-24.63,z+2.51)


def market(z,catalog):
    for i,x in enumerate((37,42,47,52,57,71,76)):
        spec=catalog['quay'][i]
        footprint('stall',x,-24.55,3.79,1.53)
        quay_stall(x,z,spec)
        collider(x,-24.45,z+.6,3.72,1.21,1.2)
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
        rail(a,-26,a,-37,z,'white',posts=(False,True))
        for b in (-27,-31,-36):
            rings(a,b,[(z-1.2,.18,.18),(z+.41,.18,.18)],'beam')
    rail(60,-37,66,-37,z,'white',posts=(False,False))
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
    emit_landmark('tower',z,catalog['landmarks']['tower'])
    footprint('tower',86,-24,3,3)
    windows.append((86,-24,z+9,1.63,1.63,1.34,'lamp'))


def lanes(s,layout,flush,catalog):
    north=s>0
    side='North' if north else 'South'
    z=layout['heights'][str(s)]
    exits=[x for kind,x,*_ in layout[side.lower()] if kind=='lane']
    start,end=exits[0]-5,exits[-1]+5
    rng=Random(side)
    deck(start,end,s*18,s*26,z,'stone' if north else 'cedar')
    for a in (start,end):
        rail(a,s*18,a,s*26,z,posts=(False,False))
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
    lots=layout[side.lower()]
    bounds=lot_bounds(lots)
    for kind,x,*style in lots:
        if kind!='house':
            continue
        left,right=bounds[x]
        center,width=(left+right)/2,right-left
        rear=FRONT+style[0].depth
        box(center,s*(4.13+rear)/2,-1.55,width,rear-4.13,2.56,'stone')
        bank=18-rear
        if bank<1.5:
            raise ValueError(f'Building at {x} leaves no bank before {side} walk')
        # Set back the upper terrace to keep foliage and the retaining wall off the windows.
        y=s*(rear+bank/2)
        top=z-.12
        box(center,y,top/2-1.45,width,bank,top+2.9,'stone')
        box(center,y,top+.06,width,bank,.12,'grass')
        if north:
            for k in (-3,0,3):
                wind=sway(top,2.8,.21)
                rings(x+k,y,[(z,.14,.14),(top+1.45,.08,.08)],'wood',6,wind=wind)
                puff(x+k,y,top+1.53,1.39,bank*.4,1.28,rng.choice(('pine','leaf','lime')),wind=wind)
                for d in (-1,1):
                    box(x+k+d*.61,y+bank*.33,top+1.66,.185,.19,.19,'gold',wind=wind)
    if north:
        flush('NorthOrchard')
        shrine(z,catalog['landmarks']['shrine'])
        for x in (14,23,34,55,65,76,90):
            blossom(x,24.5,z,rng)
        for x in range(-5,101,10):
            for j in (0,1):
                top=4.2+j*2.1+1.33*sin(x)
                if 39<=x<=51:
                    continue
                left,right=(x-5,min(x+5,39)) if x<39 else (max(51,x-5),x+5)
                box((left+right)/2,29+j*6,top/2-1.3,right-left,6,top+2.6,'stone')
                box((left+right)/2,29+j*6,top+.13,right-left,6,.26,'grass')
                puff(x,30+j*6,top+1.36,4,2.5,2.64,'pine' if j else 'leaf',wind=sway(top+.26,3.7,.22))
        flush('NorthShrine')
    else:
        market(z,catalog)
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
