"""Street façades and glazing shared by the district bake and the static editor preview."""
from math import cos, sin
import random

from buildings import emit_building, sloped_panel
from district import FRONT, awning_width, facades, quay_stall
from geometry import box, drape, face, faces, puff, rings, sway
from market_square import shop, shop_plan, stall
from prefabs import street_plan

patterns=[(), (45,152,38,21), (147,232,28,0), (78,355,43,17),
          (155,115,34,16), (54,292,31,0), (121,403,38,0), (91,183,25,13)]
pane_uv = [tuple(((i%4*256+u)/1024,(i//4*512+v)/1024)
                 for u,v in ((0,512),(256,512),(256,0),(0,0))) for i in range(len(patterns))]
panes=[]


def glazing(x,y,z,width,height,depth,count,wood,along_y=False):
    # One two-sided quad per opening; the wood hides its edges.
    def bar(u,v,w,h):
        if along_y:
            box(x,y+u,z+v,depth,w,h,wood)
        else:
            box(x+u,y,z+v,w,depth,h,wood)
    pitch=(width-.06)/count
    rng=random.Random(f'{x}:{y}:{z}:{along_y}')
    marked=rng.sample(range(count),rng.randint(1,max(1,count//2)))
    highlights=dict(zip(marked,rng.sample(range(1,len(patterns)),len(marked))))
    for edge in (-1,1):
        bar(0,edge*(height-.07)/2,width,.07)
    for i in range(count+1):
        u=(i-count/2)*pitch
        bar(u,0,.06,height-.14)
        if i==count:
            break
        points=[(x,y+t,v) if along_y else (x+t,y,v) for t,v in
                [(u+.03,z-height/2+.07),(u+pitch-.03,z-height/2+.07),
                 (u+pitch-.03,z+height/2-.07),(u+.03,z+height/2-.07)]]
        normal=(1,0,0) if along_y else (0,-1,0)
        panes.append((points,normal,None,pane_uv[highlights.get(i,0)],0))


def street_facade(x,s,plan,wall,roof,sign,kind,rng,part=None):
    def front(dx,depth,z,w,d,height,c,wind=None):
        box(x+dx,s*(FRONT-depth),z,w,d,height,c,wind=wind)
    pitched = plan.roof_style=='pitched' or plan.roof_style=='auto' and plan.floors<=2
    emit_building(plan,x,s*FRONT,s,0,wall,roof,glazing,pitched=pitched,part=part)
    if sign:
        front(-s*2.96,1.29,2.95,.17,.54,1.65,sign)
        front(-s*2.96,.66,3.36,.09,1.29,.07,'beam')
    if plan.grid is not None:
        # Keep scenery independent of the facade mode.
        for _ in range(9):
            rng.choice(['pink','gold','white'])
        return
    for floor in range(1,plan.floors):
        if part: part(floor)
        z=floor*plan.storey+.8
        for dx in (-plan.width/4,plan.width/4):
            front(dx,.25,z,2.75,.5,.12,'slate')
            front(dx,.37,z+.5,2.67,.08,.08,'beam')
            for j in range(9):
                front(dx+(j-4)*.32,.37,z+.25,.045,.05,.5,'wood')
    if part: part(0)
    sloped_panel(x,awning_width(plan),(s*3.224,2.588),(s*FRONT,min(2.928,plan.storey-.18)-.048),.14,roof)
    facades(x,s,plan,sign,kind)
    if sign:
        cloth=drape(2.39,.34,.092)
        for j in range(5):
            front(j*.41-.82,.39,2.22,.39,.046,.34,'blueCloth' if sign!='潮風食堂' else 'redCloth',cloth)
            front(j*.41-.82,.423,2.11,.39,.02,.035,'chalk',cloth)
    for dx in [-2.5,-1.92,2.84]:
        a,b=x+dx,s*3.79
        rings(a,b,[(.03,.15,.15),(.38,.23,.23)],'clay')
        wind=sway(.38,.4,.078)
        puff(a,b,.51,.27,.27,.23,'leaf',wind=wind)
        for j in range(3):
            puff(a+.14*cos(j*2),b+.14*sin(j*2),.7,.09,.08,.085,rng.choice(['pink','gold','white']),wind=wind)
    if part: part(None)


def emit_preview(group,index,spec,shops):
    # Center the actual emitted mesh, with its entrance facing local -Y.
    direction=1
    try:
        if group=='buildings':
            plan=street_plan(spec)
            sign=spec['sign']
            kind=shops[sign][1] if sign else 'home'
            street_facade(0,1,plan,spec['wall'],spec['roof'],sign,kind,random.Random(1996))
            center=FRONT+plan.depth/2
        elif group=='shops':
            plan=shop_plan(spec)
            shop(index,False,glazing,plan,spec)
            center=plan.depth/2
        elif group=='stalls':
            stall(index,spec)
            return
        elif group=='quay':
            quay_stall(0,0,spec)
            center,direction=-24.63,-1
        else:
            raise ValueError('Unknown structure')
        if spec.get('blocks') is not None:
            for points,*_ in panes:
                face('glass',*points)
                face('glass',*reversed(points))
        for i,(points,n,t,uv,joint) in enumerate(faces):
            shifted=[(direction*x,direction*(y-center),z) for x,y,z in points]
            faces[i]=(shifted,(direction*n[0],direction*n[1],n[2]),t,uv,joint)
    finally:
        panes.clear()
