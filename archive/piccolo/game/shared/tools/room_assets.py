"""Bake room furniture models and the interior room catalog.

Run from the repository root: python3 game/shared/tools/room_assets.py [asset-root]
An optional argument stages the output under another checkout (the directory
that contains asset/). The C++ room system owns placement and validation.
"""
import json
import sys
from math import atan2, degrees
from district import FRONT
from buildings import Building, structure_parts, house_parts, HOUSE_PARTS, HOUSE_HEIGHT
from kitayama import HOUSE_PLOT
from market_square import shop_plan, DOOR_X
from prefabs import expand
from pathlib import Path
from building_grid import CELL, room_blocks, PALETTE

from character_asset import component
from geometry import box, collider, faces, puff, rings, shapes, transform, write_obj

MATERIAL = 'asset/objects/narusaka/paint.material.json'
MODELS = 'asset/objects/rooms/'



def legs(cx, cy, hx, hy, s, h, color):
    return [('b', cx+dx, cy+dy, h/2, s, s, h, color) for dx in (-hx, hx) for dy in (-hy, hy)]


# Local frame: origin at floor centre, front faces -Y. b=box c=collider r=rings p=puff.
PARTS = {
 'chair': legs(0,0,.17,.17,.05,.42,'wood') + [
   ('b',0,0,.455,.46,.46,.07,'cedar'), ('b',0,.205,.7,.46,.07,.5,'cedar'),
   ('b',0,.205,.9,.34,.075,.06,'wood'), ('c',0,0,.45,.5,.5,.9)],
 'sofa': [
   ('b',0,0,.225,1.7,.8,.45,'beam'), ('b',-.42,0,.5,.76,.72,.1,'redCloth'),
   ('b',.42,0,.5,.76,.72,.1,'redCloth'), ('b',0,.33,.65,1.56,.14,.4,'redCloth'),
   ('b',-.83,0,.48,.08,.8,.6,'beam'), ('b',.83,0,.48,.08,.8,.6,'beam')]
   + legs(0,0,.76,.32,.06,.1,'wood') + [('c',0,0,.425,1.7,.8,.85)],
 'cushion': [('b',0,0,.05,.56,.56,.07,'greenCloth'), ('b',0,0,.11,.48,.48,.05,'brownCloth'),
   ('b',0,0,.14,.07,.07,.03,'gold')],
 'bed': [
   ('b',0,0,.2,1.05,2.05,.32,'wood'), ('b',0,0,.45,.97,1.97,.18,'white'),
   ('b',0,-.77,.57,.6,.38,.06,'white'), ('b',0,.3,.535,.97,1.15,.03,'blueCloth')]
   + legs(0,0,.46,.92,.07,.1,'wood') + [('c',0,0,.275,1.05,2.05,.55)],
 'cabinet': [
   ('b',0,.225,.95,1,.05,1.9,'wood'), ('b',0,0,.05,1,.5,.1,'wood'),
   ('b',0,0,1.85,1,.5,.1,'wood'), ('b',0,0,1.925,1.04,.54,.05,'cedar'),
   ('b',0,0,.95,1,.46,.04,'wood'), ('c',0,0,.95,1,.5,1.9)] +
   [('b',x,0,.95,.05,.5,1.9,'wood') for x in (-.475,.475)] +
   [part for sign in (-1,1) for part in (('b',sign*.245,-.27,.95,.48,.04,1.7,'cedar'),
                                       ('b',sign*.06,-.305,1,.03,.03,.14,'brass'))],
 'bookshelf': [
   ('b',-.42,0,.95,.06,.32,1.9,'beam'), ('b',.42,0,.95,.06,.32,1.9,'beam')]
   + [('b',0,0,.3+k*.44,.78,.3,.05,'cedar') for k in range(5)]
   + [('b',-.28+j*.19,0,.475+row*.44,.15,.24,.3,c) for row in range(3)
      for j,c in enumerate(('red','blue','pine','gold'))]
   + [('c',0,0,.95,.9,.32,1.9)],
 'table': [('b',0,0,.705,1.6,.95,.07,'wood')] + legs(0,0,.72,.39,.08,.7,'cedar')
   + [('c',0,0,.37,1.6,.95,.74)],
 'desk': [
   ('b',0,0,.705,1.3,.7,.07,'wood'), ('b',.3,-.28,.52,.5,.1,.18,'cedar'),
   ('b',.3,-.345,.52,.04,.03,.05,'brass'), ('b',-.58,0,.34,.07,.6,.68,'cedar'),
   ('b',.58,0,.34,.07,.6,.68,'cedar'), ('c',0,0,.37,1.3,.7,.74)],
 'counter': [
   ('b',0,0,.5,2.0,.8,1.0,'beam'), ('b',0,-.02,1.03,2.06,.86,.06,'wood'),
   ('b',0,0,.06,1.9,.7,.12,'dark'), ('c',0,0,.525,2.0,.8,1.05)],
 'shelf': [
   ('b',0,0,.35,1.1,.45,.05,'cedar'), ('b',0,0,.95,1.1,.45,.05,'cedar'),
   ('b',0,0,1.55,1.1,.45,.05,'cedar')]
   + legs(0,0,.51,.18,.06,1.8,'beam')
   + [('b',-.3+j*.3,.02,.42+lvl*.6,.22,.3,.3,c) for lvl in range(3)
      for j,c in enumerate(('red','gold','blue'))]
   + [('c',0,0,.9,1.1,.45,1.8)],
 'lamp': [
   ('b',0,0,.03,.3,.3,.06,'wood'), ('b',0,0,.78,.05,.05,1.5,'brass'),
   ('r',0,0,((1.06,.14,.14),(1.34,.3,.3),(1.4,.28,.28)),'redCloth'),
   ('c',0,0,.78,.4,.4,1.55)],
 'rug': [('b',0,0,.01,2.2,1.6,.02,'redCloth'), ('b',0,0,.022,1.8,1.2,.014,'gold')],
 'plant': [
   ('r',0,0,((.02,.17,.17),(.2,.13,.13),(.3,.19,.19)),'clay'),
   ('b',0,0,.5,.06,.06,.44,'beam'), ('p',0,0,1.0,.55,.55,.5,'leaf'),
   ('p',.14,.1,.72,.3,.3,.28,'pine'), ('c',0,0,.6,.5,.5,1.2)],
 'cup': [('r',0,0,((.005,.045,.045),(.1,.05,.05),(.12,.045,.045)),'white')],
 'book': [('b',0,0,.03,.24,.3,.06,'blue'), ('b',0,-.01,.033,.2,.26,.05,'white')],
 'stove': [
   ('b',0,0,.45,.8,.6,.9,'dark'), ('b',0,-.31,.35,.6,.04,.4,'steel'),
   ('b',-.2,-.12,.925,.3,.3,.03,'steel'), ('b',.2,-.12,.925,.3,.3,.03,'steel'),
   ('b',-.15,-.3,.82,.05,.05,.05,'brass'), ('b',.15,-.3,.82,.05,.05,.05,'brass'),
   ('c',0,0,.45,.8,.6,.9)],
 'tv': [
   ('b',0,0,.5,.95,.45,.55,'dark'), ('b',0,-.245,.55,.8,.04,.4,'ink'),
   ('b',-.4,0,.08,.07,.4,.16,'beam'), ('b',.4,0,.08,.07,.4,.16,'beam'),
   ('b',-.1,0,.83,.02,.02,.16,'steel'), ('b',.12,0,.83,.02,.02,.16,'steel'),
   ('c',0,0,.375,1.0,.5,.75)],
 'mirror': [
   ('b',0,0,.65,.6,.06,1.3,'wood'), ('b',0,-.04,.65,.5,.03,1.2,'glint'),
   ('b',0,.03,.06,.5,.1,.05,'cedar')],
 'clock': [
   ('b',0,0,.2,.4,.3,.4,'wood'), ('b',0,-.16,.2,.3,.02,.3,'white'),
   ('b',0,-.18,.24,.02,.02,.12,'ink'), ('b',.05,-.18,.2,.08,.02,.02,'ink')],
 'pendant': [
   ('b',0,0,.35,.03,.03,.3,'ink'), ('r',0,0,((.2,.36,.3),(.42,.14,.14)),'brass'),
   ('b',0,0,.16,.12,.12,.1,'gold')],
 'register': [
   ('b',0,0,.2,.5,.45,.4,'ivory'), ('b',0,-.14,.38,.42,.16,.06,'white'),
   ('b',0,-.1,.12,.44,.3,.2,'ivory'), ('b',0,.08,.42,.3,.2,.06,'ink')],
 'bench': [
   ('b',0,0,.42,1.5,.45,.07,'cedar'), ('b',-.62,0,.19,.08,.4,.38,'wood'),
   ('b',.62,0,.19,.08,.4,.38,'wood'), ('c',0,0,.225,1.5,.45,.45)],
 'crate': [
   ('b',0,0,.025,.6,.6,.05,'wood'), ('c',0,0,.3,.6,.6,.6)] +
   [('b',x,0,.28,.04,.6,.56,'wood') for x in (-.28,.28)] +
   [('b',0,y,.28,.52,.04,.56,'wood') for y in (-.28,.28)] +
   [('b',x,0,.28,.05,.62,.56,'beam') for x in (-.16,.16)] +
   [('b',0,0,.58,.62,.62,.04,'cedar')],
 'stool': [('b',0,0,.42,.4,.4,.06,'cedar')] + legs(0,0,.14,.14,.05,.38,'wood')
   + [('c',0,0,.225,.4,.4,.45)],
 'workbench': [
   ('b',0,0,.875,1.8,.8,.08,'wood'), ('b',-.7,.3,.9,.2,.2,.14,'steel'),
   ('b',.4,.1,.96,.3,.06,.05,'steel'), ('b',.4,.1,.99,.06,.06,.06,'brass')]
   + legs(0,0,.82,.32,.09,.84,'beam') + [('c',0,0,.45,1.8,.8,.9)],
 'radio': [
   ('b',0,0,.25,.35,.25,.5,'wood'), ('b',0,-.13,.32,.22,.03,.2,'dark'),
   ('b',0,-.13,.12,.2,.03,.08,'ivory'), ('b',-.1,-.06,.03,.06,.15,.06,'brass'),
   ('b',.1,-.06,.03,.06,.15,.06,'brass'), ('b',.14,.05,.6,.02,.02,.3,'steel')],
}

# id, name, mount, columns, rows, h, action, seat, surface, solid, stock
BASE = {
 'chair':    ('木椅','floor',2,2,.95,'sit',.49,0,True,6),
 'sofa':     ('沙发','floor',7,3,.85,'sit',.55,0,True,2),
 'cushion':  ('坐垫','rug',2,2,.18,'sit',.135,0,False,4),
 'bed':      ('单人床','floor',4,8,.60,'sleep',.55,0,True,2),
 'cabinet':  ('橱柜','floor',4,2,1.9,'store',0,0,True,3),
 'bookshelf':('书架','floor',4,2,1.9,'read',0,0,True,4),
 'table':    ('餐桌','floor',6,4,.74,'eat',0,.74,True,3),
 'desk':     ('书桌','floor',5,3,.74,'work',0,.74,True,2),
 'counter':  ('柜台','floor',8,3,1.05,'sell',0,1.05,True,2),
 'shelf':    ('货架','floor',4,2,1.8,'display',0,0,True,4),
 'lamp':     ('落地灯','floor',2,2,1.55,'switch',0,0,True,3),
 'rug':      ('地毯','rug',9,6,.02,'',0,0,False,2),
 'plant':    ('盆栽','floor',3,3,1.2,'',0,0,True,4),
 'cup':      ('茶杯','table',1,1,.12,'',0,0,False,8),
 'book':     ('书本','table',1,1,.06,'read',0,0,False,6),
 'stove':    ('炉灶','floor',3,3,.9,'cook',0,.9,True,1),
 'tv':       ('电视','floor',4,2,.75,'play',0,0,True,1),
 'mirror':   ('镜子','wall',3,1,1.3,'change',0,0,False,2),
 'clock':    ('挂钟','wall',2,1,.4,'',0,0,False,2),
 'pendant':  ('吊灯','ceiling',3,3,.5,'switch',0,0,False,3),
 'register': ('收银机','table',2,2,.45,'sell',0,0,False,1),
 'bench':    ('长凳','floor',6,2,.455,'sit',.455,.455,True,3),
 'crate':    ('木箱','floor',3,3,.6,'store',0,.6,True,6),
 'stool':    ('凳子','floor',2,2,.45,'sit',.45,.45,True,4),
 'workbench':('工作台','floor',7,3,.9,'work',0,.9,True,1),
 'radio':    ('收音机','table',2,1,.75,'play',0,0,False,2),
}

# style id, Chinese name, short label, variant bases, colour remap
STYLES = [
 ('showa','昭和怀旧','昭和',('chair','table','cabinet','lamp','radio'),
  {'cream':'redCloth','white':'gold','ivory':'redCloth','blue':'red','wood':'cedar','slate':'brass'}),
 ('heisei','平成简约','平成',('chair','table','cabinet','lamp','bed'),
  {'wood':'ivory','cedar':'white','beam':'steel','redCloth':'blueCloth','red':'blue'}),
 ('washitsu','和室','和室',('table','cabinet','lamp','bed','cushion'),
  {'wood':'grass','cedar':'wood','beam':'wood','redCloth':'brownCloth','blueCloth':'greenCloth',
   'blue':'greenCloth','white':'ivory','greenCloth':'grass'}),
 ('harbor','港湾渔家','港湾',('chair','table','shelf','bench','lamp'),
  {'wood':'slate','cedar':'beam','beam':'dark','redCloth':'blueCloth'}),
 ('kissaten','喫茶店','喫茶',('chair','stool','counter','table','lamp'),
  {'wood':'lacquer','cedar':'brownCloth','white':'gold','ivory':'gold'}),
 ('market','商店街','商店',('shelf','counter','crate','register','bench'),
  {'wood':'cedar','cedar':'beam','redCloth':'greenCloth','white':'ivory'}),
 ('study','书房','书房',('chair','desk','bookshelf','lamp','clock'),
  {'wood':'brownCloth','cedar':'lacquer','redCloth':'brownCloth','white':'ivory'}),
 ('industrial','工业风','工业',('stool','workbench','shelf','crate','lamp'),
  {'wood':'dark','cedar':'steel','beam':'steel','redCloth':'greyHair','white':'steel','blue':'dark'}),
]

# Local interaction anchors are inherited by all material variants.
ANCHORS = {'bed': dict(seatY=-.75, seatYaw=180), 'sofa': dict(seatX=-.42, seatY=-.09)}
STRUCTURE = structure_parts()
for fid, name in [('partition','木隔墙'), ('post','木立柱'), ('beam','吊顶横梁')]:
    PARTS[fid] = STRUCTURE[fid]
    _, _, _, _, w, d, h = next(part for part in PARTS[fid] if part[0]=='c')
    BASE[fid] = (name, 'ceiling' if fid=='beam' else 'floor', w/CELL,d/CELL,h,'',0,0,True,0)

# The lintel and its two posts are separate, leaving the doorway physically open.
HOUSE = house_parts()
PARTS.update(HOUSE)
for fid,(name,mount,w,d,h,_,_) in HOUSE_PARTS.items():
    BASE[fid] = (name,mount,w/CELL,d/CELL,h,'',0,0,True,0)
PARTS['hanging_shelf'] = [('b',0,0,.035,1,.4,.07,'cedar'),
                          *[('b',x,y,.38,.025,.025,.68,'steel') for x in (-.46,.46) for y in (-.16,.16)]]
BASE['hanging_shelf'] = ('悬吊置物架','ceiling',4,2,.72,'',0,.07,False,0)
ANCHORS['hanging_shelf'] = dict(inset=.06)

def fitted(parts, width, depth):
    # Fit the complete silhouette, including handles, into the authored footprint.
    def extent(axis):
        def radius(p):
            if p[0]=='r': return max(level[axis] for level in p[3])
            return p[axis+3] * (.5 if p[0]=='b' else 1)
        return 2*max(abs(p[axis])+radius(p) for p in parts if p[0]!='c')
    sx,sy=width/extent(1),depth/extent(2)
    for kind,x,y,*args in parts:
        if kind=='c':
            yield kind,0,0,args[0],width,depth,args[3]
        elif kind=='r':
            levels,color=args
            yield kind,x*sx,y*sy,[(z,w*sx,d*sy) for z,w,d in levels],color
        else:
            z,w,d,h,color=args
            yield kind,x*sx,y*sy,z,w*sx,d*sy,h,color

FURNITURE = {}
for fid, (name, mount, columns, rows, h, action, seat, surface, solid, stock) in BASE.items():
    w,d=columns*CELL,rows*CELL
    FURNITURE[fid] = dict(id=fid, base=fid, name=name, mount=mount, w=w, d=d, h=h, action=action,
                          seat=seat, surface=surface, solid=solid, stock=stock,
                          parts=PARTS[fid] if fid in STRUCTURE or fid in HOUSE else list(fitted(PARTS[fid],w,d)), remap={}, anchor=ANCHORS.get(fid, {}),
                          structure=fid in STRUCTURE or fid in HOUSE)
for sid, _name, label, bases, remap in STYLES:
    for base in bases:
        vid = base+'_'+sid
        FURNITURE[vid] = dict(FURNITURE[base], id=vid, name=BASE[base][0]+'·'+label, remap=remap)

def emit(parts, remap):
    for part in parts:
        if part[0] == 'b':
            _, x, y, z, w, d, h, color, *rotation = part
            box(x, y, z, w, d, h, remap.get(color, color), *rotation)
        elif part[0] == 'c':
            collider(*part[1:])
        elif part[0] == 'r':
            _, x, y, levels, color = part
            rings(x, y, levels, remap.get(color, color))
        else:
            _, x, y, z, w, d, h, color = part
            puff(x, y, z, w, d, h, remap.get(color, color))


def model_name(fid):
    return ''.join(part.capitalize() for part in fid.split('_'))


def model_folder(spec):
    base = spec['base']
    if base in HOUSE:
        return 'building/' + base.split('_')[1]
    if base in STRUCTURE:
        return 'building/structure'
    if spec['mount'] != 'floor':
        return 'furniture/' + spec['mount']
    if base in ('chair', 'sofa', 'bench', 'stool', 'bed'):
        return 'furniture/seating_beds'
    if base in ('cabinet', 'bookshelf', 'shelf', 'crate'):
        return 'furniture/storage'
    if base in ('table', 'desk', 'counter', 'workbench'):
        return 'furniture/tables_counters'
    return 'furniture/floor'


def model_path(spec):
    return model_folder(spec) + '/' + model_name(spec['id'])


def storage_sounds(folder):
    import wave, struct, random, math
    folder.mkdir(parents=True,exist_ok=True)
    rng=random.Random(36)
    for opening in (True,False):
        with wave.open(str(folder/('storage_open.wav' if opening else 'storage_close.wav')), 'wb') as out:
            out.setparams((1,2,24000,0,'NONE','not compressed'))
            samples=[]
            for i in range(9600):
                t=i/24000
                noise=rng.uniform(-1,1)
                # Hinge friction and a short wooden strike at latch release/contact.
                u=t-(.012 if opening else .298)
                value=.055*math.sin(math.pi*t/.4)**2*(noise+math.sin((1900+(-830 if opening else 830)*t)*t))
                if u>=0:
                    value+=math.exp(-49*u)*(.38*math.sin(920*u)+.18*math.sin(1740*u)+.32*noise*math.exp(-220*u))
                samples.append(round(value*32000))
            out.writeframes(struct.pack('<9600h',*samples))


def bake_models(models_dir, rooms_dir):
    from room_icons import thumbnail, SIZE
    from item_icons import item_icons
    storage_sounds(rooms_dir.parent/'audio')
    (rooms_dir.parent/'item-icons.json').write_text(json.dumps(dict(size=SIZE, icons=item_icons()), indent=2)+'\n', encoding='utf8')
    icons = {}
    for fid, spec in FURNITURE.items():
        emit(spec['parts'], spec['remap'])
        name = model_path(spec)
        (models_dir/name).parent.mkdir(parents=True, exist_ok=True)
        icons[fid] = thumbnail(faces)
        groups=[(name,(0,0,0),spec['parts'])]
        if fid.startswith('build_window'):
            # Keep the full-height collider. Frame, sill and lintel move independently.
            _,sill,lintel,*frame=spec['parts']
            faces.clear()
            emit(frame,spec['remap'])
            groups=[(name,(0,0,0),frame), (name+'Sill',(0,0,0),[sill]),
                    (name+'Lintel',(0,0,0),[lintel])]
        if spec['action'] in ('store','open'):
            # Fit once before splitting so hinges and handles share the same scale.
            faces.clear()
            shapes.clear()
            parts=spec['parts']
            if spec['base']=='cabinet':
                groups[0]=(name,(0,0,0),parts[:-4])
                for side,i in [('Left',-4),('Right',-2)]:
                    _,x,y,z,w,*_=parts[i]
                    groups.append((name+side,(x+(-w if x<0 else w)/2,y,z),[parts[i],parts[i+1]]))
            else:
                groups[0]=(name,(0,0,0),parts[:-1])
                groups.append((name+'Lid',(0,spec['d']/2,.56),parts[-1:]))
            emit(groups[0][2],spec['remap'])
        meshes=[]
        for model,pivot,blocks in groups:
            if model!=name:
                emit([(k,x-pivot[0],y-pivot[1],z-pivot[2],*args) for k,x,y,z,*args in blocks],spec['remap'])
            write_obj(models_dir,model,faces)
            faces.clear()
            meshes.append(dict(material=MATERIAL,obj_file_ref=MODELS+model+'.obj',transform=transform(*pivot)))
        parts = [component('Transform', transform=transform()),
                 component('Mesh', mesh_res=dict(sub_meshes=meshes))]
        if shapes:
            parts.append(component('RigidBody', rigidbody_res=dict(
                actor_type=1, inverse_mass=0, shapes=list(shapes))))
            shapes.clear()
        path = models_dir/(name+'.object.json')
        path.write_text(json.dumps(dict(components=parts), ensure_ascii=False,
                                   indent=2, separators=(',', ':'))+'\n', encoding='utf8')
    (rooms_dir/'icons.json').write_text(json.dumps(dict(size=SIZE, icons=icons), indent=2)+'\n', encoding='utf8')


STYLE_BY_PRESET = {'home':'showa','study':'study','books':'study','cafe':'kissaten','market':'market',
                   'studio':'heisei','diner':'harbor','fish':'harbor','hotel':'heisei',
                   'warehouse':'industrial','office':'heisei','store':'market'}
# Market square: kind -> (preset per floor, style per floor), poses from market.level.json.
MARKET = [
 (['cafe','hotel'], ['kissaten','heisei']),
 (['books','study','books','study'], ['study']*4),
 (['studio','studio','study'], ['heisei','heisei','study']),
 (['diner','home'], ['harbor','harbor']),
 (['market'], ['market']),
 (['fish','warehouse'], ['harbor','industrial']),
 (['market'], ['market']),
 (['market','store','office'], ['market','market','heisei']),
]


def rooms_for(root, layout, prefabs):
    def plot(scene,source,x,y,yaw,w,d):
        shell=dict(Building(w,d,1).room_geometry(1),wall=CELL,ceiling=CELL,doorHeight=2.38,flight=HOUSE_PARTS['build_stairs'][3],landing=2)
        return dict(id=f'{scene}.{source}.plot',building=source,source=source,scene=scene,plot=True,
                    preset='empty',style='washitsu',floor=1,stairs=0,x=x,y=y,z=0,yaw=yaw,
                    w=w,d=d,height=HOUSE_HEIGHT,door=0,editable=True,shell=shell)
    for side, direction in [('North',1),('South',-1)]:
        lots = (row for row in layout[side.lower()] if row[0]=='house')
        for index, (_,x,plan,_,_,sign) in enumerate(lots):
            building = side+'Interior'+str(x)
            source = side+'Block'+str(index)
            if x in layout['plots'][side.lower()]:
                yield plot('street',source,x,direction*(FRONT+.75),0 if direction>0 else 180,6,10)
                continue
            theme = layout['shops'].get(sign,['','home'])[1]
            for floor in range(1,plan.floors+1):
                preset = theme if floor==1 else ('home' if floor%2==0 else 'study')
                style = 'washitsu' if preset=='home' and source=='NorthBlock0' else STYLE_BY_PRESET[preset]
                yield dict(id=f'street.{building}.{floor}',building=building,source=source,scene='street',
                           preset=preset,style=style,floor=floor,stairs=direction if plan.floors>1 else 0,
                           x=x,y=direction*FRONT,z=(floor-1)*plan.storey,yaw=0 if direction>0 else 180,
                           w=plan.width,d=plan.depth,height=plan.storey,door=0,editable=not sign,
                           shell=plan.room_geometry(floor),modules=list(plan.modules(floor-1,0,direction)),
                           **room_blocks(plan,floor-1,direction))
    x,y,w,d=HOUSE_PLOT
    yield plot('kitayama','KitayamaHousePlot',x,y,0,w,d)
    level=json.loads((root/'asset/level/market.level.json').read_text())
    plans=[shop_plan(spec) for spec in prefabs['shops']]
    for obj in level['objects']:
        model=Path(obj.get('definition','')).name.removesuffix('.object.json')
        if not model.startswith('MarketShop') or not model.endswith('Interior'):
            continue
        source=model.removesuffix('Interior')
        kind=int(source.removeprefix('MarketShop'))
        plan=plans[kind]
        pose=next(c['$context']['transform'] for c in obj['instanced_components'] if c['$typeName']=='TransformComponent')
        pos,rot=pose['position'],pose['rotation']
        presets,styles=MARKET[kind]
        for i in range(plan.floors):
            building=obj['name']
            yield dict(id=f'market.{building}.{i+1}',building=building,source=source,scene='market',
                       preset=presets[i] if i<len(presets) else 'study',style=styles[i] if i<len(styles) else 'study',
                       floor=i+1,stairs=plan.stair_side if plan.floors>1 else 0,
                       x=pos['x'],y=pos['y'],z=pos['z']+i*plan.storey,yaw=degrees(2*atan2(rot['z'],rot['w'])),
                       w=plan.width,d=plan.depth,height=plan.storey,door=DOOR_X,editable=i>0 or kind==4,
                       shell=plan.room_geometry(i+1),modules=list(plan.modules(i,DOOR_X)),
                       **room_blocks(plan,i))


def bake(root,layout,prefabs,structures=False):
    rooms_dir=root/'asset/rooms'
    if not structures:
        rooms_dir.mkdir(parents=True, exist_ok=True)
        bake_models(root/MODELS, rooms_dir)
    rooms=list(rooms_for(root,layout,prefabs))
    furniture = [dict(id=f['id'], name=f['name'], model=MODELS+model_path(f)+'.object.json',
                       action=f['action'], mount=f['mount'], w=f['w'], d=f['d'], h=f['h'],
                       seat=f['seat'], surface=f['surface'], solid=f['solid'], stock=f['stock'],
                       **(dict(windowHeight=round((HOUSE_PARTS[f['id']][-1]['head']-HOUSE_PARTS[f['id']][-1]['sill'])/CELL)) if f['id'].startswith('build_window') else {}),
                       **(dict(stackable=True) if f['id']=='crate' else {}),
                       **f['anchor'], **(dict(structure=True,colliders=[p[1:] for p in f['parts'] if p[0]=='c']) if f['structure'] else {}))
                  for f in FURNITURE.values()]
    styles = [dict(id=sid, name=name, variants={base: base+'_'+sid for base in bases})
              for sid, name, _label, bases, _remap in STYLES]

    # Keep catalog IDs and generated resource references consistent.
    ids = [f['id'] for f in furniture]
    assert len(set(ids)) == len(ids) and all(ids)
    for f in furniture:
        assert f['w'] > 0 and f['d'] > 0 and f['h'] > 0 and (structures or (root/f['model']).exists()), f['id']
    lookup = {f['id']: f for f in furniture}
    for style in styles:
        for variant in style['variants'].values():
            assert variant in lookup, variant
    style_ids = {s['id'] for s in styles}
    assert len({r['id'] for r in rooms}) == len(rooms)
    for room in rooms:
        assert room['id'] and '/' not in room['id'] and '\\' not in room['id']
        assert room['w'] > 0 and room['d'] > 0 and room['height'] > 0
        assert room['style'] in style_ids and room['preset']

    rooms_dir.mkdir(parents=True, exist_ok=True)
    catalog = dict(furniture=furniture, styles=styles, rooms=rooms, gridPalette=PALETTE)
    (rooms_dir/'catalog.json').write_text(json.dumps(catalog, ensure_ascii=False, indent=2,
                                                     separators=(',', ':'))+'\n', encoding='utf8')
    print(f'room_assets: {len(furniture)} furniture models -> {MODELS}')
    print(f"room_assets: {len(styles)} styles, {len(rooms)} rooms -> {rooms_dir/'catalog.json'}")


if __name__ == '__main__':
    root=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parents[1]
    prefabs=json.loads((root/'data/prefabs.json').read_text())
    bake(root,expand(json.loads((root/'data/street.json').read_text()),prefabs),prefabs)
