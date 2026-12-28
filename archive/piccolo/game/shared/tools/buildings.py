"""Building fabric in metres. Local +Y points from the entrance towards the rear."""
from dataclasses import dataclass, field, InitVar
from building_grid import CELL, compile_grid, emit_grid
from math import atan2, ceil, cos, hypot, isfinite, sin
from geometry import box, collider, face


def structure_parts():
    def timber(w,d,h):
        return [('b',0,0,h/2,w,d,h,'cedar'),('c',0,0,h/2,w,d,h)]
    return dict(partition=timber(CELL,.18,2.5),post=timber(.18,.18,2.5),beam=timber(CELL,.18,.18))


def plot_grid(x,y,w,d):
    for axis,length in enumerate((w,d)):
        for i in range(round(length/CELL)+1):
            color='chalk' if i%4 else 'gold'
            line=.025 if i%4 else .06
            if axis:
                box(x,y-d/2+i*CELL,-.002,w,line,.002,color)
            else:
                box(x-w/2+i*CELL,y,-.003,line,d,.002,color)
    for a in (-w/2,w/2):
        for b in (-d/2,d/2):
            box(x+a,y+b,-.002,.27,.27,.003,'gold')

HOUSE_HEIGHT = 12 * CELL
CLEAR_HEIGHT = HOUSE_HEIGHT - CELL


def slab(w,d,h,color,*,y=0,z=0,trim=None,join=0):
    x,v,a,b=trim or (0,0,w,d)
    yield ('b',x,y+v,z-h/2,a,b,h,color)
    yield ('c',-join/2,y,z-h/2-.03,w+abs(join),d,h)


# Local origin is the centre of the footprint at finished floor height.
# A run is a batch of adjoining cells, not a second static mesh definition.
def component(kind,w,d,h,color,*,opening=0,sill=.84,head=2.30,panes=0,rail=0,join=0,trim=None,steps=0):
    def solid(x,y,z,a,b,c,tile):
        yield ('b',x,y,z,a,b,c,tile)
        yield ('c',x,y,z,a,b,c)
    if kind in ('build_floor','build_roof'):
        yield from slab(w,d,h,color,trim=trim,join=join)
    elif kind=='build_wall':
        yield from solid(0,0,h/2,w,d,h,color)
    elif kind=='build_door':
        yield from solid(0,0,(h+head)/2,w,d,h-head,color)
        if opening<w:
            for s in (-1,1):
                yield from solid(s*(w+opening)/4,0,head/2,(w-opening)/2,d,head,'cedar')
    elif kind=='build_window':
        yield ('c',0,0,h/2,w,d,h)
        yield ('b',0,0,sill/2,w,d,sill,'cedar')
        yield ('b',0,0,(h+head)/2,w,d,h-head,color)
        mid=(sill+head)/2
        if panes:
            yield ('g',0,0,mid,w,d,head-sill,panes)
        else:
            frame=min(.10,w/8)
            if w>=1: yield ('b',0,0,mid,.055,d-.02,head-sill,'beam')
            for s in (-1,1):
                yield ('b',s*(w-frame)/2,0,mid,frame,d,head-sill,'beam')
                yield ('b',0,0,mid+s*(head-sill-frame)/2,w-2*frame,d,frame,'beam')
    elif kind=='build_stairs':
        if not rail and not steps:  # Player flight: square slope inside a whole-cell footprint.
            landing=(d-h)/2
            for side in (-1,1):
                yield from slab(w,landing,CELL,color,y=side*(h+landing)/2,z=h if side>0 else 0)
            d=h
        angle=atan2(h,d)
        length=hypot(d,h)
        tread=w if rail or steps else w-.2
        yield ('c',0,.08*sin(angle),h/2-.03-.08*cos(angle),tread,length,.16,angle)
        if steps:  # Open porch stairs, filled risers and no handrails.
            for i in range(steps):
                height=h*(i+1)/steps
                yield ('b',0,((i+.5)/steps-.5)*d,height/2,w,d/steps,height,color)
            return
        for i in range(20):
            t=(i+.5)/20
            yield ('b',0,(t-.5)*d,t*h-h/40,tread,d/20,h/20,'wood' if i%2 else color)
        for s in ((rail,) if rail else (-1,1)):
            x=s*(tread+.1)/2
            yield ('b',x,0,h/2+.94,.105,length,.09,'beam',angle)
            if not rail:
                yield ('c',x,0,h/2+.47,.1,length,.94*cos(angle),angle)
            for i in range(10):
                t=(i+.5)/10
                yield ('b',x,(t-.5)*d,t*h+.47,.075,.075,.94,'wood')
    else:
        raise ValueError(kind)


def emit_component(parts,x,y,z,side=1,along_y=False,glazing=None):
    for op,u,v,t,w,d,h,*args in parts:
        if along_y:
            u,v=v,u
        pos=x+u,y+side*v,z+t
        if op=='g':
            glazing(*pos,w,h,d,args[0],'beam',along_y)
            continue
        if along_y:
            w,d=d,w
        if op=='b':
            box(*pos,w,d,h,args[0],side*args[1] if len(args)>1 else 0)
        else:
            collider(*pos,w,d,h,side*args[0] if args else 0)


HOUSE_PARTS={
    'build_floor':('木楼板','slab',4*CELL,4*CELL,CELL,'cedar',{}),
    'build_roof':('平屋顶','roof',CELL,CELL,CELL,'slate',{}),
    'build_wall':('实墙','edge',CELL,CELL,CLEAR_HEIGHT,'cream',{}),
    'build_door':('门洞','edge',2,CELL,CLEAR_HEIGHT,'beam',dict(opening=1.36,head=2.38)),
    'build_stairs':('楼梯','stairs',2,HOUSE_HEIGHT+2*CELL,HOUSE_HEIGHT,'cedar',{}),
}


for width in (2,4,6,8):
    for height in (2,4,6,8):
        key='build_window' if (width,height)==(8,6) else f'build_window_{width}_{height}'
        HOUSE_PARTS[key]=('嵌入窗','edge',width*CELL,CELL,CLEAR_HEIGHT,'cream',dict(sill=2*CELL,head=(2+height)*CELL))

for size in (1,2,3):
    HOUSE_PARTS[f'build_floor_{size}']=('木楼板','slab',size*CELL,size*CELL,CELL,'cedar',{})
for size in (2,3,4):
    HOUSE_PARTS[f'build_wall_{size}']=('实墙','edge',size*CELL,CELL,CLEAR_HEIGHT,'cream',{})


def house_parts():
    return {kind:list(component('_'.join(kind.split('_')[:2]),w,d,h,color,**options))
            for kind,(_,_,w,d,h,color,options) in HOUSE_PARTS.items()}


def pane_width(width):
    return width-2*max(CELL,ceil((width-2.5)*2)*CELL)


@dataclass(frozen=True)
class Building:
    width: float
    depth: float
    floors: int
    storey: float = 3.25
    stair_side: int = 1
    panes: int = 3
    roof_style: str = 'auto'

    blocks: InitVar[object] = None
    door: InitVar[float] = 0
    grid: tuple = field(init=False,repr=False)

    def __post_init__(self, blocks, door):
        if type(self.panes) is not int or not 2 <= self.panes <= 5 or self.roof_style not in ('auto','flat','pitched'):
            raise ValueError('Invalid window or roof style')
        if type(self.floors) is not int or not 1 <= self.floors <= 5:
            raise ValueError('Expected one to five floors')
        if not all(map(isfinite, (self.width, self.depth, self.storey))) or self.width < 6 or self.depth < 4:
            raise ValueError('Invalid building footprint')
        if self.stair_side not in (-1, 1) or self.storey not in (3,3.25) or self.floors > 1 and self.depth < 11:
            raise ValueError('Insufficient stair clearance or landing')
        if self.width % .5 or self.depth % .25 or door % .25:
            raise ValueError('建筑尺寸与入口必须对齐基础格')
        object.__setattr__(self,'grid',compile_grid(self,blocks,door))

    @property
    def height(self):
        return self.floors*self.storey

    @property
    def stair_x(self):
        return self.stair_side*(self.width/2-1.125)

    @property
    def stair_start(self):
        # Split the residual depth evenly so both turns clear walls, rails and the open door.
        return int((self.depth-7.75)*2)/4

    @property
    def stair_end(self):
        return self.stair_start+7.75

    def room_geometry(self, floor):
        return dict(wall=CELL, ceiling=CELL, doorWidth=2, doorDepth=1.25, doorHeight=2.5,
                    stairWidth=2, flight=self.stair_end-self.stair_start, landing=1.1)

    def runs(self,floor,door):
        # Kind, centre, width along the run, depth, rotation by a quarter turn.
        half=self.width/2
        for a,b,c,d in self.slabs(floor):
            yield 'build_floor',(a+c)/2,(b+d)/2,c-a,d-b,False
        if floor+1<self.floors:
            yield 'build_stairs',self.stair_x,(self.stair_start+self.stair_end)/2,1.75,self.stair_end-self.stair_start,False
        if self.grid is not None:
            return
        if floor+1==self.floors:
            yield 'build_roof',0,self.depth/2,self.width,self.depth,False
        if not floor:
            yield 'build_door',door,CELL/2,2,CELL,False
        def span(x,y,width,vertical=False):
            if width<1:
                yield 'build_wall',x,y,width,CELL,vertical
                return
            pane=pane_width(width)
            yield 'build_window',x,y,pane,CELL,vertical
            for s in (-1,1):
                offset=s*(width+pane)/4
                yield 'build_wall',x+(0 if vertical else offset),y+(offset if vertical else 0),(width-pane)/2,CELL,vertical
        for edge in (-1,1):
            yield from span(edge*half/2,self.depth-CELL/2,half)
            yield from span(edge*(half-CELL/2),self.depth/2,self.depth-2*CELL,True)
            jamb=0 if floor else door+edge
            yield from span((jamb+edge*half)/2,CELL/2,half-edge*jamb)

    def modules(self,floor,door,mirror=1):
        for kind,x,y,w,d,vertical in self.runs(floor,door):
            name='slab' if kind=='build_floor' else kind.removeprefix('build_')
            yield [name,mirror*x,y,d if vertical else w,w if vertical else d]
        if self.grid is not None and not floor:
            yield ['door',mirror*door,CELL/2,2,CELL]

    def slabs(self, floor):
        # The wall covers the outer 25 cm of the stairwell. Keep the whole flight open overhead.
        half = self.width/2
        if not floor:
            yield -half, 0, half, self.depth
            return
        edge = self.stair_x-self.stair_side*.875
        left, right = sorted((edge, self.stair_side*half))
        yield min(edge, -self.stair_side*half), 0, max(edge, -self.stair_side*half), self.depth
        yield left, 0, right, self.stair_start
        yield left, self.stair_end, right, self.depth

    def stair_routes(self):
        for floor in range(self.floors-1):
            yield ((self.stair_x, self.stair_start, floor*self.storey),
                   (self.stair_x, self.stair_end, (floor+1)*self.storey))

    def navigation(self, x, y, c, s, mirror=1):
        for u,v,a,b,low,high in self.surfaces():
            left,right = sorted((x+c*u-s*mirror*v, x+c*a-s*mirror*b))
            bottom,top = sorted((y+s*u+c*mirror*v, y+s*a+c*mirror*b))
            if (c-s)*mirror < 0:
                low,high = high,low
            surface = [round(q,3) for q in (left,bottom,right,top,low,high)]
            if s and low != high:
                surface.append('x')
            yield surface

    def map_entry(self, x, y, c, s, mirror=1):
        return dict(front=[x,y], right=[c,s], inward=[-s*mirror,c*mirror],
                    width=self.width, depth=self.depth, floors=self.floors, storey=self.storey,
                    stair_x=self.stair_x, stair_start=round(self.stair_start,3), stair_end=self.stair_end)

    def surfaces(self):
        for floor in range(self.floors):
            z = floor*self.storey
            for bounds in self.slabs(floor):
                yield [*bounds, z, z]
        for (u, start, low), (_, end, high) in self.stair_routes():
            yield [u-.875, start, u+.875, end, low, high]


def sloped_panel(x, width, start, end, thickness, color):
    """Extrude between two (y, top z) stations. Vertical cuts let adjacent courses meet exactly."""
    (a,za),(b,zb) = sorted((start,end))
    l,r = x-width/2,x+width/2
    A,B,C,D = (l,a,za),(r,a,za),(r,b,zb),(l,b,zb)
    E,F,G,H = ((u,v,z-thickness) for u,v,z in (A,B,C,D))
    face(color,A,B,C,D)
    face(color,H,G,F,E)
    face(color,E,F,B,A)
    face(color,G,H,D,C)
    face(color,F,G,C,B)
    face(color,H,E,A,D)


def emit_building(plan, x, front_y, side, door_x, wall, roof, glazing, *, pitched=False, base_z=0, part=None):
    half, depth, height = plan.width/2, plan.depth, plan.height
    if abs(door_x)+1.22 > half:
        raise ValueError('Door intersects side wall')

    def at(u, v, z):
        return x+u, front_y+side*v, base_z+z

    for floor in range(plan.floors):
        z=floor*plan.storey
        for kind,u,v,w,d,vertical in plan.runs(floor,door_x):
            fixed=kind in ('build_floor','build_stairs')
            if part: part(None if fixed else floor)
            level=z
            if kind in ('build_floor','build_roof'):
                if kind=='build_roof': level=height
                trim=None
                if level:
                    a,c=max(-half+CELL,u-w/2),min(half-CELL,u+w/2)
                    b,e=max(CELL,v-d/2),min(depth-CELL,v+d/2)
                    trim=((a+c)/2-u,(b+e)/2-v,c-a,e-b)
                # Small collision overlap avoids ray misses on rotated deck seams.
                join=.02*plan.stair_side if d<depth else 0
                parts=component(kind,w,d,CELL,'cedar' if kind=='build_floor' else 'cream',trim=trim,join=join)
            elif kind=='build_stairs':
                parts=component(kind,w,d,plan.storey,'cedar',rail=-plan.stair_side)
            else:
                parts=component(kind,w,d,plan.storey,wall,opening=w,sill=.75,
                                head=2.5 if kind=='build_door' else 2.25,panes=plan.panes)
            emit_component(parts,*at(u,v,level),side,vertical,glazing)
        if plan.grid is None:
            for edge in (-1,1):
                if not floor:
                    box(*at(door_x+edge*1.045,-.045,1.25),.09,.09,2.5,'beam')
                box(*at(edge*(half-.24),-.04,z+(plan.storey-.18)/2),.15,.08,plan.storey-.18,'beam')
            box(*at(0,-.075,z+plan.storey-.09),plan.width-.32,.15,.18,'beam')
        if part: part(None)

    # Continuous guards belong to the shaft, not the individual flights.
    for (u,start,low), (_,end,high) in plan.stair_routes():
        run,rise=end-start,high-low
        mid=(start+end)/2
        edge = u-plan.stair_side*.875
        rail = edge-plan.stair_side*.05
        # Guard the return aisle on every storey without blocking either landing.
        if not low:
            collider(*at(edge,mid,(height-rise+.96)/2),.1,run,height-rise+.96)
            box(*at(rail,mid,.48),.1,run,.96,'cedar')
        box(*at(rail,mid,high+.48),.1,run,.96,'cedar')
        if not low:
            collider(*at(u,end-.06,rise/2-.14),1.75,.12,rise-.28)
        if high == (plan.floors-1)*plan.storey:
            box(*at(u,start-.05,high+.48),1.75,.1,.96,'cedar')
            collider(*at(u,start,high+.48),1.75,.1,.96)

    if plan.grid is not None:
        emit_grid(plan,at,glazing,part)
        return
    if part: part(plan.floors-1)
    if pitched:
        rise = depth*.19
        ridge = at(0,depth/2,height+rise+.18)
        for edge in (-1,1):
            eave = at(0,depth/2+edge*(depth/2+.27),height+.18-.27*.38)
            sloped_panel(x,plan.width+.44,ridge[1:],eave[1:],.18,roof)
            triangle = [at(edge*half,0,height),at(edge*half,depth,height),at(edge*half,depth/2,height+rise)]
            face(wall,*(triangle if edge==side else triangle[::-1]))
        box(*ridge,plan.width+.5,.32,.26,roof)
    else:
        box(*at(0,depth/2,height+.125),plan.width,depth,.25,roof)
        box(*at(0,depth/2,height+.375),plan.width-.5,depth-.5,.25,'slate')
    if part: part(None)
