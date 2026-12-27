"""Inventory miniatures, rendered with the building catalogue camera and palette."""
from math import cos, sin, pi
from geometry import box, faces, puff, rings
from room_icons import thumbnail


def tool(kind):
    rings(0,0,[(0,.075,.075),(.14,.085,.085),(1.16,.067,.067)],'cedar')
    for z in (.07,.15,.23):
        rings(0,0,[(z,.088,.088),(z+.05,.088,.088)],'wood')
    box(0,0,.97,.18,.18,.13,'brass')
    box(0,0,1.1,.23,.22,.18,'slate')
    if kind=='hoe':
        box(0,-.19,1.1,.15,.4,.11,'slate')
        box(0,-.39,.96,.56,.09,.36,'road',-.32)
        box(0,-.46,.77,.56,.08,.08,'glint',-.32)
    elif kind=='axe':
        box(-.13,0,1.1,.24,.17,.15,'road')
        box(.23,0,1.09,.3,.15,.29,'slate')
        box(.39,0,1.09,.14,.14,.42,'road')
        box(.49,0,1.09,.08,.1,.46,'glint')
    else:
        for side in (-1,1):
            for i in range(4):
                box(side*(.15+.114*i),0,1.11-.024*i*i,.14,.16-.023*i,.155-.02*i,'glint' if i==3 else 'road')
    # Tilt the whole tool, including normals, to read at belt size.
    c,s=cos(.57),sin(.57)
    def tilt(p):
        x,y,z=p
        return x*c+z*s,y,z*c-x*s
    faces[:]=[(tuple(map(tilt,pts)),tilt(n),tilt(t),uv,j) for pts,n,t,uv,j in faces]


def crop(kind):
    if kind=='pumpkin':
        for i in range(8):
            a=i*pi/4
            puff(.24*cos(a),.24*sin(a),.32,.24,.24,.32,'gold' if i%2 else 'clay')
        box(0,0,.68,.14,.14,.23,'pine',.2)
    elif kind=='cabbage':
        puff(0,0,.42,.4,.4,.43,'lime')
        for i in range(7):
            a=i*2*pi/7
            puff(.29*cos(a),.29*sin(a),.28,.21,.21,.27,'pine' if i%2 else 'leaf')
    elif kind=='corn':
        puff(0,0,.57,.24,.24,.53,'gold')
        for i in range(5):
            for x in (-.12,0,.12):
                puff(x,-.19,.39+i*.125,.066,.066,.066,'cream' if not i else 'gold')
        for s in (-1,1): puff(s*.17,0,.29,.17,.2,.36,'pine' if s<0 else 'leaf')
    else:
        if kind=='carrot':
            rings(0,0,[(0,.035,.035),(.74,.28,.28),(.87,.19,.19)],'clay')
            for i in range(3): box(.035,-.11-i*.045,.33+i*.14,.15,.035,.036,'gold')
            z=.89
        else:
            puff(0,0,.36,.43,.43,.37,'red' if kind=='tomato' else 'chalk')
            z=.72
        for s in (-1,1): puff(s*.16,0,z,.21,.105,.08 if kind=='tomato' else .2,'lime' if s>0 else 'leaf')
        puff(0,.02,z+.09,.08,.09,.13 if kind=='tomato' else .23,'pine')


def item_icons():
    assert not faces
    result={}
    def save(key):
        result[key]=thumbnail(faces)
        faces.clear()
    for key in ('hoe','axe','pick'):
        tool(key)
        save(key)
    rings(0,0,[(0,.32,.32),(.58,.36,.36)],'sea')
    rings(0,0,[(.57,.39,.39),(.64,.39,.39)],'glint')
    rings(0,0,[(.64,.28,.28),(.65,.28,.28)],'tile')
    for s in (-1,1): box(s*.24,0,.78,.065,.09,.36,'glass')
    box(0,0,.95,.54,.115,.09,'cedar')
    box(0,-.56,.42,.15,.76,.15,'glass',-.66)
    box(0,-.87,.68,.31,.1,.3,'glint',-.66)
    save('can')
    for z,x in ((.18,-.18),(.18,.18),(.48,0)):
        box(x,0,z,.34,.94,.32,'wood')
        box(x,-.48,z,.29,.025,.27,'cream')
        box(x,-.5,z,.15,.02,.13,'cedar')
    box(0,.05,.32,.76,.13,.7,'brass')
    save('wood')
    puff(-.13,.14,.33,.48,.4,.39,'road')
    puff(.26,-.16,.23,.36,.29,.26,'slate')
    puff(-.22,-.28,.15,.21,.18,.16,'stone')
    save('stone')
    for s in (-1,1): box(s*.15,0,1,.065,.07,.38,'cream')
    box(0,0,1.19,.36,.07,.07,'cream')
    box(0,0,.66,.49,.12,.49,'pine')
    box(0,0,.25,.78,.14,.54,'pine')
    box(0,-.09,.51,.81,.05,.1,'cream')
    box(0,-.09,.28,.42,.05,.21,'mint')
    save('apron')
    rings(0,0,[(0,.25,.25),(.12,.27,.27),(.33,.48,.48),(.49,.52,.52)],'red')
    rings(0,0,[(.46,.53,.53),(.52,.53,.53)],'ink')
    rings(0,0,[(.52,.45,.45),(.53,.45,.45)],'gold')
    for x,y,tile in ((-.18,.1,'leaf'),(.16,0,'chalk'),(-.08,-.19,'clay'),(.09,.23,'pine')):
        box(x,y,.54,.16,.13,.1,tile)
    save('soup')
    for key in ('turnip','carrot','tomato','corn','cabbage','pumpkin'):
        crop(key)
        save(key)
        crop(key)
        box(0,.35,.52,1.13,.26,1.46,'cream')
        for z in (-.16,1.21): box(0,.33,z,1.18,.34,.14,'cedar')
        save(key+'_seed')
    return result
