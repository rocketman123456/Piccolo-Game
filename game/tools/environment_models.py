"""Environment Studio and level bakes share these local-space models."""
from math import cos, sin, pi
from random import Random

from geometry import box, collider, face, puff, rings, sway
from interiors import fixture
from palette import colors


NAMES=dict(KitayamaCedar0='北山 · 杉树 A',KitayamaCedar1='北山 · 杉树 B',KitayamaCedar2='北山 · 杉树 C',
           MarketBlossoms='集市 · 樱花树',StreetTree='街道 · 行道树',KitayamaMeadows='北山 · 野花草丛',
           KitayamaPlotStone='北山 · 碎石',KitayamaPlotBranch='北山 · 枯枝',KitayamaPlotStump='北山 · 树桩',
           KitayamaPlotSod='北山 · 草皮',KitayamaPlotSoil='北山 · 泥土')
LABELS=dict(height='高度',radius='半径',layers='冠层',wind='风摆',ground='地面',trunk='木色',foliage='主色',
            accent='点缀',shade='暗部',rock='主石',pebble='小石',twig='分枝',tip='枝梢',cut='切面',fleck='斑点')
SWATCHES=dict(pine='松绿',leaf='叶绿',lime='嫩绿',grass='草绿',gold='金黄',clay='陶红',pink='樱粉',cream='米黄',
              chalk='象牙白',wood='原木',cedar='杉木',beam='深木',stone='浅石',road='岩灰',slate='青灰',dark='深灰')
WOOD=('beam','wood','cedar','clay','cream')
STONE=('road','stone','slate','dark','chalk')
GREEN=('pine','leaf','lime','grass','gold','clay','pink','cream','chalk')
PALETTES=dict(trunk=WOOD,twig=WOOD,tip=WOOD,cut=WOOD,rock=STONE,pebble=STONE,
              ground=GREEN+WOOD[:3],fleck=GREEN+WOOD[:3],foliage=GREEN,shade=GREEN,accent=GREEN)
RANGES=dict(StreetTree=dict(height=(3,5),radius=(.85,1.7)),MarketBlossoms=dict(height=(3.8,6),radius=(.65,1.35)),
            KitayamaMeadows=dict(height=(.3,1)),KitayamaPlotStump=dict(height=(.3,1.1)),KitayamaPlotStone=dict(radius=(.32,.78)))
CEDAR=dict(height=(4,15),radius=(.8,3.5),layers=(3,6))


def targets(catalog):
    for name,label in NAMES.items():
        if name=='MarketBlossoms': scope='昼夜集市 · 8 株共享，保留花池和碰撞'
        elif name=='StreetTree': scope='南北街共享 · 各地块保留原有高矮差异'
        elif name.startswith('KitayamaCedar'): scope='表世界和里世界共用 · 保留树干碰撞'
        else: scope='北山荒地 · 2 × 2 米，保留地块状态'
        yield name,label,'environment',name,catalog['environment'][name],scope


def fields(name,spec):
    for key in spec:
        field=dict(key=key,label=LABELS[key])
        if key in PALETTES:
            field['options']=[dict(value=c,label=SWATCHES[c],color=colors[c]) for c in PALETTES[key]]
        else:
            lo,hi=(0,.45) if key=='wind' else RANGES.get(name,CEDAR)[key]
            field.update(lo=lo,hi=hi,integer=key=='layers')
        yield field


def validate(name,spec,original):
    if not isinstance(spec,dict) or spec.keys()!=original.keys():
        raise ValueError('不能增删环境参数')
    for field in fields(name,original):
        key=field['key']
        value=spec[key]
        if key in PALETTES:
            valid=value in PALETTES[key]
        else:
            valid=(type(value) in (int,float) and field['lo']<=value<=field['hi'] and
                   (not field['integer'] or type(value) is int))
        if not valid:
            raise ValueError('无效环境参数：'+field['label'])


def street_tree(spec,x=0,y=0,variation=1,*,clearance=float('inf')):
    h=spec['height']*variation
    r=spec['radius']*variation
    amplitude=spec['wind']*variation
    # The outermost leaf extends one puff radius beyond its offset centre.
    offset=.21/.34
    fit=min(1,clearance/(r*(1+offset)+amplitude))
    if fit<=0:
        return
    wind=sway(0,h*1.25,amplitude*fit)
    trunk=min(.24,clearance-amplitude*fit)
    rings(x,y,[(0,trunk,.23),(h*.8,trunk/2,.13)],spec['trunk'],wind=wind)
    rx=r*fit
    ry=min(r,rx*1.5)
    for j in range(7):
        a=j*2.4
        color=spec['shade' if j in (0,3) else 'accent' if j==5 else 'foliage']
        puff(x+cos(a)*rx*offset,y+sin(a)*ry*offset,h*(.55+j*.067),rx,ry*(.32/.34),h*.3,color,wind=wind)


def blossom(spec,x=0,y=0):
    fixture(x,y,.23,1.48,1.48,.46,'stone')
    box(x,y,.46,1.55,1.55,.09,'wood')
    box(x,y,.52,1.3,1.3,.07,'grass')
    collider(x,y,1.99,.38,.38,3)
    scale=spec['height']/4.7
    r=spec['radius']
    wind=sway(.5,spec['height'],spec['wind'])
    rings(x,y,[(.51,.19,.19),(.5+3.18*scale,.105,.105)],spec['trunk'],wind=wind)
    for i in range(7):
        offset=r*(.79/.98)
        puff(x+offset*cos(i*2.4),y+offset*sin(i*2.4),.5+(2.46+i*.23)*scale,r,r,.91*scale,
             spec['accent' if i%3==1 else 'foliage'],wind=wind)


def cedar(spec):
    h=spec['height']
    layers=spec['layers']
    rings(0,0,[(0,.54,.54),(.8,.31,.31),(h,.11,.11)],spec['trunk'],7)
    wind=sway(0,h,spec['wind'])
    for j in range(layers):
        t=j/(layers-1)
        z=h*(.23+.48*t)
        r=spec['radius']*(1-.45*t)
        rings(0,0,[(z,r*.53,r*.53),(z+.22,r,r),(z+h*.36,.07,.07)],
              spec['accent' if j==layers-2 else 'foliage'],7,wind=wind)


def field_tile(state,spec):
    box(0,0,-.092,2,2,.2,'wood')
    box(0,0,.015,1.91,1.91,.03,spec['ground'])
    r=Random(state)
    for i in range(7):
        x,y=r.uniform(-.81,.81),r.uniform(-.81,.81)
        box(x,y,.034,r.uniform(.07,.24),.095,.012,spec.get('fleck','grass'))
    if state=='Weeds':
        for i in range(12):
            x,y=r.uniform(-.73,.73),r.uniform(-.73,.73)
            h=r.uniform(.26,.69)*(spec['height']/.69)
            for j in range(5):
                u,v=cos(j*2*pi/5),sin(j*2*pi/5)
                face(spec[('accent','foliage','shade')[j%3]],(x-v*.11,y+u*.11,.03),(x+v*.11,y-u*.11,.03),
                     (x+u*.24,y+v*.24,h),wind=sway(0,h,spec['wind']))
            if i%4==0: rings(x,y,[(h,.085,.085),(h+.09,.04,.04)],'chalk' if i else 'gold',5)
    elif state=='Stone':
        r=spec['radius']
        puff(-.14,.09,.23,r,.8*r,.41,spec['rock'])
        puff(.42,-.28,.12,.27,.24,.19,spec['pebble'])
    elif state=='Branch':
        box(0,0,.14,1.39,.21,.2,spec['trunk'])
        box(.31,.22,.2,.14,.53,.12,spec['twig'],.35)
        box(-.4,-.21,.17,.11,.45,.12,spec['tip'],-.2)
    elif state=='Stump':
        h=spec['height']
        rings(0,0,[(0,.55,.55),(.22,.32,.32),(h,.3,.3)],spec['trunk'],8)
        rings(0,0,[(h,.26,.26),(h+.02,.26,.26)],spec['cut'],8)


def emit(name,spec):
    if name=='StreetTree': street_tree(spec)
    elif name=='MarketBlossoms': blossom(spec)
    elif name.startswith('KitayamaCedar'): cedar(spec)
    else: field_tile('Weeds' if name=='KitayamaMeadows' else name.removeprefix('KitayamaPlot'),spec)
