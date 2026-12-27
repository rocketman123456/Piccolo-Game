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

def house_parts():
    def solid(x,y,z,w,d,h,color):
        return [('b',x,y,z,w,d,h,color),('c',x,y,z,w,d,h)]
    def deck(color):
        return [('b',0,0,-.09,CELL,CELL,.18,color),('c',0,0,-.12,CELL,CELL,.18)]
    window=[('c',0,0,1.51,2,.16,3.02),('b',0,0,.42,2,.16,.84,'cedar'),
            ('b',0,0,2.66,2,.16,.72,'cream'),('b',0,0,1.57,.055,.14,1.46,'beam')]
    door=solid(0,0,2.7,2,.16,.64,'beam')
    for side in (-1,1):
        window.append(('b',side*.9,0,1.57,.2,.16,1.46,'beam'))
        door+=solid(side*.84,0,1.19,.32,.16,2.38,'cedar')
    angle=atan2(3.2,6)
    stairs=[('c',0,.08*sin(angle),1.57-.08*cos(angle),1.8,6.8,.16,angle)]
    for i in range(20):
        h=(i+.5)*.16
        stairs.append(('b',0,-2.85+.3*i,h/2,1.8,.3,h,'wood' if i%2 else 'cedar'))
    for edge in (-.95,.95):
        stairs+=[('b',edge,0,2.5,.085,6.8,.1,'beam',angle),('c',edge,0,2.04,.1,6,4.08)]
        for j in range(10):
            stairs.append(('b',edge,-2.7+j*.6,.61+j*.32,.065,.065,.9,'wood'))
    return dict(build_floor=deck('cedar'),build_roof=deck('slate'),build_window=window,
                build_wall=solid(0,0,1.51,CELL,.16,3.02,'cream'),build_door=door,build_stairs=stairs)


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

    def modules(self, floor, door, mirror=1):
        half=self.width/2
        for a,b,c,d in self.slabs(floor):
            yield ['slab',mirror*(a+c)/2,(b+d)/2,c-a,d-b]
        if floor+1==self.floors:
            yield ['roof',0,self.depth/2,self.width,self.depth]
        if self.grid is None:
            for edge in (-1,1):
                yield ['window',mirror*edge*half/2,self.depth,pane_width(half),CELL]
                yield ['window',mirror*edge*half,self.depth/2,CELL,pane_width(self.depth-2*CELL)]
                jamb=0 if floor else door+edge
                width=half-edge*jamb
                if width>=1:
                    yield ['window',mirror*(jamb+edge*half)/2,0,pane_width(width),CELL]
        if not floor:
            yield ['door',mirror*door,0,2,CELL]
        if floor+1<self.floors:
            yield ['stairs',mirror*self.stair_x,(self.stair_start+self.stair_end)/2,1.75,self.stair_end-self.stair_start]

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


def _flight(at, side, u, start, end, low, high):
    # Only the soffit slopes. Treads and risers share their edges, including both landings.
    def surface(color, *points):
        face(color,*(points if side>0 else reversed(points)))

    left,right = u-.875,u+.875
    y,z = start,low
    step = (high-low)/20
    for i in range(1,21):
        v = start+(end-start)*i/20
        # Centre each tread on the walking ramp. The landing edge forms the last half-riser.
        top = low+step*(i-.5)
        bottom = low+step*(i-1)-.18
        color = 'wood' if i%2==0 else 'cedar'
        a,b,c,d = at(left,y,top),at(right,y,top),at(right,v,top),at(left,v,top)
        surface(color,a,b,c,d)
        surface(color,at(left,y,z),at(right,y,z),b,a)
        surface('beam',at(right,y,bottom),at(right,v,bottom+step),c,b)
        surface('beam',at(left,v,bottom+step),at(left,y,bottom),a,d)
        y,z = v,top
    # The ground-floor enclosure meets the soffit and the landing; no hidden horizontal lid.
    back = end if low else end-.12
    underside = high-.18-(end-back)*(high-low)/(end-start)
    surface('beam',at(left,back,underside),at(right,back,underside),
            at(right,start,low-.18),at(left,start,low-.18))
    if not low:
        surface('cedar',at(left,back,0),at(right,back,0),at(right,back,underside),at(left,back,underside))
        surface('cedar',at(right,end,0),at(left,end,0),at(left,end,high-.18),at(right,end,high-.18))
        for x,edge in ((left,-1),(right,1)):
            cap = (at(x,back,0),at(x,end,0),at(x,end,high-.18),at(x,back,underside))
            surface('cedar',*(cap if edge>0 else reversed(cap)))


def emit_building(plan, x, front_y, side, door_x, wall, roof, glazing, *, pitched=False, base_z=0, part=None):
    half, depth, height = plan.width/2, plan.depth, plan.height
    if abs(door_x)+1.22 > half:
        raise ValueError('Door intersects side wall')

    def at(u, v, z):
        return x+u, front_y+side*v, base_z+z

    def slab(u, v, z, width, length, thickness, color, join=0):
        # The continuous wall owns the perimeter, including the open side of the stairwell.
        if z:
            a,c = max(-half+.25,u-width/2),min(half-.25,u+width/2)
            b,d = max(.25,v-length/2),min(depth-.25,v+length/2)
            box(*at((a+c)/2,(b+d)/2,z-thickness/2),c-a,d-b,thickness,color)
        else:
            box(*at(u,v,-.0225),width,length,.045,color)
        # Overlap the aisle by 2 cm: rotated boxes can otherwise miss a ground ray at their shared edge.
        collider(*at(u-join/2,v,z-thickness/2-.03),width+abs(join),length,thickness)

    # Window openings are cut in the mesh, with one continuous solid span for the glass and frame.
    def span(u, v, width, z, along_y=False):
        def strip(a, b, bottom, top, color=wall):
            mid = (a+b)/2
            center = at(u,v+mid,z+(bottom+top)/2) if along_y else at(u+mid,v,z+(bottom+top)/2)
            size = (.25,b-a) if along_y else (b-a,.25)
            box(*center,*size,top-bottom,color)
        size = (.25,width) if along_y else (width,.25)
        collider(*at(u,v,z+plan.storey/2),*size,plan.storey)
        if width < 1:
            strip(-width/2,width/2,0,plan.storey)
            return
        pane = pane_width(width)
        strip(-width/2,width/2,0,.75,'cedar' if v==.125 else wall)
        strip(-width/2,width/2,2.25,plan.storey)
        for edge in (-1,1):
            a,b = sorted((edge*pane/2,edge*width/2))
            strip(a,b,.75,2.25)
        # Recess frames inside the wall, even where two lots share a boundary.
        glazing(*at(u,v,z+1.5),pane,1.5,.25,plan.panes,'beam',along_y)

    for floor in range(plan.floors):
        z = floor*plan.storey
        for a,b,c,d in plan.slabs(floor):
            join = .02*plan.stair_side if d-b < depth else 0
            slab((a+c)/2,(b+d)/2,z,c-a,d-b,.25,'cedar',join)
        if plan.grid is not None:
            continue
        if part: part(floor)
        for edge in (-1,1):
            span(edge*half/2,depth-.125,half,z)
            span(edge*(half-.125),depth/2,depth-.5,z,True)
            if floor:
                span(edge*half/2,.125,half,z)
            else:
                jamb = door_x+edge
                span((jamb+edge*half)/2,.125,half-edge*jamb,0)
                box(*at(jamb+edge*.045,-.045,1.25),.09,.09,2.5,'beam')
            box(*at(edge*(half-.24),-.04,z+(plan.storey-.18)/2),.15,.08,plan.storey-.18,'beam')
        box(*at(0,-.075,z+plan.storey-.09),plan.width-.32,.15,.18,'beam')
        if part: part(None)
    if plan.grid is None:
        if part: part(0)
        lintel = plan.storey-2.5
        box(*at(door_x,.125,2.5+lintel/2),2,.25,lintel,wall)
        collider(*at(door_x,.125,2.5+lintel/2),2,.25,lintel)
        if part: part(None)

    for (u,start,low), (_,end,high) in plan.stair_routes():
        run, rise = end-start, high-low
        mid, z = (start+end)/2, (low+high)/2
        angle, length = atan2(rise,run), hypot(run,rise)
        # Displace the slab along its normal: the TOP must meet both decks exactly.
        center = at(u,mid+.08*sin(angle),z-.08*cos(angle))
        collider(center[0],center[1],center[2]-.03,1.75,length,.16,side*angle)
        _flight(at,side,u,start,end,low,high)
        edge = u-plan.stair_side*.875
        rail = edge-plan.stair_side*.05
        # Guard the return aisle on every storey without blocking either landing.
        if not low:
            collider(*at(edge,mid,(height-rise+.96)/2),.1,run,height-rise+.96)
            box(*at(rail,mid,.48),.1,run,.96,'cedar')
        box(*at(rail,mid,high+.48),.1,run,.96,'cedar')
        box(*at(rail,mid,z+.94),.105,length,.09,'beam',side*angle)
        # The solid guards at both landings support the ends of the handrail.
        for i in range(1,10):
            t = i/10
            box(*at(rail,start+t*run,low+t*rise+.47),.075,.075,.94,'wood')
        if not low:
            collider(*at(u,end-.06,rise/2-.14),1.75,.12,rise-.28)
        if high == (plan.floors-1)*plan.storey:
            box(*at(u,start-.05,high+.48),1.75,.1,.96,'cedar')
            collider(*at(u,start,high+.48),1.75,.1,.96)

    if plan.grid is not None:
        emit_grid(plan,at,glazing,part)
        return
    if part: part(plan.floors-1)
    slab(0,depth/2,height,plan.width,depth,.25,'cream')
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
