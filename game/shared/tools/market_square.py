"""Standalone market square. Uses the district's baked palette, rig and light swatches."""
from math import cos, sin, pi
from random import Random
from character_asset import component, url
from buildings import Building, component as building_part, emit_component, emit_building, sloped_panel
from interiors import fixture, market_room, pendants, stall_goods
from geometry import box, collider, drape, puff, rings, transform, vec
from environment_models import blossom


# Sign, awning, vendor, pitch. Local front is -Y, like the character rig.
GOODS = [
    ('鳴坂商店','greenCloth','果蔬','今天的蜜柑很甜，挑沉一点的，汁水多。'),
    ('魚屋','blueCloth','鲜鱼','这筐竹荚鱼刚从港口送来，烤的时候撒一点盐就够了。'),
    ('パン','brownCloth','面包','红豆面包还有一炉，等会儿就能闻到香味。'),
    ('ラムネ','redCloth','汽水','拇指按着瓶口，等气泡消下去再松手。'),
    ('氷','blueCloth','刨冰','西瓜味还是蜜瓜味？两种糖浆都要也行。'),
    ('牛乳','greenCloth','牛奶','空瓶放到右手边的木箱里，我给你退押金。'),
]
COLUMNS = (3, 8, 13, 21, 26, 31)
ROWS = (3.6, 10.7, 17.8, -3.6, -10.7, -17.8)
STRINGS = (2, 8, 14, 20, 26, 32)
GATE_OFFSETS = (2.03, 3.58)


def stall(kind,spec):
    sign,trim = GOODS[kind][0],spec['trim']
    # Booth opens at both sides behind the counter. The back bench closes the rear.
    for side in (-1,1):
        for y in (-1,1):
            emit_component(building_part('build_wall',.125,.125,2.5,spec['post']),side*1.875,y,0)
    emit_component(building_part('build_roof',4,2.25,.125,'wood'),0,0,2.625)
    box(0,1.06,1.96,3.78,.06,1.02,trim)
    for i in range(11):
        x = (i-5)*.4
        cloth = 'whiteCloth' if spec['striped'] and i%2 else trim
        for side in (-1,1):
            sloped_panel(x,.4,(0,3.14),(side*1.57,2.62),.09,cloth)
            box(x,side*1.54,2.44,.397,.045,.32,cloth,wind=drape(2.60,.32,.042))
    box(0,-1.59,2.52,1.81,.09,.57,'beam')
    box(0,-1.646,2.52,1.72,.03,.49,sign)


def square(rng):
    box(17,0,-.18,48,48,.36,'stone')
    collider(17,0,-.53,48,48,1)
    for i in range(1,24):
        box(-7+i*2,0,.001,.018,48,.002,'slate')
        box(17,-24+i*2,.002,48,.018,.002,'slate')
    for side in (-1,1):
        for y in ROWS[:3]:
            box(17,side*(y-1.52),.006,38,.115,.008,'cream')
        # Continue through the gates to a short paved lane, bounded by the next shop row.
        x=17+side*26
        box(x,0,-.18,4,12,.36,'stone')
        collider(x,0,-.53,4,12,1)
        for edge in (-1,1):
            box(x,edge*3.72,.007,4,.12,.006,'cream')
        for i in range(1,4):
            box(17+side*(24+i),0,.002,.025,12,.004,'slate')
    for i in range(18):
        a=i*pi/9
        puff(17+61*cos(a),61*sin(a),0,21,20,rng.uniform(10,22),'hill' if i%2 else 'far')


SHOP_SIGNS = ('喫茶','本屋','松田写真館','潮風食堂','パン','魚屋','牛乳','鳴坂商店')
DOOR_X = 1.25
SHOP_NAMES = ('Cafe','Bookshop','Photo studio','Diner','Bakery','Fishmonger','Dairy','General store')


def shop_plan(spec):
    if spec['storey'] not in (3,3.25):
        raise ValueError('层高必须为 3 或 3.25 米')
    return Building(6,11,spec['floors'],spec['storey'],stair_side=-1,panes=spec['panes'],
                    blocks=spec.get('blocks'),door=DOOR_X)


def shop(kind,lit,glazing,plan,spec,part=None):
    # Local storefront at y=0, with a recessed display and sliding entrance facing -Y.
    sign,trim,wall=SHOP_SIGNS[kind],spec['trim'],spec['wall']
    h=plan.height
    if lit:
        box(2.37,-.845,2.51,.62,.03,1.92,sign)
        for u,v,z in pendants(plan):
            box(u,v,z-.065,1.43,.35,.03,'lamp')
        return
    emit_building(plan,0,0,1,DOOR_X,wall,spec['roof'],glazing,part=part)
    box(2.37,-.75,2.51,.73,.12,2.05,'beam')
    box(2.37,-.82,2.51,.62,.02,1.92,sign)
    box(2.37,-.345,3.48,.13,.69,.14,'wood')
    if plan.grid is not None:
        return
    # Shops meet at right angles. Leave more than one canopy projection at both ends.
    if part: part(0)
    box(0,-.7,2.74,3.4,.12,.06,'ivory')
    pitch, projection = .4,1.06
    for i in range(9):
        x=(i-4)*pitch
        cloth=trim if kind%2 or i%2==0 else 'whiteCloth'
        sloped_panel(x,pitch,(-projection,2.91),(-.15,plan.storey-.04),.09,cloth)
        wind=drape(2.85,.34,.032)
        box(x,-projection,2.68,pitch-.005,.045,.34,cloth,wind=wind)
        box(x,-projection-.0275,2.55,pitch-.01,.01,.036,'cream',wind=wind)
    for floor in range(1,plan.floors):
        if part: part(floor)
        box(0,-.09,floor*plan.storey+.54,5.37,.18,.19,'wood')
    if kind%2:
        box(-1.45,1.85,h+.78,1.91,1.37,.94,'stone')
        for i in range(5):
            box(-1.45,1.15,h+.48+i*.136,1.6,.06,.062,'dark')


def gate(east,lit):
    # Across the entrance: a broad central arch and two narrow side bays.
    for side in (-1,1):
        for offset in GATE_OFFSETS:
            x=side*offset
            if not lit:
                box(x,0,4.38,.07,.07,.67,'ink')
                for z in (3.29,4.12):
                    box(x,0,z,.44,.44,.105,'brass')
            r=.361 if lit else .35
            color=('paper' if east else 'lantern') if lit else ('cream' if east else 'red')
            # The luminous sleeve ends inside the brass caps, not on the paper's end faces.
            bottom,top = (3.32,4.09) if lit else (3.34,4.07)
            rings(x,0,[(bottom,.21,.21),(3.51,r,r),(3.92,r,r),(top,.21,.21)],color,12)
    if lit:
        if not east:
            for side in (-1,1):
                box(0,side*1.33,5.42,.78,.03,2.12,'鳴坂商店')
        return
    for side in (-1,1):
        for offset in (2.82,4.31):
            x=side*offset
            box(x,0,.32,.76,.84,.64,'slate')
            box(x,0,2.82,.45,.52,4.62,'red')
            collider(x,0,2.59,.76,.84,5.18)
            for z in (.69,1.01,4.14,4.41):
                box(x,0,z,.53,.59,.123,'brass' if z in (.69,4.14) else 'beam')
            for i in range(3):
                box(x,0,4.92+i*.18,.72+i*.29,.81+i*.35,.18,'red' if i%2 else 'wood')
        box(side*4.73,0,5.79,1.14,2.43,.29,'tile')
        box(side*5.19,0,6.01,.29,2.45,.21,'slate')
    for z,w,d,h,c in [(4.64,9.66,.45,.32,'red'),(4.81,9.74,.58,.075,'gold'),
                      (5.37,9.94,.78,.21,'red'),(5.53,10.37,1.66,.16,'beam'),
                      (5.72,10.1,2.35,.23,'tile'),(5.96,9.27,1.63,.29,'slate'),
                      (6.16,8.64,.8,.17,'tile')]:
        box(0,0,z,w,d,h,c)
    for i in range(-9,10):
        box(i*.5,0,5.42,.125,2.03,.16,'cedar')
    if east:
        box(0,0,6.85,2.58,1.44,2.7,'beam')
        box(0,0,8.26,3.19,2.03,.32,'tile')
        box(0,0,8.52,2.64,1.55,.22,'slate')
        for side in (-1,1):
            box(0,side*.75,6.88,2.19,.12,2.19,'ivory')
            for i in range(12):
                box(.91*cos(i*pi/6),side*.83,6.88+.91*sin(i*pi/6),.103,.04,.103,'ink')
            box(0,side*.86,7.23,.076,.044,.71,'ink')
            box(side*.26,side*.86,6.88,.56,.05,.083,'ink')
    else:
        for side in (-1,1):
            box(0,side*1.22,5.42,.95,.12,2.31,'brass')
            box(0,side*1.3,5.42,.78,.03,2.12,'鳴坂商店')


def festival(lit,lantern):
    for string,x in enumerate(STRINGS):
        for i in range(-14,15):
            # Keep a clear sightline down the central aisle to both gate signs.
            y=i*1.5
            z=4.31+.004*y*y
            if not lit:
                box(x,y,z,.035,1.53,.036,'ink',.008*y)
            if i == 0:
                continue
            if not lit:
                box(x,y,z-.13,.025,.025,.27,'beam')
                for end in (-1,1):
                    box(x,y,z-.39+end*.218,.25,.25,.053,'beam')
            c=('lantern' if i%2 else 'paper') if lit else ('red' if i%2 else 'cream')
            r=.173 if lit else .16
            if lit:
                lantern(f'StringLantern{string}_{i}',x,y,z-.72,i%2,218)
            rings(x,y,[(z-.59,r*.68,r*.68),(z-.5,r,r),(z-.28,r,r),(z-.19,r*.68,r*.68)],c)
        if not lit:
            for side in (-1,1):
                box(x,side*21.85,3.17,.16,.16,6.34,'wood')
                collider(x,side*21.85,3.17,.16,.16,6.34)
    if lit:
        for row,y in enumerate(ROWS):
            side=1 if y>0 else -1
            for col,x in enumerate(COLUMNS):
                booth=row*len(COLUMNS)+col+1
                for end in (-1,1):
                    u,v=x+1.68*end,y-side*1.33
                    red=end*side<0
                    rings(u,v,[(1.84,.13,.13),(1.94,.18,.18),(2.16,.18,.18),
                          (2.26,.13,.13)],'lantern' if red else 'paper')
                    lantern(f'StallLantern{booth:02}_{end}',u,v,1.72,red,128,shadow=True)


def bake_market(root,save,asset,glazing,catalog,structures=False,split=None):
    plans=[shop_plan(spec) for spec in catalog['shops']]
    rng=Random(19960406)
    objects=[]
    areas=[['square',-7,-24,41,24]]
    navigation=[[-7,-24,41,24,0,0]]
    buildings=[]
    triggers=[]

    def light(flux,shadow):
        return component('PointLight',flux=flux,cast_shadows=shadow,player_shadow_distance=5 if shadow else 0)

    def lantern(name,x,y,z,red,power,*,shadow=False):
        # Emit just below the opaque bottom cap so it cannot shadow the whole light.
        flux=vec(power,power*.40,power*.18) if red else vec(power,power*.76,power*.46)
        objects.append(dict(name=name,definition=url+'Lamp.object.json',instanced_components=[
            component('Transform',transform=transform(x,y,z)),
            light(flux,shadow)]))

    def instance(name,model,x=0,y=0,yaw=0,scale=1):
        pose=transform(x,y,0)
        pose['rotation'].update(w=cos(yaw/2),z=sin(yaw/2))
        pose['scale']=vec(scale,scale,scale)
        objects.append(dict(name=name,definition=url+model+'.object.json',
                            instanced_components=[component('Transform',transform=pose)]))

    instance('Ritsu','Ritsu',yaw=pi/2)
    square(rng)
    asset('MarketSquare')
    instance('MarketSquare','MarketSquare')
    for kind,spec in enumerate(catalog['shops']):
        for lit in (False,True):
            parts=split() if split and not lit else None
            shop(kind,lit,glazing,plans[kind],spec,parts)
            if parts: parts.export(f'MarketShop{kind}')
            asset(f'MarketShop{kind}' + ('Lights' if lit else ''))
        market_room(plans[kind],kind,spec['trim'],DOOR_X)
        asset(f'MarketShop{kind}Interior')

    def place(name,model,x,y,yaw):
        instance(name,model,x,y,yaw)
        instance(name+'Lights',model+'Lights',x,y,yaw)

    def storefront(name,kind,x,y,yaw):
        place(name,f'MarketShop{kind}',x,y,yaw)
        c,s=round(cos(yaw)),round(sin(yaw))
        instance(name+'Interior',f'MarketShop{kind}Interior',x,y,yaw)
        plan=plans[kind]
        buildings.append(plan.map_entry(x,y,c,s))
        navigation.extend(plan.navigation(x,y,c,s))
        def at(u,v):
            return x+c*u-s*v,y+s*u+c*v
        ax,ay=at(-3,0)
        bx,by=at(3,plan.depth)
        areas.append(['shop',min(ax,bx),min(ay,by),max(ax,bx),max(ay,by)])
        door=name+'Door'
        dx,dy=at(DOOR_X,-.25)
        instance(door,'SlidingDoor',dx,dy,yaw)
        title=SHOP_NAMES[kind]
        triggers.append(dict(center=vec(dx,dy,0),radius=1.95,target=door,offset=vec(-2.25*c,-2.25*s,0),
                             duration=.52,prompt='Open  /  '+title,reverse_prompt='Close  /  '+title,
                             clearance=vec(3.55,.49,2.4) if c else vec(.49,3.55,2.4),
                             blocked_prompt='Step clear of the doorway'))
        for floor in range(plan.floors):
            lx,ly=at(.95,3.5)
            objects.append(dict(name=name+'Lamp'+(str(floor) if floor else ''),definition=url+'Lamp.object.json',instanced_components=[
                component('Transform',transform=transform(lx,ly,(floor+1)*plan.storey-.96)),
                light(vec(438,317,202),floor==0)]))

    for side in (-1,1):
        for i in range(8):
            storefront(f'Arcade{side}_{i}',(i+side)%8,-4+6*i,side*24,0 if side>0 else pi)
        yaw=-side*pi/2
        for i,y in enumerate((-21,-15,-9,-3,3,9,15,21)):
            x=17+side*(28 if abs(y)==3 else 24)
            storefront(f'Lane{side}_{i}',(3*i+side)%8,x,y,yaw)
        areas.append(['square',17+side*26-2,-6,17+side*26+2,6])
        navigation.append([*areas[-1][1:],0,0])
        name='MarketGateEast' if side>0 else 'MarketGateWest'
        for lit in (False,True):
            gate(side>0,lit)
            asset(name+('Lights' if lit else ''))
        place(name,name,17+side*22,0,yaw)
        for end in (-1,1):
            for i,offset in enumerate(GATE_OFFSETS):
                lantern(f'{name}Lantern{end}_{i}',17+side*22,end*offset,3.15,side<0,276)
    for kind in range(len(GOODS)):
        stall(kind,catalog['stalls'][kind])
        asset('MarketStall'+str(kind))
        stall_goods(kind,GOODS[kind][1])
        asset('MarketGoods'+str(kind))
    for lit in (False,True):
        festival(lit,lantern)
        name='MarketLights' if lit else 'MarketLanterns'
        asset(name)
        instance(name,name)
    # Pair the trees with the ends of the stall rows, outside the cross aisles and hanging wires.
    for x in (-2.7,36.7):
        for y in (-18.8,-10.7,10.7,18.8):
            blossom(catalog['environment']['MarketBlossoms'],x,y)
            areas.append(['blossom',x-.74,y-.74,x+.74,y+.74])
    asset('MarketBlossoms')
    instance('MarketBlossoms','MarketBlossoms')
    residents={}
    opening=dict(objective='逛逛周末集市，和摊主或街坊聊聊')
    animals = [
        ('Cat', '花猫', 15.8, 4.2, pi/2, 2.3, 0.78, 1.85, 0.3, '花猫舔了舔爪子，眼睛却一直盯着鲜鱼摊。'),
        ('Dog', '黄狗', 16.5, -4.2, -pi/2, 1.7, 0.91, 2.35, 1.1, '黄狗摇着尾巴，把掉在路上的纸袋叼回摊前。'),
        ('Rabbit', '白兔', -0.8, 4, pi*.85, 0, 0, 0, 0, '白兔竖起耳朵，鼻尖沾着一小片菜叶。'),
        ('Fox', '狐狸', 34.3, 4, -pi/3, 2.2, 0.89, 2.15, 0.7, '狐狸绕着东门踱步，听见脚步声就回头看你。'),
        ('Pig', '小猪', 42.3, 3.8, -pi/2, 0, 0, 0, 0, '小猪拱了拱地上的栗子壳。'),
        ('Sheep', '绵羊', 37.6, -4.2, pi/2, 0, 0, 0, 0, '绵羊咩了一声，低下头继续嚼草。'),
    ]
    companions = {
        'Cat': (15.7,10.7,'小猫蹲在摊位之间，等着面包屑掉下来。'),
        'Dog': (15.9,-10.7,'小狗跑了几步，又回头看你有没有跟上。'),
        'Rabbit': (-.8,-4,'白兔缩在棚子的阴影里打盹。'),
        'Fox': (34.2,-17.2,'狐狸停下脚步，竖起耳朵听远处的叫卖声。'),
        'Pig': (16.4,17.8,'小猪闻着果香，朝摊位那边挪了挪鼻子。'),
        'Sheep': (17.6,-17.8,'绵羊抖了抖身上的花瓣。'),
    }
    def animal(name,model,label,x,y,yaw,distance,walk,run,wait,text):
        instance(name,model,x,y,yaw)
        residents[name]=dict(label=label,speed=walk,range=distance,width=1.5 if distance else 0,wait=wait)
        if distance:
            residents[name]['routine']=[dict(id='rounds',label='往返散步',start='00:00',end='00:00',behavior='patrol',
                points=[dict(x=round(x+distance,2),y=y,pause=.65),dict(x=x,y=y,speed=run,pause=1.55)])]
        opening[name]=dict(text=text)
    for model,label,x,y,yaw,distance,walk,run,wait,text in animals:
        animal(model,model,label,x,y,yaw,distance,walk,run,wait,text)
        x,y,text=companions[model]
        animal(model+'2',model,label+' · 2',x,y,-yaw,distance,walk,run,wait+.5 if distance else 0,text)
    merchants=('Gen','MarketApron','Ren','MarketCap','MarketBaker','MarketTea')
    for row,y in enumerate(ROWS):
        side=1 if y>0 else -1
        for col,x in enumerate(COLUMNS):
            kind=(col+row*5)%len(GOODS)
            index=row*len(COLUMNS)+col
            instance(f'Booth{index+1:02}',f'MarketStall{kind}',x,y,0 if side>0 else pi)
            instance(f'Goods{index+1:02}',f'MarketGoods{kind}',x,y,0 if side>0 else pi)
            areas.append(['stall',x-2,y-1.22,x+2,y+1.22])
            name=f'Vendor{index+1:02}'
            instance(name,merchants[(col+2*row)%len(merchants)],x,y+side*.35,0 if side>0 else pi)
            residents[name]=dict(label=f'{GOODS[kind][2]}摊主 · {row+1}排{col+1}号',speed=0,range=0,width=0,wait=0)
            opening[name]=dict(text=GOODS[kind][3])
    buyers=('MarketBlue','MarketRose','Aki','MarketMint','Mio','MarketAmber','MarketPlum','MarketSky','Nao','MarketGreen')
    remarks=('转过那排蓝棚子就能看见鱼摊，早点去还能挑到大的。','我每次都和妹妹约在东边的大钟底下见面。',
             '闻到了吗？刚烤好的面包。','这些灯笼是附近的孩子们一起挂的。','今天人真多，差点就找不到回去的路了。',
             '我爸说他小时候这儿还是一块晒网的空地。','先走一圈再买吧，不然两只手都不够用。',
             '每周六我都来帮外婆买菜，她最喜欢这里的蜜柑。','汽水瓶里的弹珠，小时候我总想把它倒出来。',
             '你听，风一吹，棚子上的布就像船帆一样响。')
    # Keep the original shoppers' IDs and seeded positions, then fill the gaps and outer aisles.
    lanes=(0,7.15,-7.15,14.25,-14.25)
    n=0
    for lane,center in enumerate(lanes+lanes+(21.2,-21.2)):
        outer=lane>=2*len(lanes)
        for j in range(18 if outer else 12):
            if outer:
                x=.9+j*2
                y=round(center+(-1 if j%2 else 1)*.72,2)
            elif lane>=len(lanes):
                x=round(3.775+j*2.95,2)
                y=round(center+(1 if j%2 else -1)*rng.uniform(.43,1.42),2)
            else:
                x=round(2.3+j*2.95+rng.uniform(-.5,.5),2)
                y=round(center+(-1 if j%2 else 1)*rng.uniform(.43,1.42),2)
            if n==0:
                x,y=1.73,1.02
            name=f'Shopper{n+1:02}'
            instance(name,buyers[(j+lane*3)%len(buyers)],x,y,rng.uniform(-pi,pi),round(rng.uniform(.95,1.056),3))
            residents[name]=dict(label=f'逛集市的街坊 · {n+1:02}',speed=round(rng.uniform(.71,1.32),2),
                                 range=round(min(4.8,x+3.3,37-x),2),center_y=center,width=1.69,
                                 wait=3.5 if n==0 else round(rng.uniform(.12,4.5),2))
            opening[name]=dict(text=remarks[(n*3+lane)%len(remarks)])
            n+=1
    exchanges=[['今天的蜜柑甜吗？','挑一个尝尝吧。','那就给我来一袋。'],
               ['这鱼是早上送来的吗？','对，都是今天的。'],
               ['还有红豆面包吗？','最后两个，刚出炉。'],
               ['汽水要冰的吗？','要两瓶冰的，谢谢！'],
               ['想吃什么味的刨冰？','西瓜味，多加点糖。'],
               ['昨天的空瓶带来了吗？','带了，放在木箱里了。']]
    chatter=[]
    for row,y in enumerate(ROWS):
        lane=(0,1,3,0,2,4)[row]
        for col,x in enumerate(COLUMNS):
            j=min(range(12),key=lambda j: abs(2.3+j*2.95-x)+(j%2 if y>0 else 1-j%2)*3)
            kind=(col+row*5)%len(GOODS)
            buyer,vendor=f'Shopper{lane*12+j+1:02}',f'Vendor{row*6+col+1:02}'
            a,b=(buyer,vendor) if kind<3 else (vendor,buyer)
            chatter.append(dict(a=a,b=b,lines=exchanges[kind]))
    story=dict(clock=dict(start='1996-04-06 16:50',seconds_per_minute=6,night_hour=20),initial='market',
               minimap='asset/maps/market.minimap.json',residents=residents,chatter=chatter,
               world=dict(money=100),items=dict(meal='手作便当',soda='汽水',postcard='集市明信片'),
               locations=dict(market_counter=dict(label='集市服务台',position=[17,0,0],links=[])),
               goods=dict(soda=dict(label='汽水',price=6),postcard=dict(label='集市明信片',price=12)),
               shops=dict(general=dict(label='集市商行',location='market_counter',open='06:00',close='23:00',stock=dict(soda=16,postcard=8))),
               legacy_no_doors=True,states=dict(market=opening))
    if not structures:
        save(root/'scripts/market_story.json',story)
    save(root/'maps/market.minimap.json',dict(areas=areas,buildings=buildings,navigation=navigation,
                                         labels=[[-3,0,'西门'],[17,0,'中央通道'],[38,0,'钟楼']]))
    for time,suffix in [('day',''),('night','_night')]:
        name='market'+suffix
        level=dict(character_name='Ritsu',gravity=vec(0,0,-15),story_url='asset/scripts/market_story.json',
                   time_of_day=time,objects=objects,triggers=triggers)
        path=f'level/{name}.level.json'
        save(root/path,level)
        if not structures:
            save(root/f'world/{name}.world.json',dict(name='Narusaka Market '+time.title(),
             default_level_url='asset/'+path,level_urls=['asset/'+path]))
