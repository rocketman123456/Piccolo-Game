"""Bake the two Kitayama maps. North is +Y, distances in metres."""
import json
import random
from math import atan2, cos, hypot, sin, pi
from pathlib import Path

from buildings import plot_grid, sloped_panel
from character_asset import component, mesh, url
from geometry import box, collider, face, faces, puff, rings, shapes, sway, transform, vec, write_obj
from environment_models import emit
from level_bake import merge_level

root = Path(__file__).resolve().parents[1] / 'asset'
out = root / 'objects/narusaka'
HOUSE_PLOT = (-14,6,6,10)


def save(path, data):
    path.write_text(json.dumps(data, ensure_ascii=False, indent=2, separators=(',', ':'))+'\n', encoding='utf8')


def export(name, destination=out):
    name = 'Kitayama'+name
    write_obj(destination, name, faces)
    parts = [component('Transform', transform=transform()),
             component('Mesh', mesh_res=dict(sub_meshes=[mesh(name+'.obj')]))]
    if shapes:
        parts.append(component('RigidBody', rigidbody_res=dict(actor_type=1, inverse_mass=0, shapes=shapes)))
    save(destination/(name+'.object.json'), dict(components=parts))
    faces.clear()
    shapes.clear()


def shrine(ruin,spec):
    # Raised veranda: the ramp's upper surface joins the deck, not the bottom of its slab.
    box(0,0,.29,8.5,5.5,.58,'road')
    box(0,0,.64,8.8,5.8,.16,'beam')
    collider(0,0,.31,8.8,5.8,.76)
    rise,run=.72,2.1
    angle=atan2(rise,run)
    collider(0,-2.9-run/2+.08*sin(angle),rise/2-.08*cos(angle)-.03,2.12,hypot(run,rise),.16,angle)
    for i in range(6):
        h=rise*(i+1)/6
        box(0,-5+(i+.5)*run/6,h/2,2.12,run/6,h,'stone')
    def wall(x,y,w,d,*,between_walls=False):
        box(x,y,2.03,w,d-.36 if between_walls else d,2.62,spec['wall'])
        collider(x,y,2.08,w,d,2.72)
    wall(0,2.43,7.7,.18)
    box(0,.42,3.41,7.7,4.2,.14,'beam')
    collider(0,.42,3.41,7.7,4.2,.14)
    for i in range(-18,19):
        if abs(i)>=6:
            box(i*.2,-1.72,2,.185,.12,2.48,('wood','cedar','beam')[i%3])
    for s in (-1,1):
        wall(s*3.76,.42,.18,4.2,between_walls=True)
        wall(s*2.46,-1.59,2.78,.18)
        collider(s*2.9,-2.78,1.09,2.98,.18,.74)
        for x in (1.22,3.7):
            collider(s*x,-2.52,2.1,.31,.31,3.1)
            box(s*x,-2.52,2.1,.31,.31,3.1,'wood' if ruin else 'red')
            box(s*x,-2.52,.87,.39,.39,.32,'dark')
        for j in range(7):
            if ruin and s==1 and j in (2,3,4): continue
            box(s*(1.86+j*.39),-2.8,1.07,.1,.11,.72,'clay')
        box(s*3,-2.8,1.42,2.6,.16,.13,'beam' if ruin else 'red')
        box(s*2.45,-1.85,2.42,1.94,.11,.58,'ink')
        for i in range(9): box(s*(1.61+i*.21),-1.945,2.42,.055,.08,.58,'cedar')
    box(0,-2.5,3.24,8.9,.45,.37,'beam')
    box(0,-2.8,3.22,3.2,.14,.14,'cream')
    for i in (-2,-1,1,2):
        box(i*.58,-2.81,3.02,.15,.035,.35,'ivory',.22)
        box(i*.58+.07,-2.85,2.81,.15,.035,.18,'ivory',-.25)
    rings(-2.35,-2.94,[(2.71,.2,.2),(2.98,.13,.13),(3.12,.04,.04)],'brass')
    box(-2.35,-2.94,2.04,.07,.07,1.4,'cream')
    box(-2.35,-2.94,1.39,.16,.16,.27,'redCloth')
    for z,w,d,h,c in ((.91,1.45,.56,.49,'cedar'),(1.19,1.6,.68,.1,'beam')):
        box(0,1.87,z,w,d,h,c)
    for i in range(-5,6): box(i*.125,1.87,1.27,.06,.61,.06,'wood')
    collider(0,1.87,1,1.6,.68,.59)
    # Two pitches and turned eaves, with gaps in the outer tile courses.
    for s in (-1,1):
        face('beam',(4*s,-3.6*s,3.43),(4*s,3.6*s,3.43),(4*s,0,5.62))
        for i in range(-12,13):
            x=i*.42
            lift=.36*(abs(i)/12)**5
            course = [(s*y,5.93-.72*y+.046*y*y+lift) for y in (j*.56 for j in range(8))]
            for j in range(7):
                if ruin and s<0 and (i,j) in ((7,6),(8,6),(8,5),(-11,6),(-5,6)): continue
                color=spec['roof'] if (i+j)%7 else 'dark'
                if ruin and (i*7+j*13)%23<4: color='pine'
                sloped_panel(x,.42,course[j],course[j+1],.16,color)
                if j==6:
                    a,b=course[j:j+2]
                    sloped_panel(x,.42,(a[0],a[1]-.16),(b[0],b[1]-.16),.22,'beam')
        box(5.14*s,0,6.3,.23,.35,.63,'brass')
    box(0,0,6.04,10.6,.44,.34,'ink')
    if ruin:
        for x in (-3.8,3.7,2.8,-2.6): puff(x,-2.83,.29,.72,.48,.44,'leaf')


def fixtures():
    for s in (-1,1):
        x=s*2.26
        rings(x,0,[(0,.41,.41),(.43,.36,.36),(.44,.25,.25),(4.52,.19,.19)],'clay',10)
        rings(x,0,[(0,.44,.44),(.52,.39,.39)],'dark')
        box(s*3.15,0,4.77,.76,.54,.23,'ink')
    for z,w,h,c in ((3.51,5.88,.22,'clay'),(4.34,6.55,.32,'clay'),(4.62,7.12,.26,'ink')):
        box(0,0,z,w,.48,h,c)
    box(0,-.29,3.98,.67,.14,1.02,'beam')
    for z in (3.8,4.12): box(0,-.37,z,.22,.04,.16,'brass')
    for i in range(-9,10):
        x=i*.23
        z=2.95+.09*x*x
        box(x,0,z,.24,.09,.095,'cream')
        if i%3==0: box(x,0,z-.19,.11,.04,.34,'whiteCloth',.26)
    for x in (-2.26,2.26): collider(x,0,2,.62,.62,4)
    export('Gate')
    for z,w,h,c in ((.1,.85,.2,'road'),(.28,.6,.17,'stone'),(.73,.32,.82,'road'),
                    (1.16,.75,.14,'stone'),(1.44,.49,.48,'cream'),(1.72,.91,.13,'dark')):
        box(0,0,z,w,w,h,c)
    for x in (-.25,.25):
        for y in (-.25,.25): box(x,y,1.46,.08,.08,.52,'road')
    rings(0,0,[(1.78,.63,.63),(2,.17,.17),(2.17,.09,.09)],'road',4)
    collider(0,0,1,.61,.61,2)
    export('Lantern')


def farm_models():
    box(0,0,.13,1.52,.9,.2,'beam')
    box(0,0,.24,1.4,.8,.03,'hair')
    for sign in (-1,1):
        for i in range(3):
            box(0,sign*.43,.32+i*.2,1.5,.08,.19,'cedar' if i!=1 else 'wood')
            box(sign*.71,0,.32+i*.2,.08,.8,.19,'wood')
        for y in (-.44,.44):
            box(sign*.65,y,.44,.14,.12,.8,'beam')
            for z in (.2,.7): box(sign*.65,y*1.15,z,.045,.025,.045,'brass')
        box(sign*.42,.46,.83,.22,.12,.1,'steel')
    box(0,-.49,.52,.53,.06,.35,'cream')
    rings(0,-.54,[(.39,.03,.02),(.58,.1,.02)],'clay')
    for s in (-1,1): puff(s*.07,-.54,.62,.1,.025,.05,'leaf')
    collider(0,0,.46,1.5,.95,.92)
    export('SaleBox')
    for i in range(4): box(0,-.125-i*.25,.07,1.58,.245,.14,'cedar' if i%2 else 'wood')
    for s in (-1,1): box(s*.65,-.5,.07,.135,1.03,.18,'beam')
    box(0,-1,.025,.2,.06,.23,'brass')
    box(0,-1.04,0,.07,.03,.06,'ink')
    export('SaleLid')
    crop_models()


def crop_models(stages=('Dry','Wet','SeedDry','SeedWet','SproutDry','SproutWet','Turnip','Carrot',
                       'Tomato','Corn','Cabbage','Pumpkin')):
    for stage in stages:
        wet=stage.endswith('Wet')
        box(0,0,.013,1.96,1.96,.06,'hair' if wet else 'wood')
        for x in (-.64,0,.64):
            box(x,0,.053,.54,1.86,.065,'beam' if wet else 'cedar')
            for y in (-.55,0,.55):
                if wet: box(x+.19,y,.087,.025,.18,.008,'glint')
                if stage.startswith('Seed'): puff(x,y,.09,.08,.055,.04,'cream')
                if stage=='Tomato':
                    box(x,y,.31,.045,.045,.46,'pine')
                    for s in (-1,1):
                        puff(x+s*.115,y,.34+s*.065,.12,.12,.115,'red')
                        puff(x+s*.105,y,.45+s*.065,.105,.075,.035,'leaf')
                elif stage=='Corn':
                    box(x,y,.42,.06,.06,.68,'pine')
                    puff(x+.075,y,.58,.09,.09,.21,'gold')
                    for s in (-1,1): puff(x+s*.085,y,.34,.10,.06,.22,'leaf')
                elif stage=='Cabbage':
                    puff(x,y,.245,.185,.185,.17,'lime')
                    for i in range(5):
                        a=2*pi*i/5
                        puff(x+.135*cos(a),y+.135*sin(a),.17,.115,.115,.105,'leaf')
                elif stage=='Pumpkin':
                    for i in range(6):
                        a=pi*i/3
                        puff(x+.11*cos(a),y+.11*sin(a),.225,.135,.135,.14,'clay' if i%2 else 'gold')
                    box(x,y,.37,.06,.06,.115,'pine')
                if stage.startswith('Sprout') or stage in ('Turnip','Carrot'):
                    z=.12
                    if stage=='Turnip':
                        puff(x,y,.19,.19,.19,.17,'chalk')
                        z=.35
                    elif stage=='Carrot':
                        rings(x,y,[(.07,.08,.08),(.28,.145,.145),(.32,.11,.11)],'clay')
                        z=.32
                    for s in (-1,1): puff(x+s*.085,y,z+.05,.12,.06,.08,'lime' if s==1 else 'leaf')
                    if z>.2: puff(x,y,z+.13,.06,.07,.16,'leaf')
        export('Farm'+stage)


class Map:
    def __init__(self, name, spawn):
        self.name=name
        self.objects=[]
        self.hints=[]
        self.rng=random.Random(name)
        self.place('Ritsu',*spawn)

    def place(self, asset,x,y,instance=None,*,shared=False):
        pose=transform(x,y,0)
        player=asset=='Ritsu'
        if player: pose['rotation'].update(w=0,z=1)
        key=asset if player or shared else 'Kitayama'+asset
        self.objects.append(dict(name=instance or (key if player else key+str(len(self.objects))),
            definition=url+key+'.object.json',instanced_components=[component('Transform',transform=pose)]))

    def hint(self,x,y,text,key='',radius=2):
        self.hints.append(dict(center=vec(x,y,0),radius=radius,prompt=text,id=key))

    def portal(self,x,y,trigger_y,key,prompt,radius):
        self.place('Gate',x,y)
        gate=self.objects[-1]
        gate['instanced_components'].append(component('Lua',script_file='asset/scripts/portal.lua'))
        self.hint(x,trigger_y,prompt,key,radius)
        self.hints[-1]['target']=gate['name']

    def block(self,name):
        export(name)
        self.place(name,0,0)

    def forest(self,half):
        for s in (-1,1):
            collider(s*(half+.5),0,2,1,2*half+2,5)
            collider(0,s*(half+.5),2,2*half+2,1,5)
            for i in range(-half,half+1,2):
                for j in (0,1):
                    a=i+self.rng.uniform(-.65,.65)
                    b=s*(half+.6+j*3+self.rng.random())
                    for x,y in ((a,b),(b,a)):
                        self.place('Cedar'+str(self.rng.randrange(3)),x,y)
                        if j==0: puff(x,y,.35,1.55,1.4,self.rng.uniform(.8,2),'pine')
        for i in range(18):
            a=i*pi/9
            radius=half*1.42+26
            rings(radius*cos(a),radius*sin(a),[(-3,23,23),(self.rng.uniform(10,22),4,4)],'hill',7)

    def minimap(self,half,areas,labels):
        save(root/'maps'/(self.name+'.minimap.json'),dict(
            areas=[('forest',-half,-half,half,half),*areas],labels=labels,
            exits=[dict(bounds=[-4.4,6,4.4,13.9],door=[0,9.5],foot=[0,5.5])]))

    def finish(self,hour,eye,target):
        path=root/'level'/(self.name+'.level.json')
        old=json.loads(path.read_text(encoding='utf8')) if path.exists() else {}
        old.setdefault('routes_url','asset/scripts/kitayama_routes.json')
        if self.name=='kitayama':
            old.setdefault('story_url','asset/scripts/kitayama_story.json')
            old.setdefault('play_mode','exploration')
        save(path,merge_level(old,dict(character_name='Ritsu',gravity=vec(z=-15),time_of_day='day',
                                      objects=self.objects,triggers=self.hints)))
        profile=json.loads((root/'global/narusaka.global.json').read_text())
        profile['start_hour']=hour
        profile['camera_config']['pose'].update(position=vec(*eye),target=vec(*target))
        if self.name=='kitayama_inner':
            env=json.loads((root/'global/narusaka.environment.json').read_text())
            env.update(fog_start=2,fog_falloff=.055,aerial_density=.012)
            for k in env['keys']: k.update(density=.046,fog_color=vec(.23,.43,.56))
            save(root/'global/kitayama_inner.environment.json',env)
            profile['environment_url']='asset/global/kitayama_inner.environment.json'
        save(root/'global'/(self.name+'.global.json'),profile)



def keepsakes(m):
    # A duty roster with one vacant hook and a pair of painted wooden tags.
    for x in (-.68,.68): box(x,0,.93,.12,.16,1.86,'beam')
    box(0,0,1.23,1.58,.14,.97,'wood')
    box(0,0,1.8,1.88,.52,.13,'tile')
    for i,x in enumerate((-.46,0,.46)):
        box(x,-.08,1.48,.34,.03,.2,'cream')
        box(x,-.105,1.48,.21,.03,.04,'ink')
        box(x,-.12,1.27,.05,.14,.05,'brass')
        if i!=1:
            box(x,-.14,1.09,.21,.05,.34,'red' if i==0 else 'blue')
            box(x,-.17,1.09,.055,.02,.18,'chalk')
    collider(0,0,.88,1.58,.23,1.76)
    export('Roster')
    m.place('Roster',-2.45,3.75,'KitayamaRoster')
    m.hint(-2.45,3,'[E]  查看旧值日牌','kitayama.roster',1.55)

    # Open maintenance ledger on a trestle table, with a red carpenter pencil.
    for x in (-.55,.55):
        for y in (-.25,.25): box(x,y,.41,.1,.1,.82,'wood')
    box(0,0,.84,1.32,.79,.11,'cedar')
    box(0,0,.91,.88,.58,.045,'greenCloth')
    for x in (-.2,.2):
        box(x,0,.95,.38,.5,.06,'chalk')
        for j in range(4): box(x,.14-j*.09,.984,.26,.018,.01,'slate')
    box(.51,0,.92,.04,.44,.04,'red')
    collider(0,0,.45,1.32,.79,.9)
    export('Ledger')
    m.place('Ledger',-7.2,5,'KitayamaLedger')
    m.hint(-7.2,4.1,'[E]  翻看修缮簿','kitayama.ledger',1.65)

    # Loan umbrellas by the old road. The blue one still carries its tag.
    for x in (-.52,.52): box(x,0,.38,.09,.48,.76,'beam')
    for y in (-.2,.2):
        for z in (.13,.61): box(0,y,z,1.07,.075,.13,'cedar')
    for x,c in ((-.29,'red'),(0,'gold'),(.29,'blue')):
        rings(x,0,[(.08,.025,.025),(.92,.135,.135),(.97,.09,.09)],c,8)
        box(x,0,1.08,.045,.045,.25,'steel')
        box(x+.055,0,1.21,.16,.055,.055,'cream')
        box(x+.11,0,1.15,.05,.055,.12,'cream')
    box(.29,-.14,.82,.13,.03,.18,'chalk')
    collider(0,0,.4,1.1,.48,.8)
    export('Umbrellas')
    m.place('Umbrellas',6.6,6.25,'KitayamaUmbrellas')
    m.hint(6.6,5.45,'[E]  检查借伞架','kitayama.umbrellas',1.6)


def trail_verge():
    # Separate stream: decoration must not reshuffle field contents or trees.
    rng=random.Random('kitayama-verge')
    for side in (-1,1):
        for _ in range(86):
            x,y=side*rng.uniform(1.46,2.86),rng.uniform(-26,5)
            if abs(y+3)<.65 or abs(y-1)<.55 or abs(y+10)<.55: continue
            h=rng.uniform(.09,.23)
            wind=sway(0,h,.035)
            for i in range(5):
                a=i*2.4
                u,v=cos(a),sin(a)
                face(('grass','lime','leaf')[i%3],(x-v*.05,y+u*.05,-.01),(x+v*.05,y-u*.05,-.01),
                     (x+.15*u,y+.15*v,h*(1-.12*i)),wind=wind)
            if rng.random()<.28:
                rings(x,y,[(0,.013,.013),(h,.013,.013)],'pine',4,wind=wind)
                for i in range(5):
                    a=i*2*pi/5
                    rings(x+.048*cos(a),y+.048*sin(a),[(h,.03,.03),(h+.04,.04,.04)],'chalk',4,wind=wind)
                rings(x,y,[(h+.02,.04,.04),(h+.055,.032,.032)],'gold',5,wind=wind)


def surface():
    m=Map('kitayama',(0,-7))
    r=m.rng
    half=28
    box(0,0,-.28,68,68,.45,'pine')
    box(0,0,-.026,56,56,.042,'leaf')
    collider(0,0,-.53,56,56,1)
    m.forest(half)
    m.block('Grove')
    m.objects[-1]['instanced_components'].append(component('AudioSource',
        clip='asset/audio/kitayama_night_theme_v1.flac',play_on_start=False,loop=True,volume=.28,spatial=False))
    m.place('Ruin',0,11)
    m.objects[-1]['instanced_components'].append(component('AudioSource',
        clip='asset/audio/narusaka_theme_v1.flac',play_on_start=True,loop=True,volume=.28,spatial=False))
    m.place('Gate',0,-3)
    for i in range(42):
        x,y,w=r.uniform(-.06,.06),5.6-i*.82,r.uniform(2.4,2.72)/2
        pigment='stone' if i%5 else 'road'
        # Recess the corners and bevel the lip, keeping the walking plane unchanged.
        lower=[(x+u,y+v,.008) for u,v in ((-w+.09,-.385),(w-.09,-.385),(w,-.30),(w,.30),
                                          (w-.09,.385),(-w+.09,.385),(-w,.30),(-w,-.30))]
        top=[(x+.98*(a-x),y+.93*(b-y),.0355) for a,b,_ in lower]
        face(pigment,*top)
        for j in range(8):
            a,b=lower[j-1],lower[j]
            face(pigment,a,b,top[j],top[j-1])
            face(pigment,(*a[:2],-.02),(*b[:2],-.02),b,a)
    trail_verge()
    for x in range(5,15): box(x,9,0,.93,1.52,.05,'road')
    areas=[('trail',-1.35,-half,1.35,7),('trail',4,8,14,10),('shrine',-4.4,8,4.4,14)]
    for s in (-1,1):
        for y in (-22,-15,-10,1,6): m.place('Lantern',s*1.95,y)
        left=-23 if s<0 else 3
        areas.append(('field',left,-20,left+20,4))
        for x in range(left+1,left+20,2):
            for y in range(-19,4,2):
                cover=r.choices(('Meadows','PlotSod','PlotStone','PlotBranch','PlotStump','PlotSoil'),
                                weights=(42,22,10,10,5,11))[0]
                m.place(cover,x,y,f'KitayamaPlot_{x}_{y}')
        for y in range(-22,25,5):
            x=s*r.uniform(24,26)
            m.place('Cedar0',x,y)
            collider(x,y,2,.72,.72,4)
        for i in range(18):
            x,y=s*r.uniform(6,23),r.uniform(16,26)
            if abs(x-HOUSE_PLOT[0])<HOUSE_PLOT[2]/2+1:
                y=max(y,HOUSE_PLOT[1]+HOUSE_PLOT[3]+1)
            m.place('Cedar'+str(i%3),x,y)
            collider(x,y,2,.72,.72,4)
            puff(x,y,.15,.91,.8,.51,'grass')
    # Tool rack and a collapsed fence at the edge of the clearing.
    for x in (-5.6,-4): box(x,5,.62,.14,.16,1.24,'beam')
    for z in (.31,.9): box(-4.8,5,z,2,.15,.14,'cedar')
    for i in range(3):
        x=-5.25+i*.46
        box(x,4.8,.63,.072,.08,1.31,'wood',-.24)
        box(x,4.66,1.19,.36,.14,.23,'steel')
        box(x,4.66,1.07,.36,.14,.055,'stone')
    collider(-4.8,5,.6,2,.45,1.2)
    for x in range(6,14,2):
        box(x,-21,.42,.16,.2,.91,'wood')
        if x!=10: box(x+1,-21,.62,2.08,.14,.16,'cedar')
    m.hint(-4.8,4,'[E]  工具架 · 补领种子','kitayama.tools')
    m.hint(0,5.5,'北山废神社  /  铃绳已经磨断，屋顶还缺了几片瓦。','kitayama.shrine')
    m.hint(0,-26,'南侧石阶  /  通往旧住宅区 · 本版未开放','kitayama.south')
    m.portal(12,10,9,'kitayama.enter','沿神社旁的旧路进入里世界',2.6)
    m.block('Approach')
    for species,suffix,x,y in [('Cat','',-1.85,-4.65),('Dog','',1.18,-1.7),('Fox','',6,8.5),
                                ('Rabbit','West',-7,6.6),('Rabbit','East',-6.3,6.15)]:
        m.place(species,x,y,'Kitayama'+species+suffix,shared=True)
    keepsakes(m)
    m.place('SaleBox',3.6,5.8,'KitayamaSaleBox')
    m.place('SaleLid',3.6,6.26,'KitayamaSaleLid')
    m.objects[-1]['instanced_components'][0]['$context']['transform']['position']['z']=.83
    m.hint(3.6,4.55,'[E]  打开售卖箱','kitayama.sale',1.75)
    m.place('PlotSoil',0,0,'KitayamaHeldTool')
    m.objects[-1]['instanced_components'][0]['$context']['transform']['position']['z']=-20
    # Mark the grass below finished floor level. Leave the farm and the forest intact.
    x,y,w,d=HOUSE_PLOT
    plot_grid(0,d/2,w,d)
    export('HousePlot')
    m.place('HousePlot',x,y,'KitayamaHousePlot')
    areas.append(('home',x-w/2,y,x+w/2,y+d))
    m.minimap(half,areas,[(x,y+d/2,'自建宅地'),(0,17,'废神社'),(-13,-8,'西荒地'),(13,-8,'东荒地'),
                          (12,14,'旧路'),(-6,6,'工具架'),(0,-24,'南出口')])
    m.finish(15.6,(-7,-28,20),(0,-1,0))


def inner():
    m=Map('kitayama_inner',(-8,-9))
    half=24
    box(0,0,-.24,60,60,.46,'pine')
    collider(0,0,-.53,48,48,1)
    m.forest(half)
    m.block('MistWood')
    m.place('Hall',-8,2)
    m.objects[-1]['instanced_components'].append(component('AudioSource',
        clip='asset/audio/kitayama_inner_theme_v1.flac',play_on_start=True,loop=True,volume=.28,spatial=False))
    m.portal(-8,-12,-12,'kitayama.return','穿过鸟居，回到表世界',2.4)
    m.hint(-8,-2.5,'旧神社  /  风停了，铃绳却还在摇。')
    # A dogleg trail between two rocky spurs leads to the northeast camp.
    paths=((-8,-10,3,18),(3,-5,22,2.8),(14,3,3,16),(14,14,12,10),
           (-16,-5,10,3),(-19,4,3,18),(-14,13,12,3))
    for i,(x,y,w,d) in enumerate(paths):
        rings(x,y,[(-.02,w*.63,d*.63),(.012+i*.002,w*.61,d*.61)],'slate',9)
    for x,y in [(-8,-7),(-8,-3),(14,-5),(14,1),(14,7),(-19,1),(-19,9)]: m.place('Gate',x,y)
    for i in range(12):
        m.place('Lantern',-5+i*1.05,-6.7 if i%2 else -3.3)
    for x,y,w,d in ((4,9,8,22),(12,-16,21,10),(-10,19,18,6),(21,0,4,16),(-17,-16,9,8)):
        collider(x,y,2,w,d,5)
        for j in range(12):
            a=x+m.rng.uniform(-.42,.42)*w
            b=y+m.rng.uniform(-.42,.42)*d
            puff(a,b,.6,2,2,m.rng.uniform(1.5,4),'dark' if j%2 else 'tile')
            if j%2: m.place('Cedar2',a,b)
    for i in range(10): puff(14+cos(i*pi/5),14+sin(i*pi/5),.12,.33,.31,.22,'stone')
    for y in (13.8,14.2): box(14,y,.14,1.38,.21,.21,'beam')
    m.hint(14,14,'雾林营地  /  石圈里只剩冷灰。',radius=3)
    m.block('Pass')
    m.finish(5.65,(-5,-25,19),(0,2,0))


if __name__=='__main__':
    fixtures()
    from farm_tools import bake_tools
    bake_tools(out)
    farm_models()
    catalog=json.loads((root.parent/'data/prefabs.json').read_bytes())
    for name,spec in catalog['environment'].items():
        if name.startswith('Kitayama'):
            emit(name,spec)
            export(name.removeprefix('Kitayama'))
    for kind,spec in catalog['kitayama'].items():
        shrine(kind=='Ruin',spec)
        export(kind)
    surface()
    inner()
    save(root/'world/kitayama.world.json',dict(name='Kitayama',default_level_url='asset/level/kitayama.level.json',
        level_urls=['asset/level/kitayama.level.json','asset/level/kitayama_inner.level.json']))
