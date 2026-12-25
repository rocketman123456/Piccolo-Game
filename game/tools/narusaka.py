"""Bake the district and cast. Run with uv run --with pillow game/tools/narusaka.py."""
import json, random, sys
from pathlib import Path
from math import cos, sin, pi
from PIL import Image, ImageDraw, ImageFont
from surfaces import bake_surfaces
from palette import VARIANTS, colors
from character_asset import bake, read_look, catalog, component, url, mesh
from geometry import box, collider, drape, face, faces, night_start, puff, rings, shapes, signs, sway, tiles, transform, vec
from people import BONES as bones
from motions import library
from district import lanes, junction, waterfront, facades, night_details, footprint, map_areas, navigation
from market_square import bake_market
from prefabs import expand, instantiate

root = Path(__file__).resolve().parents[1] / 'asset'
out = root / 'objects/narusaka'
out.mkdir(exist_ok=True)
random.seed(1996)
def save(path, data, compact=False):
    path.write_text(json.dumps(data, indent=None if compact else 2, separators=(',', ':'))+'\n')

# Shared painted swatches. Leave a wide border for mipmaps.
font=ImageFont.truetype(sys.argv[1] if len(sys.argv)>1 else str(next(Path('/System/Library/Fonts').glob('* W7.ttc'))),49)
atlas=Image.new('RGB',(2048,2048))
for i,(key,color) in enumerate(list(colors.items())+[(k,colors[v]) for k,v in signs.items()]):
    tile=Image.new('RGB',(256,256),'#'+color)
    draw=ImageDraw.Draw(tile)
    rng=random.Random(key)
    for j in range(2200):
        x,y=rng.randrange(256),rng.randrange(256)
        d=rng.randrange(-12,13) if key=='road' else rng.randrange(-5,6)
        draw.line((x,y,x+rng.randrange(2,17),y),tuple(c+d for c in tile.getpixel((x,y))),2)
    if key in ('road','stone','leaf','pine','lime','grass','sea','wood','cedar','beam','hair','glass','glint'):
        # Paint in chunky clusters rather than adding tiny meshes to every surface.
        for j in range(140 if key!='road' else 290):
            x,y=rng.randrange(64)*4,rng.randrange(64)*4
            w,h=(rng.randrange(1,6),rng.randrange(1,4))
            if key in ('wood','cedar','beam','sea'): w,h=w*4,1
            if key=='hair': w,h=1,h*3
            d=rng.choice((-20,-12,10,17))
            draw.rectangle((x,y,x+w*4-1,y+h*4-1),tuple(max(0,min(255,c+d)) for c in tile.getpixel((x,y))))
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
patterns=[(), (45,152,38,21), (147,232,28,0), (78,355,43,17),
          (155,115,34,16), (54,292,31,0), (121,403,38,0), (91,183,25,13)]
pane=Image.new('RGBA',(1024,1024),(255,255,255,3))
draw=ImageDraw.Draw(pane)
pane_uv=[]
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
    pane_uv.append(tuple(((left+u)/1024,(top+v)/1024) for u,v in
                         ((0,512),(256,512),(256,0),(0,0))))
pane.save(out/'pane.png')
save(out/'pane.material.json',dict(base_colour_texture_file=url+'pane.png',
    metallic_roughness_texture_file=url+'orm.png',normal_texture_file=url+'normal.png',
    occlusion_texture_file=url+'orm.png',unlit_blend=True))
panes=[]

level_path=root/'level/narusaka.level.json'
level=json.loads(level_path.read_text())
prefabs=json.loads((root.parent/'data/prefabs.json').read_text(encoding='utf8'))
layout=expand(json.loads((root.parent/'data/street.json').read_text(encoding='utf8')),prefabs)
looks={path.name.split('.')[0]:read_look(path) for path in sorted((root/'people').glob('*.person.json'))}
level.update(story_url=layout['story_url'], time_of_day='day')
# Rebuild the generated district, keeping the player's authored spawn and unrelated props.
managed={'SlidingDoor','QuayRoad','PowerLines','NarusakaWaterfront','Harbor','Piano',
         'NorthWalk','SouthWalk','NorthOrchard','NorthShrine','SouthMarket','NightWindows','Lamp'}
managed.update(side+'Block'+str(i) for side in ('North','South') for i in range(4))
managed_urls={url+name+'.object.json' for name in managed}
level['objects']=[o for o in level['objects'] if o['definition'] not in managed_urls
                  and o['name'] not in layout['placements']]
level['triggers']=layout['hints'].copy()

def instance(name,asset,pose=None):
    components=[component('Transform',transform=pose)] if pose else []
    level['objects'].append(dict(name=name,definition=url+asset+'.object.json',instanced_components=components))

def flush(name):
    if name not in ('SlidingDoor','Piano'):
        instance(name,name)
    export_mesh(name)

def export_mesh(name):
    write_obj(name,faces)
    submeshes=[mesh(name+'.obj')]
    if panes:
        write_obj(name+'Glass',panes)
        submeshes.append(dict(mesh(name+'Glass.obj'),material=url+'pane.material.json'))
        panes.clear()
    save_object(name,submeshes)
    shapes.clear()
    faces.clear()

def write_obj(name,faces):
    indices=sum(3*(len(p)-2) for p,*_ in faces)
    if not 0<indices<65536:
        raise ValueError(f'{name}: {indices} OBJ indices outside engine limits')
    with (out/(name+'.obj')).open('w') as f:
        if any(len(uv[0])==3 for _,_,_,uv,_ in faces):
            f.write('o wind\n')
        # OBJ has independent position, UV and normal streams. Share all three within each block.
        streams = {key:{} for key in ('v','vt','vn')}
        def index(key,values):
            stream=streams[key]
            if values not in stream:
                stream[values]=len(stream)+1
                f.write(key+' '+' '.join(f'{v:.6f}'.rstrip('0').rstrip('.') for v in values)+'\n')
            return stream[values]
        for points,n,_,uv,_ in faces:
            normal=index('vn',n)
            corners=[f"{index('v',p)}/{index('vt',t)}/{normal}" for p,t in zip(points,uv)]
            for k in range(2,len(corners)):
                f.write(f'f {corners[0]} {corners[k-1]} {corners[k]}\n')

def save_object(name,submeshes):
    parts=[component('Transform',transform=transform()),component('Mesh',mesh_res=dict(sub_meshes=submeshes))]
    if name=='NightWindows' or (name.startswith('Market') and name.endswith('Lights')):
        parts[1]['$context']['mesh_res']['sub_meshes'][0]['material']=url+'night.material.json'
        parts.append(component('WorldLayer',alternate=False))
    if name=="SlidingDoor":
        parts.extend([component('Door'),component('Lua',script_file='asset/scripts/sliding_door.lua')])
    if name=='Piano':
        parts.extend([component('AudioSource',play_on_start=False,spatial=True,volume=.9),
                      component('Lua',script_file='asset/scripts/piano.lua')])
    if shapes:
        parts.append(component('RigidBody',rigidbody_res=dict(actor_type=1,inverse_mass=0,shapes=shapes)))
    save(out/(name+'.object.json'),dict(components=parts))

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

def glazing(x,y,z,width,height,depth,count,wood,along_y=False):
    # One two-sided quad per opening; the wood hides its edges.
    def bar(u,v,w,h):
        if along_y:
            box(x,y+u,z+v,depth,w,h,wood)
        else:
            box(x+u,y,z+v,w,depth,h,wood)
    pitch=(width-.06)/count
    rng=random.Random(f'{x}:{y}:{z}:{along_y}')
    marked=rng.sample(range(count),rng.randint(1,count//2))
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

# A single mesh and collision shape are shared by all the sliding shop fronts.
box(0,0,.325,2.08,.095,.65,'wood')
glazing(0,0,1.505,2.08,1.71,.095,4,'wood')
for side in [-1,1]:
    for z in [.69,1.44,2.23]:
        box(0,side*.06,z,2.055,.032,.055,'cedar')
    box(-.97,side*.074,1.1,.048,.055,.34,'brass')
collider(0,0,1.18,2.08,.16,2.36)
flush('SlidingDoor')

def tree(x,y,h):
    wind=sway(0,h*1.25,h*.084)
    rings(x,y,[(0,.24,.23),(h*.8,.12,.13)],'wood',wind=wind)
    for j in range(7):
        a=j*2.4
        puff(x+cos(a)*h*.21,y+sin(a)*h*.21,h*(.55+j*.067),h*.34,h*.32,h*.3,
             ['pine','leaf','leaf','pine','leaf','lime','leaf'][j],wind=wind)

def room(x,s,h,wall,kind):
    # Local depth starts at the street edge. Interior furniture leaves the central aisle clear.
    def place(dx,depth,z,w,d,height,color,solid=False):
        box(x+dx,s*depth,z,w,d,height,color)
        if solid:
            collider(x+dx,s*depth,z,w,d,height)

    place(0,7.2,-.04,7,6.44,.12,'cedar')
    place(0,7.25,2.94,7,6,.14,'cream',True)
    # Cut only the visual wall. One continuous collider still closes each span.
    def span(dx,depth,width,thickness,bottom,centers,rows,w,wh,count,along_y=False):
        cx,cy=x+dx,s*depth
        def strip(left,right,low,high):
            u,z=(left+right)/2,(low+high)/2
            if along_y:
                box(cx,cy+u,z,thickness,right-left,high-low,wall)
            else:
                box(cx+u,cy,z,right-left,thickness,high-low,wall)
        size=(thickness,width) if along_y else (width,thickness)
        collider(cx,cy,(bottom+h)/2,*size,h-bottom)
        for z in rows:
            strip(-width/2,width/2,bottom,z-wh/2)
            left=-width/2
            for u in centers:
                strip(left,u-w/2,z-wh/2,z+wh/2)
                glazing(cx if along_y else cx+u,cy+u if along_y else cy,z,w,wh,
                        thickness+.04,count,'beam' if along_y else 'wood',along_y)
                left=u+w/2
            strip(left,width/2,z-wh/2,z+wh/2)
            bottom=z+wh/2
        strip(-width/2,width/2,bottom,h)

    span(0,10.14,7,.22,0,[-1.81,1.81],[1.75],2.27,1.35,3)
    span(0,4.25,2.08,.24,2.39,[0],[3.94] if h>4 else [],2.07,1.32,4)
    for side in [-1,1]:
        span(side*3.4,7.25,6,.2,0,[0],[1.5,4.1] if h>4 else [1.5],2.1,1.35,4,True)
        span(side*2.27,4.25,2.46,.21,0,[side*.05],[1.55,3.94] if h>4 else [1.55],2.07,1.32,4)
        place(side*2.27,4.13,.42,2.46,.07,.84,'cedar')
        place(side*1.065,4.25,1.18,.09,.37,2.36,'beam')
        place(side*3.27,7.2,.37,.1,5.7,.74,'wood')
    for j in range(15):
        place(0,4.42+j*.39,.024,6.6,.012,.008,'wood')
    for j in range(5):
        place(0,4.9+j*1.16,2.8,6.68,.12,.16,'beam')
    for dx in [-1.52,1.52]:
        place(dx,7.22,2.57,.028,.028,.52,'ink')
        rings(x+dx,s*7.22,[(2.32,.36,.36),(2.56,.11,.11)],'brass')
        puff(x+dx,s*7.22,2.32,.17,.17,.1,'white')
    place(0,9.995,1.65,2.16,.09,1.22,'beam')
    place(0,9.93,1.65,2,.07,1.06,'sky')
    place(0,9.88,1.36,2,.04,.46,'sea')
    place(-.49,9.845,1.91,.38,.04,.31,'chalk')
    for j in range(3):
        place(.26+j*.22,9.84,1.55,.31,.05,.18+j*.08,'hill')

    def table(dx,depth,w,d,z):
        place(dx,depth,z,w,d,.12,'wood')
        collider(x+dx,s*depth,z/2,w,d,z)
        for i in [-1,1]:
            for j in [-1,1]:
                place(dx+i*(w/2-.1),depth+j*(d/2-.1),z/2,.105,.105,z,'beam')

    if kind in ('market','books'):
        for side in [-1,1]:
            place(side*2.89,7.5,1.03,.72,4.15,2.06,'beam',True)
            for row in range(4):
                z=.26+row*.46
                place(side*2.48,7.5,z,.24,4.12,.075,'cedar')
                for j in range(13):
                    color=random.choice(['red','cream','pine','gold','blue','mint'])
                    height=random.uniform(.23,.37) if kind=='books' else .24
                    place(side*2.48,5.7+j*.3,z+.05+height/2,.2,.23,height,color)
                    place(side*2.37,5.7+j*.3,z+.16,.023,.22,.047,'white')
        table(0,8.69,3.55,.89,.89)
        place(.98,8.65,1.1,.56,.47,.32,'stone')
        place(.98,8.41,1.16,.39,.035,.13,'ink')
        for i in range(6):
            place(-1.4+i*.24,8.52,1.06,.17,.22,.19,'gold' if i%2 else 'red')
    elif kind=='studio':
        place(0,9.32,1.31,4.31,.11,2.59,'blue',True)
        place(0,8.03,.53,.75,.65,1.06,'wood',True)
        for side in [-1,1]:
            place(side*2.06,7.48,.91,.08,.08,1.82,'steel',True)
            puff(x+side*2.06,s*7.48,1.98,.52,.25,.51,'chalk')
        table(-1.4,5.87,.75,.56,1.16)
        place(-1.4,5.87,1.38,.56,.33,.37,'ink')
        place(-1.4,6.13,1.38,.28,.24,.24,'slate')
    elif kind=='cafe':
        for side in [-1,1]:
            for depth in [5.85,8.5]:
                table(side*2.18,depth,1.42,1.03,.74)
                for j in [-1,1]:
                    place(side*2.18,depth+j*.78,.27,1.36,.41,.54,'clay',True)
                    rings(x+side*2.18,s*(depth+j*.25),[(.81,.12,.12),(.91,.18,.18)],'white')
                place(side*2.62,depth,.95,.11,.11,.28,'red')
    else:
        for i in [-1,1]:
            for j in [-1,1]:
                place(i*1.41,7.36+j*1.11,.044,2.77,2.17,.032,'grass')
                place(i*1.41,7.36+j*1.11,.066,2.68,2.09,.019,'cream')
        table(0,7.73,2.13,1.17,.41)
        for i in [-1,1]:
            place(i*1.53,7.73,.13,.64,.68,.13,'blueCloth')
        place(2.41,9.53,.58,1.41,.78,1.16,'wood',True)
        for j in range(3):
            place(2.41,9.12,.24+j*.34,1.26,.06,.27,'cedar')
            place(2.41,9.07,.24+j*.34,.13,.04,.05,'brass')
        puff(x,s*7.73,.58,.19,.16,.15,'pine')

def house(x,s,h,wall,roof,sign):
    y=s*7.25
    def front(dx,depth,z,w,d,height,c,wind=None):
        box(x+dx,s*(4.25-depth),z,w,d,height,c,wind=wind)
    title,kind=layout['shops'].get(sign,['Residence','home'])
    room(x,s,h,wall,kind)
    footprint('shop' if sign else 'home',x,y,7,6,floor=(0,0))
    door='SlidingDoor'+('N' if s>0 else 'S')+str(x)
    instance(door,'SlidingDoor',transform(x,s*4.48,0))
    level['triggers'].append(dict(center=vec(x,s*4.48,0),radius=2.08,target=door,
        offset=vec(2.14,0,0),duration=.52,prompt='Open  /  '+title,reverse_prompt='Close  /  '+title,
        clearance=vec(3.55,.49,2.4),blocked_prompt='Step clear of the doorway'))
    for side in [-1,1]:
        box(x,y+side*1.76,h+.51,7.9,3.84,.19,roof,-side*.38)
        for j in range(10):
            box(x,y+side*(.22+j*.36),h+1.29-j*.144,7.94,.075,.07,'slate' if roof=='tile' else 'wood')
        a=x+side*3.5
        p=[(a,y-3,h),(a,y+3,h),(a,y,h+1.24)]
        face(wall,*(p if side>0 else p[::-1]))
    box(x,y,h+1.28,8,.26,.24,roof)
    for dx in [-3.45,-1.22,1.22,3.45]:
        front(dx,.05,h/2,.14,.16,h,'beam')
    for z in [2.46,h-.15]:
        front(0,.08,z,7.1,.15,.13,'beam')
    for dx in [-2.32,0,2.32]:
        for z in ([1.55,3.94] if h>4 else [1.55]):
            door=dx==0 and z<2
            if door: continue
            front(dx,.13,z-.21,2.07,.05,.055,'beam')
            if z>3:
                front(dx,.36,3.73,2.18,.08,.08,'beam')
                for j in range(9):
                    front(dx-1+j*.25,.36,3.48,.045,.05,.5,'wood')
    box(x,s*3.84,2.65,7.48,1.12,.14,roof,s*.28)
    facades(x,s,h,sign,kind)
    if sign:
        front(-s*2.96,1.29,2.95,.17,.54,1.65,sign)
        front(-s*2.96,.66,3.36,.09,1.29,.07,'beam')
        cloth=drape(2.39,.34,.092)
        for j in range(5):
            front(j*.41-.82,.39,2.22,.39,.046,.34,'blueCloth' if sign!='潮風食堂' else 'redCloth',cloth)
            front(j*.41-.82,.42,2.11,.39,.02,.035,'chalk',cloth)
    for dx in [-2.5,-1.92,2.84]:
        a,b=x+dx,s*3.79
        rings(a,b,[(.03,.15,.15),(.38,.23,.23)],'clay')
        wind=sway(.38,.4,.078)
        puff(a,b,.51,.27,.27,.23,'leaf',wind=wind)
        for j in range(3):
            puff(a+.14*cos(j*2),b+.14*sin(j*2),.7,.09,.08,.085,random.choice(['pink','gold','white']),wind=wind)

for s in [-1,1]:
    lots=layout['north' if s>0 else 'south']
    for i,(kind,x,*style) in enumerate(lots):
        if kind=='lane':
            junction(x,s,layout['heights'][str(s)])
        else:
            box(x,s*7.44,-.31,10,6.62,.53,'grass')
            collider(x,s*7.44,-.53,10,6.62,1)
            for edge in [-1,1]:
                collider(x+edge*4.25,s*4.23,1.5,1.52,.22,3)
                box(x+edge*4.25,s*4.23,.48,1.52,.22,.96,'stone')
            house(x,s,*style)
            tree(x+4.35,s*5.7,random.uniform(3,5))
        # Group neighbours, not the whole town: keep frustum/shadow culling local.
        if i%3==1 or i==len(lots)-1:
            flush(('North' if s>0 else 'South')+'Block'+str((i+1)//3))
    lanes(s,layout,flush)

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
    if look not in looks or name==level['character_name']:
        raise ValueError(f'Invalid placement {name}: {look}')
    instance(name,look,pose)
(root/'maps').mkdir(exist_ok=True)
save(root/'maps/narusaka.minimap.json',dict(areas=map_areas,labels=layout['map_labels'],navigation=navigation))

# Night inherits the same doors, triggers and collision. All switchable
# surfaces and lights belong to A, leaving the underlying street on both layers.
def night_street():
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
        for row in range(256):
            k = 1-.47*((row-112)/145)**2
            color = tuple(round(c*k) for c in rgb)
            emission.paste(color,(u*256,v*256+row,u*256+256,v*256+row+1))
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
            if kind=='lane':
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
            for dx in (-1.52,1.52):
                puff(x+dx,s*7.22,2.31,.18,.18,.11,'lamp')
            light('Room'+key,x,s*7.18,2.21,(200,111,49),False)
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

# Looks and placements share a rig. Bake each gait once, regardless of population.
skeleton=url+'Ritsu.skeleton.json'
save(out/'Ritsu.skeleton.json',dict(bones_map=bones,is_flat=True,in_topological_order=True))
save(out/'Ritsu.skeleton_map.json',dict(convert=list(range(len(bones)))))
save(out/'Ritsu.skeleton_mask.json',dict(skeleton_file_path=skeleton,enabled=[1]*len(bones)))
for stem, clip in library(catalog).items():
    save(out/(stem+'.animation_clip.json'),clip,True)
for actor,recipe in looks.items():
    bake(actor,recipe,root)

bake_market(root,save,export_mesh,glazing)

