"""Single-storey landmarks. The beacon above the watch room is equipment, not a floor."""
from math import cos, pi, sin
from buildings import sloped_panel
from geometry import box, collider, puff, rings


def emit_landmark(kind,z,spec,preview=False):
    shrine = kind=='shrine'
    x,y = (0,0) if preview else (45,32) if shrine else (86,-24)
    side = 1 if shrine or preview else -1
    width,depth = (6,3.92) if shrine else (2.99,2.99)
    wall,roof = spec['wall'],spec['roof']
    w,d = width/2,depth/2
    opening = 1.08 if shrine else .8

    def solid(u,v,h,a,b,c,color):
        center = x+u,y+side*v,z+h
        box(*center,a,b,c,color)
        collider(*center,a,b,c)

    # Both buildings sit flush on the existing walkable deck.
    box(x,y,z+.01,width-.36,depth-.36,.02,'cedar' if shrine else 'stone')
    solid(0,d-.09,1.39,width,.18,2.78,wall)
    solid(0,-d+.09,2.57,2*opening,.18,.42,wall)
    solid(0,0,2.84,width,depth,.12,'beam')
    for edge in (-1,1):
        solid(edge*(w-.09),0,1.39,.18,depth-.36,2.78,wall)
        solid(edge*(w+opening)/2,-d+.09,1.39,w-opening,.18,2.78,wall)
        box(x+edge*(opening+.06),y-side*(d+.06),z+1.18,.12,.12,2.36,'red' if shrine else roof)
    box(x,y-side*(d+.065),z+2.43,opening*2+.36,.13,.14,'beam')

    if shrine:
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
        return

    box(x,y,z+2.96,3.2,3.2,.24,roof)
    for i in range(1,5):
        r=1.54-i*.14
        bottom=max(3.08,i*1.61)
        rings(x,y,[(z+bottom,r,r),(z+(i+1)*1.61,r-.14,r-.14)],roof if i%2 else wall,12)
    for i in (2,3):
        box(x,y-side*(1.44-i*.14),z+1+i*1.62,.41,.14,.59,'glass')
    rings(x,y,[(z+8,1.64,1.64),(z+8.3,1.64,1.64)],'beam',12)
    rings(x,y,[(z+8.3,.85,.85),(z+9.7,.85,.85)],'glint')
    rings(x,y,[(z+9.7,1.27,1.27),(z+10.58,.11,.11)],roof,12)
    for i in range(8):
        box(x+.93*cos(i*pi/4),y+.93*sin(i*pi/4),z+9,.088,.088,1.45,'ink')
