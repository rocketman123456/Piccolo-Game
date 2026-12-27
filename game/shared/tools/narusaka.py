"""Bake the district and cast. Run with uv run --with pillow game/shared/tools/narusaka.py."""
import json, random, sys
from pathlib import Path
from math import cos, sin, pi
from palette import VARIANTS, colors
from character_asset import bake, read_look, catalog, component, url, mesh
from geometry import box, collider, drape, face, faces, night_start, puff, rings, shapes, signs, tiles, transform, vec
from environment_models import street_tree
from district import FRONT, lanes, junction, waterfront, night_details, footprint, lot_bounds, tree_spaces, map_areas, navigation
from facade import glazing, panes, patterns, street_facade
from interiors import street_rooms, pendants
from market_square import bake_market
from prefabs import expand, instantiate
from geometry import write_obj
from buildings import plot_grid
from building_grid import MATERIALS

structures = sys.argv[1:2]==['--structures']
root = (Path(sys.argv[2]) if structures else Path(__file__).resolve().parents[1]) / 'asset'
out = root / 'objects/narusaka'
out.mkdir(exist_ok=True)
random.seed(1996)
def save(path, data, compact=False):
    if path.name.endswith('.level.json'):
        from level_bake import merge_level
        previous=json.loads(path.read_text()) if path.exists() else {}
        data=merge_level(previous,data)
    path.write_text(json.dumps(data, indent=None if compact else 2, separators=(',', ':'))+'\n')

if not structures:
    from PIL import Image, ImageDraw, ImageFont
    from surfaces import bake_grade, bake_surfaces, painted_tile
    bake_grade(root/'texture/narusaka_grade.png')
    # Shared painted swatches. Leave a wide border for mipmaps.
    font=ImageFont.truetype(sys.argv[1] if len(sys.argv)>1 else str(next(Path('/System/Library/Fonts').glob('* W7.ttc'))),49)
    atlas=Image.new('RGB',(2048,2048))
    for i,(key,color) in enumerate(list(colors.items())+[(k,colors[v]) for k,v in signs.items()]):
        tile=painted_tile(key,color)
        draw=ImageDraw.Draw(tile)
        if key in ('glass','glint'):
            for step in range(36):
                for offset,width in ((0,28),(42,8)):
                    x,y=24+step*4+offset,184-step*4
                    draw.rectangle((x,y,x+width,y+3),'#82b6c2' if key=='glass' else '#c5e1d6')
        if key in signs:
            for j,c in enumerate(key):
                draw.text((128,128+(j-(len(key)-1)/2)*44),c,font=font,anchor='mm',fill='#ca3024' if key=='氷' else '#fff8df')
        atlas.paste(tile,(i%8*256,i//8*256))
    # Reserve the original eight night cells so existing signs and light meshes keep their UVs.
    for i,(key,source) in enumerate(VARIANTS.items(),night_start+8):
        if i >= 64:
            raise ValueError('Material atlas is full')
        x,y = tiles[source]
        col,row = tiles[key]
        atlas.paste(atlas.crop((256*x,256*y,256*x+256,256*y+256)),(256*col,256*row))
    atlas.save(out/'paint.png')
    bake_surfaces(out,tiles,signs)
    Image.new('RGB',(8,8)).save(out/'black.png')
    save(out/'paint.material.json',{k+'_texture_file':url+v+'.png' for k,v in
        zip(['base_colour','normal','metallic_roughness','emissive','occlusion'],['paint','normal','orm','black','orm'])})


    # White glass, with a slightly denser rim. Alpha is blended before tone mapping.
    # Leave one clear tile and vary the position and length of the short glints.
    pane=Image.new('RGBA',(1024,1024),(255,255,255,3))
    draw=ImageDraw.Draw(pane)
    for index,pattern in enumerate(patterns):
        left,top=index%4*256,index//4*512
        for inset in range(10):
            draw.rectangle((left+inset,top+inset,left+255-inset,top+511-inset),
                           outline=(255,255,255,13-inset))
        if pattern:
            x,y,major,minor=pattern
            for offset,length,stroke in [(0,major,6),(17,minor,4)]:
                if length:
                    a,b=left+x+offset,top+y
                    draw.line((a,b,a+round(.8*length),b-length),fill=(255,255,255,255),width=stroke)
    pane.save(out/'pane.png')
    save(out/'pane.material.json',dict(base_colour_texture_file=url+'pane.png',
        metallic_roughness_texture_file=url+'orm.png',normal_texture_file=url+'normal.png',
        occlusion_texture_file=url+'orm.png',unlit_blend=True))

level_path=root/'level/narusaka.level.json'
level=json.loads(level_path.read_text())
prefabs=json.loads((root.parent/'data/prefabs.json').read_text(encoding='utf8'))
layout=expand(json.loads((root.parent/'data/street.json').read_text(encoding='utf8')),prefabs)
if not structures:
    looks={path.name.split('.')[0]:read_look(path) for path in sorted((root/'people').glob('*.person.json'))}
level.update(story_url=layout['story_url'], time_of_day='day')
buildings=[]
level['objects']=[o for o in level['objects'] if o['name']==level['character_name']]
level['triggers']=layout['hints'].copy()

def instance(name,asset,pose=None):
    components=[component('Transform',transform=pose)] if pose else []
    level['objects'].append(dict(name=name,definition=url+asset+'.object.json',instanced_components=components))

def flush(name):
    if name not in ('SlidingDoor','Piano'):
        instance(name,name)
    export_mesh(name)

def export_mesh(name):
    write_obj(out,name,faces)
    submeshes=[mesh(name+'.obj')]
    if panes:
        write_obj(out,name+'Glass',panes)
        submeshes.append(dict(mesh(name+'Glass.obj'),material=url+'pane.material.json'))
        panes.clear()
    save_object(name,submeshes)
    shapes.clear()
    faces.clear()

def save_object(name,submeshes):
    parts=[component('Transform',transform=transform()),component('Mesh',mesh_res=dict(sub_meshes=submeshes))]
    if name=='NightWindows' or (name.startswith('Market') and name.endswith('Lights')):
        parts[1]['$context']['mesh_res']['sub_meshes'][0]['material']=url+'night.material.json'
        parts.append(component('WorldLayer',alternate=False))
    if name=="SlidingDoor":
        parts.extend([component('Door'),component('AudioSource',play_on_start=False,spatial=True,follow=False,volume=.72),
                      component('Lua',script_file='asset/scripts/sliding_door.lua')])
    if name=='Piano':
        parts.extend([component('AudioSource',play_on_start=False,spatial=True,volume=.9),
                      component('Lua',script_file='asset/scripts/piano.lua')])
    if shapes:
        parts.append(component('RigidBody',rigidbody_res=dict(actor_type=1,inverse_mass=0,shapes=shapes)))
    save(out/(name+'.object.json'),dict(components=parts))

class ShellParts:
    """Partition the same emission without rerunning random scenery or changing the default mesh."""
    def __init__(self):
        self.parts={}
        self.floor=None
        self.streams=(faces,shapes,panes)
        self.start=(0,0,0)

    def __call__(self,floor):
        target=self.parts.setdefault(self.floor,([],[],[]))
        for stream,offset,part in zip(self.streams,self.start,target):
            part.extend(stream[offset:])
        self.start=tuple(map(len,self.streams))
        self.floor=floor

    def export(self,name):
        self(None)
        original=[stream[:] for stream in self.streams]
        for floor,part in self.parts.items():
            if not part[0]: continue
            for stream,items in zip(self.streams,part): stream[:]=items
            export_mesh(name+('Base' if floor is None else f'Shell{floor+1}'))
        for stream,items in zip(self.streams,original): stream[:]=items


for key,(tile,_) in MATERIALS.items():
    box(0,0,0,1,1,1,tile)
    export_mesh('Finish'+key)
    if key=='G': glazing(0,0,0,1,1,1,1,'beam')
    else: box(0,0,0,1,1,1,tile)
    collider(0,0,0,1,1,1)
    export_mesh('Block'+key)

box(0,0,0,1,1,1,'glass')
collider(0,0,0,1,1,1)
export_mesh('RoofG')

# X points towards the ferry. Keep the collision floor just below capsule contact.
box(46,0,-.28,110,8,.45,'stone')
for x in range(-9,101,5):
    box(x+2.5,0,-.08,5,8,.16,'road')
collider(46,0,-.53,110,8.4,1)
footprint('street',46,0,108,8.4,floor=(0,0))
for s in [-1,1]:
    for kind,x,*_ in layout['north' if s>0 else 'south']:
        if kind=='lane':
            box(x,s*3.46,.006,10,1.48,.024,'road')
            for k in range(-3,4):
                box(x+k*.65,s*3.05,.023,.34,1.5,.009,'chalk')
        else:
            box(x,s*2.34,.004,10,.09,.008,'chalk')
            box(x,s*3.55,.01,10,1.25,.035,'stone')
            box(x,s*2.87,.005,10,.11,.01,'dark')

    # Break up the long run of asphalt with recessed utility covers and paint repairs.
    for x in range(3,100,17):
        rings(x,s*1.74,[(.002,.32,.32),(.015,.32,.32)],'steel',12)
        rings(x,s*1.74,[(.015,.27,.27),(.018,.27,.27)],'road',12)
        for j in range(5):
            box(x,s*1.74+(j-2)*.082,.021,.31,.025,.006,'steel')
    for x in range(-8,101,2):
        box(x,s*3.51,.03,.018,1.16,.01,'road')
        if x%8==0:
            for i in range(8):
                box(x+i*.06,s*3.1,.04,.035,.26,.012,'steel')
for x in [-8,100]:
    collider(x,0,2,.2,8,4)
    for y in range(-4,5):
        box(x,y,.47,.09,.09,.95,'white')
    for z in [.42,.88]:
        box(x,0,z,.12,8.1,.08,'white')
for y in range(-3,4):
    box(41,y*.62,.009,2.35,.33,.012,'chalk')
for x in [16,69,91]:
    for j in range(7):
        box(x,(j-3)*.61,.009,2.1,.31,.012,'chalk')
for x in (12,52,82):
    for i in range(18):
        y=(i-8.5)*.44
        z=4.42+.041*y*y
        box(x,y,z,.032,.46,.033,'ink',.082*y)
        # Pin both top corners to the sloping cord. A second row lets the tip curl.
        a,b=(x,y-.18,z-.18*.082*y),(x,y+.18,z+.18*.082*y)
        c,d,e=(x,y+.09,z-.22),(x,y-.09,z-.22),(x,y,z-.44)
        color=('redCloth','ivory','blueCloth','gold')[i%4]
        cloth=drape(z-.06,.38,.21)
        for panel in [(a,b,c,d),(d,c,e)]:
            face(color,*panel,wind=cloth)
            face(color,*panel[::-1],wind=cloth)
flush('QuayRoad')


# A single mesh and collision shape are shared by all the sliding shop fronts.
box(0,0,.375,2,.095,.75,'wood')
glazing(0,0,1.625,2,1.75,.095,4,'wood')
for side in [-1,1]:
    for z in [.69,1.44,2.23]:
        box(0,side*.06,z,2,.032,.055,'cedar')
    box(-.97,side*.074,1.1,.048,.055,.34,'brass')
collider(0,0,1.25,2,.16,2.5)
flush('SlidingDoor')

def house(parts,x,s,plan,wall,roof,sign):
    title,kind=layout['shops'].get(sign,['Residence','home'])
    street_facade(x,s,plan,wall,roof,sign,kind,random,parts)
    buildings.append(plan.map_entry(x,s*FRONT,1,0,s))
    footprint('shop' if sign else 'home',x,s*(FRONT+plan.depth/2),plan.width,plan.depth)
    navigation.extend(plan.navigation(x,s*FRONT,1,0,s))
    door='SlidingDoor'+('N' if s>0 else 'S')+str(x)
    instance(door,'SlidingDoor',transform(x,s*(FRONT+.5),0))
    level['triggers'].append(dict(center=vec(x,s*(FRONT+.5),0),radius=2.08,target=door,
        offset=vec(2.25,0,0),duration=.52,prompt='Open  /  '+title,reverse_prompt='Close  /  '+title,
        clearance=vec(3.55,.49,2.4),blocked_prompt='Step clear of the doorway'))

for s in [-1,1]:
    lots=layout['north' if s>0 else 'south']
    side='North' if s>0 else 'South'
    block=0
    bounds=lot_bounds(lots)
    spaces=tree_spaces(lots)
    for kind,x,*style in lots:
        if kind=='lane':
            junction(x,s,layout['heights'][str(s)])
            flush(side+'Lane'+str(x))
            continue
        plan=style[0]
        rear=FRONT+plan.depth
        left,right=bounds[x]
        box((left+right)/2,s*(4.13+rear)/2,-.1575,right-left,rear-4.13,.225,'grass')
        collider(x,s*(4.13+FRONT+.02)/2,-.53,10,FRONT+.02-4.13,1)
        if x in layout['plots'][side.lower()]:
            box(x,s*9.75,-.07,9,11.2,.12,'stone')
            collider(x,s*9.75,-.53,9,11.2,1)
            navigation.append([x-4.5,min(s*15.35,s*4.15),x+4.5,max(s*15.35,s*4.15),0,0])
            plot_grid(x,s*10,6,10)
            tree_x,clearance=spaces[x]
            street_tree(prefabs['environment']['StreetTree'],tree_x,s*5.7,random.uniform(.75,1.25),clearance=clearance)
            flush(side+'Block'+str(block))
            block+=1
            continue
        gap=(10-plan.width)/2
        for edge in [-1,1]:
            a=x+edge*(5-gap/2)
            collider(a,s*4.23,1.5,gap,.22,3)
            boundary=left if edge<0 else right
            jamb=x+edge*plan.width/2
            box((jamb+boundary)/2,s*4.23,.48,abs(boundary-jamb),.22,.96,'stone')
        parts=ShellParts()
        house(parts,x,s,*style)
        tree_x,clearance=spaces[x]
        street_tree(prefabs['environment']['StreetTree'],tree_x,s*5.7,random.uniform(.75,1.25),clearance=clearance)
        parts.export(side+'Block'+str(block))
        flush(side+'Block'+str(block))
        block+=1
        street_rooms(plan,x,s*FRONT,s,layout['shops'].get(style[-1],['Residence','home'])[1])
        flush(side+'Interior'+str(x))
    lanes(s,layout,flush,prefabs)

# Power distribution lines, ceramic insulators and striped pole guards.
for x in range(-3,101,10):
    rings(x,3.14,[(0,.145,.145),(7.6,.091,.091)],'road')
    collider(x,3.14,1.5,.3,.3,3)
    for j in range(7):
        rings(x,3.14,[(.4+j*.14,.153,.153),(.54+j*.14,.153,.153)],'gold' if j%2 else 'ink')
    for z in [5.86,7.14]:
        box(x,3.14,z,.12,2,.13,'steel')
        for dy in [-.82,0,.82]:
            y=3.14+dy
            box(x,y,z+.17,.085,.1,.28,'chalk')
            if x<97:
                for j in range(8):
                    a,b=(j-4)/4,(j-3)/4
                    za,zb=[z+.29-.55*(1-u*u) for u in (a,b)]
                    # Thin crossed ribbons keep the wire visible from below and the side.
                    l=x+j*1.25
                    for d,h in [(.016,0),(0,.016)]:
                        p=[(l,y-d,za-h),(l+1.25,y-d,zb-h),(l+1.25,y+d,zb+h),(l,y+d,za+h)]
                        face('ink',*p)
                        face('ink',*p[::-1])
    box(x,2.62,4.95,.1,1.1,.1,'steel')
    box(x,2.05,4.86,.32,.67,.13,'chalk')
for x,s in [(9,-1),(27,1)]:
    box(x,s*3.64,.94,1.1,.72,1.88,'red')
    collider(x,s*3.64,1,1.1,.72,2)
    box(x,s*3.26,1.36,1,.05,.81,'white')
    for j in range(3):
        for k in range(7):
            box(x-.406+k*.135,s*3.215,1.12+j*.24,.088,.055,.155,random.choice(['blue','gold','red','pine']))
        box(x,s*3.21,1.01+j*.24,1,.06,.038,'slate')
    box(x,s*3.25,.29,.83,.09,.19,'ink')
    box(x+.36,s*3.25,.73,.2,.1,.29,'steel')
    box(x-.565,s*3.64,1.12,.04,.47,1.44,'ラムネ')
box(2.3,3.3,.56,.14,.14,1.1,'ink')
box(2.3,3.3,1.2,.47,.41,.65,'〒')
collider(2.3,3.3,1,.47,.41,2)
box(39,-3.12,1.17,.07,.07,2.34,'steel')
box(39,-3.12,1.93,.17,.48,1.24,'鳴坂港')
box(37,-3.39,.49,2,.49,.11,'cedar')
box(37,-3.64,.84,2,.08,.35,'cedar')
for x in [36.25,37.75]:
    box(x,-3.48,.24,.1,.33,.48,'steel')
collider(37,-3.44,.49,2,.52,.98)
collider(39,-3.12,1,.18,.18,2)
flush('PowerLines')
waterfront()
box(169,0,-2.65,136,240,.5,'sea')
for i in range(95):
    box(random.uniform(102,150),random.uniform(-32,32),-2.39,.16,random.uniform(.5,4),.012,'glint')
for i in range(17):
    puff(random.uniform(140,187),i*11-88,-2,17,19,random.uniform(4,10),'far')
for i in range(9):
    if i==4: continue
    puff(random.uniform(118,136),i*15-59,-4,11,9,random.uniform(5,10),'hill')
for i in range(12):
    puff(i*11-10,41,1,13,11,random.uniform(8,16),'pine')
    puff(i*11-10,-75,-3,15,18,random.uniform(6,12),'hill')
flush('NarusakaWaterfront')

# Timber pier, mooring bollards and fishing launches off the end of the road.
for i in range(32):
    box(101+i*.46,0,-.23,.44,4.6,.2,'cedar')
    if i%5==0:
        for side in [-1,1]:
            rings(101+i*.46,side*2.1,[(-2.5,.14,.14),(.44,.14,.14)],'beam')
for x,y in [(106,5),(111,-6),(120,10)]:
    box(x,y,-2.08,5.72,2.06,.87,'white')
    box(x,y,-1.78,5.81,2.12,.17,'blue')
    box(x,y,-1.16,2.31,1.75,1.12,'cream')
    box(x,y,-.97,2.35,1.8,.45,'glass')
    box(x,y,-.54,2.6,2,.14,'red')
    box(x,y,.35,.05,.05,2,'ink')
    box(x,y+.39,1.15,.045,.8,.41,'gold')
flush('Harbor')

# Upright piano. Local +Y faces the player, with 52 white and 36 black keys.
box(0,-.12,.68,1.68,.36,1.28,'lacquer')
box(0,-.12,1.34,1.79,.45,.065,'beam')
box(0,-.12,1.302,1.72,.41,.014,'brass')
box(0,.073,1.12,1.51,.032,.3,'wood')
box(0,.096,1.12,1.43,.022,.246,'beam')
box(0,.095,.927,1.55,.08,.077,'lacquer')
box(0,.14,.923,.18,.009,.022,'brass')
box(0,.17,.75,1.68,.42,.084,'beam')
box(0,.38,.772,1.66,.009,.013,'brass')
box(0,.187,.807,1.51,.35,.031,'lacquer')
box(0,.139,.84,1.48,.028,.023,'red')
for i in range(52):
    x=(25.5-i)*.028
    box(x,.25,.829,.026,.205,.027,'ivory')
    if i<51 and i%7 in (0,2,3,5,6):
        box(x-.014,.207,.86,.017,.124,.038,'lacquer')
for side in (-1,1):
    box(side*.791,.184,.825,.1,.362,.1,'lacquer')
    box(side*.796,.186,.104,.11,.43,.098,'beam')
    box(side*.794,.31,.444,.079,.079,.58,'lacquer')
    box(side*.794,.31,.665,.081,.081,.024,'brass')
    box(side*.795,.31,.053,.067,.064,.052,'brass')
    box(side*.797,.062,1.09,.064,.09,.4,'beam')
    box(side*.122,.16,1.086,.23,.022,.174,'chalk')
    for j in range(5):
        box(side*.122,.174,1.12-j*.019,.19,.004,.004,'wood')
box(0,.141,.99,.56,.12,.026,'lacquer')
for dx in (-.081,0,.081):
    box(dx,.157,.078,.042,.19,.032,'brass')
collider(0,.03,.68,1.71,.68,1.33)
flush('Piano')
instantiate(level,layout['instances'],prefabs,url)
for name,placement in layout['placements'].items():
    pose=transform(*placement['at'])
    scale=placement['scale']
    pose.update(scale=vec(scale,scale,scale),rotation=dict(w=cos(pi/4),x=0,y=0,z=-sin(pi/4)))
    look=placement['look']
    if (not structures and look not in looks) or name==level['character_name']:
        raise ValueError(f'Invalid placement {name}: {look}')
    instance(name,look,pose)
(root/'maps').mkdir(exist_ok=True)
save(root/'maps/narusaka.minimap.json',dict(areas=map_areas,labels=layout['map_labels'],navigation=navigation,buildings=buildings))

# Night inherits the same doors, triggers and collision. All switchable
# surfaces and lights belong to A, leaving the underlying street on both layers.
def night_street():
    if not structures:
        emission = Image.new('RGB', atlas.size)
        for key in signs:
            u,v = tiles[key]
            rect = (u*256,v*256,u*256+256,v*256+256)
            panel = atlas.crop(rect).point([round(249*(i/255)**2.45) for i in range(256)]*3)
            emission.paste(panel,rect)
    for i,(key,rgb) in enumerate(dict(amber=(235,92,22), honey=(141,44,11), paper=(255,186,85),
                        lantern=(250,29,5), lamp=(255,210,143), neon=(102,221,255),
                        reflection=(28,53,89), distant=(116,69,33)).items(),night_start):
        u,v = tiles[key] = (i%8,i//8)
        if structures:
            continue
        for row in range(256):
            k = 1-.47*((row-112)/145)**2
            color = tuple(round(c*k) for c in rgb)
            emission.paste(color,(u*256,v*256+row,u*256+256,v*256+row+1))
    if not structures:
        emission.save(out/'night.png')
        material = json.loads((out/'paint.material.json').read_text())
        material['emissive_texture_file'] = url+'night.png'
        material['self_lit'] = True
        save(out/'night.material.json',material)
        layer = component('WorldLayer',alternate=False)
        save(out/'Lamp.object.json',dict(components=[layer]))

    def light(name,x,y,z,flux,shadow=True):
        components = [component('Transform',transform=transform(x,y,z)),
                      component('PointLight',flux=vec(*flux),cast_shadows=shadow)]
        level['objects'].append(dict(name=name,definition=url+'Lamp.object.json',instanced_components=components))

    for x in range(-3,101,10):
        box(x,2.05,4.75,.31,.6,.1,'lamp')
        # The finite light volume must reach the asphalt below the luminaire.
        light(f'Street{x}',x,1.78,3.22,(680,403,178))
    for s,side in [(1,'north'),(-1,'south')]:
        for i,(kind,x,*style) in enumerate(layout[side]):
            if kind=='lane' or x in layout['plots'][side]:
                continue
            sign = style[-1]
            key = f'{side}{i}'
            if sign:
                cool = sign in ('氷','松田写真館','牛乳','魚屋')
                box(x-s*2.96,s*2.96,2.95,.18,.55,1.66,sign)
                # Ribbed paper lantern flanking the entrance.
                a,b = x-s*1.32,s*3.61
                for j in range(8):
                    r = .125+.05*sin(pi*(j+.5)/8)
                    rings(a,b,[(1.96+j*.06,r,r),(2.015+j*.06,r,r)],'neon' if cool else 'lantern')
                light('Porch'+key,a,s*3.14,2.05,(50,139,234) if cool else (246,68,21))
            for j,(dx,v,z) in enumerate(pendants(style[0])):
                a,b=x+dx,s*(FRONT+v)
                puff(a,b,z,.18,.18,.11,'lamp')
                light('Room'+key+(f'_{j}' if j else ''),a,b,z-.11,(200,111,49),False)
    for x,s in [(9,-1),(27,1)]:
        box(x,s*3.228,1.36,.99,.01,.8,'neon')
        box(x-.593,s*3.64,1.12,.01,.47,1.44,'ラムネ')
        light(f'Ramune{x}',x,s*2.71,1.35,(36,117,185))
    box(39,-3.12,1.93,.18,.49,1.25,'鳴坂港')
    # Diffuse spill from the shop fronts, below the eaves and the hat brim.
    light('ArcadeBounce',1.12,-.36,2.04,(116,84,62),False)
    light('IceBounce',4.18,-.58,1.87,(49,79,105),False)
    light('Bus',38.6,-2.81,2.04,(75,138,196))
    for x,y in [(106,5),(111,-6),(120,10)]:
        for j in range(3):
            box(x-1.18,y+.55*(j-1),-.97,.02,.49,.39,'amber')
        box(x,y,1.35,.11,.11,.14,'lantern')
    rng = random.Random(96)
    for i in range(64):
        x = rng.uniform(105,145)
        box(x, rng.uniform(-5,-2.5),-2.355,.08,rng.uniform(.07,.63),.01,'reflection')
    for i in range(42):
        box(133,rng.uniform(-42,42),rng.uniform(.15,.8),.12,.24,.16,'distant')
    night_details(light)
    flush('NightWindows')
    # Both entry points need the same fixtures when the clock crosses dusk or dawn.
    # Preserve the old NightWindows instance marker only for legacy night saves.
    level['objects'][-1]['name']='EveningWindows'
    save(level_path,level)
    level['objects'][-1]['name']='NightWindows'
    level['time_of_day']='night'
    save(root/'level/narusaka_night.level.json',level)

night_street()

if not structures:
    from people import BONES as bones
    from motions import library
    from quadruped import bake_all as bake_animals
    # Looks and placements share a rig. Bake each gait once, regardless of population.
    skeleton=url+'Ritsu.skeleton.json'
    save(out/'Ritsu.skeleton.json',dict(bones_map=bones,is_flat=True,in_topological_order=True))
    save(out/'Ritsu.skeleton_map.json',dict(convert=list(range(len(bones)))))
    save(out/'Ritsu.skeleton_mask.json',dict(skeleton_file_path=skeleton,enabled=[1]*len(bones)))
    for stem, clip in library(catalog).items():
        save(out/(stem+'.animation_clip.json'),clip,True)
    for actor,recipe in looks.items():
        bake(actor,recipe,root)
    bake_animals(root)

bake_market(root,save,export_mesh,glazing,prefabs,structures,ShellParts)
from room_assets import bake as bake_rooms
bake_rooms(root.parent,layout,prefabs,structures)

