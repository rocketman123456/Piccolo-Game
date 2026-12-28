"""Single-storey landmarks. The beacon above the watch room is equipment, not a floor."""
from math import cos, pi, sin
from buildings import component, emit_component, sloped_panel
from geometry import box, collider, puff, rings


def emit_landmark(kind,z,spec,preview=False):
    if kind=='tower':
        # Twelve cells square on the quay. The lantern above is equipment.
        x,y=(0,0) if preview else (86,-24)
        side=1 if preview else -1
        def place(kind,u,v,w,d,h,color,**options):
            emit_component(component(kind,w,d,h,color,**options),x+u,y+side*v,z,side)
        place('build_floor',0,0,3,3,.18,'stone')
        place('build_wall',0,1.375,3,.25,2.75,spec['wall'])
        place('build_door',0,-1.375,2,.25,2.75,'beam',opening=1.6,head=2.36)
        for s in (-1,1):
            place('build_wall',s*1.25,-1.375,.5,.25,2.75,spec['wall'])
            place('build_wall',s*1.375,0,.25,2.5,2.75,spec['wall'])
        emit_component(component('build_roof',3,3,.25,spec['roof']),x,y,z+3)
        beacon(x,y,z,side,spec['wall'],spec['roof'])
        return
    x,y=(0,0) if preview else (45,32)
    side=1
    width,depth=6,3.92
    wall,roof = spec['wall'],spec['roof']
    w,d = width/2,depth/2
    opening = 1.08

    def place(kind,u,v,a,b,c,color,level=0,**options):
        emit_component(component(kind,a,b,c,color,**options),x+u,y+v,z+level)

    place('build_floor',0,0,width-.36,depth-.36,.25,'cedar')
    place('build_wall',0,d-.09,width,.18,2.78,wall)
    place('build_door',0,-d+.09,2*opening,.18,2.78,wall,opening=2*opening,head=2.36)
    place('build_roof',0,0,width,depth,.12,'beam',2.90)
    for edge in (-1,1):
        place('build_wall',edge*(w-.09),0,.18,depth-.36,2.78,wall)
        place('build_wall',edge*(w+opening)/2,-d+.09,w-opening,.18,2.78,wall)
        box(x+edge*(opening+.06),y-side*(d+.06),z+1.18,.12,.12,2.36,'red')
    box(x,y-side*(d+.065),z+2.43,opening*2+.36,.13,.14,'beam')

    for edge in (-1,1):
        for i in range(5):
            box(x+edge*(1.25+i*.4),y-2.03,z+1.46,.105,.18,2.7,'red')
        eave = y+edge*3.03
        sloped_panel(x,7.82,(y,z+4.14),(eave,z+2.93),.35,roof)
        for i in range(16):
            sloped_panel(x-3.68+i*.49,.12,(y,z+4.25),(eave,z+3.04),.11,'slate')
    box(x,y,z+4.13,8,.48,.44,'ink')
    box(x,y+1.17,z+.62,2.71,1.02,1.2,'cedar')
    collider(x,y+1.17,z+.61,2.71,1.02,1.22)
    for i in range(12):
        box(x-1.21+i*.22,y+1.17,z+1.24,.095,1.12,.085,'beam')
    rings(x-1.75,y-2.82,[(z+2,.055,.055),(z+3.16,.055,.055)],'cream')
    puff(x-1.75,y-2.82,z+1.96,.19,.19,.18,'brass')


def beacon(x,y,z,side,wall,roof):
    box(x,y,z+3.12,3.2,3.2,.24,roof)
    for i in range(1,5):
        r=1.54-i*.14
        bottom=max(3.24,i*1.61)
        rings(x,y,[(z+bottom,r,r),(z+(i+1)*1.61,r-.14,r-.14)],roof if i%2 else wall,12)
    for i in (2,3):
        box(x,y-side*(1.44-i*.14),z+1+i*1.62,.41,.14,.59,'glass')
    rings(x,y,[(z+8,1.64,1.64),(z+8.3,1.64,1.64)],'beam',12)
    rings(x,y,[(z+8.3,.85,.85),(z+9.7,.85,.85)],'glint')
    rings(x,y,[(z+9.7,1.27,1.27),(z+10.58,.11,.11)],roof,12)
    for i in range(8):
        box(x+.93*cos(i*pi/4),y+.93*sin(i*pi/4),z+9,.088,.088,1.45,'ink')
