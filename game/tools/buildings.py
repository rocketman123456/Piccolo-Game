"""Building fabric in metres. Local +Y points from the entrance towards the rear."""
from dataclasses import dataclass
from math import atan2, cos, hypot, isfinite, sin
from geometry import box, collider, face


def structure_parts():
    def timber(w,d,h):
        return [('b',0,0,h/2,w,d,h,'cedar'),('c',0,0,h/2,w,d,h)]
    return dict(partition=timber(CELL,.18,2.5),post=timber(.18,.18,2.5),beam=timber(CELL,.18,.18))


CELL = 2/3  # Three construction units along each side of a farm tile.


def plot_grid(x,y,w,d):
    for axis,length in enumerate((w,d)):
        for i in range(round(length/CELL)+1):
            color='chalk' if i%3 else 'gold'
            line=.025 if i%3 else .06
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


@dataclass(frozen=True)
class Building:
    width: float
    depth: float
    floors: int
    storey: float = 3.2
    stair_side: int = 1
    panes: int = 3
    roof_style: str = 'auto'

    def __post_init__(self):
        if type(self.panes) is not int or not 2 <= self.panes <= 5 or self.roof_style not in ('auto','flat','pitched'):
            raise ValueError('Invalid window or roof style')
        if type(self.floors) is not int or not 1 <= self.floors <= 5:
            raise ValueError('Expected one to five floors')
        if not all(map(isfinite, (self.width, self.depth, self.storey))) or self.width < 6 or self.depth < 4:
            raise ValueError('Invalid building footprint')
        if self.width%2 or self.depth%2:
            raise ValueError('Footprint must use whole 2 m cells')
        if self.stair_side not in (-1, 1) or not 2.8 <= self.storey <= 3.4 or self.floors > 1 and self.depth < 10:
            raise ValueError('Insufficient stair clearance or landing')

    @property
    def height(self):
        return self.floors*self.storey

    @property
    def stair_x(self):
        return self.stair_side*(self.width/2-1)

    @property
    def stair_start(self):
        return 2

    @property
    def stair_end(self):
        return self.stair_start+6

    def room_geometry(self, floor):
        return dict(wall=.18, ceiling=.16 if floor==self.floors else .18, doorWidth=2,
                    doorDepth=1.16, doorHeight=2.38, stairWidth=2, flight=6, landing=1.1)

    def modules(self, floor, door, mirror=1):
        half=self.width/2
        # A centred entrance spans two bays on even-bay facades, including its solid cheeks.
        portal=4 if (half+door)%2==0 else 2
        if door%1 or abs(door)+portal/2>half:
            raise ValueError('Door is off grid')
        for i in range(0,int(self.width),2):
            u=i+1-half
            for v in range(1,int(self.depth),2):
                if not (floor and u==self.stair_x and self.stair_start<v<self.stair_end):
                    yield ['slab',mirror*u,v,2,2]
                if floor+1==self.floors:
                    yield ['roof',mirror*u,v,2,2]
            yield ['window',mirror*u,self.depth,2,.18]
            if floor or abs(u-door)>=portal/2:
                yield ['window',mirror*u,0,2,.18]
        for side in (-1,1):
            for v in range(1,int(self.depth),2):
                yield ['window',mirror*side*half,v,.18,2]
        if not floor:
            yield ['door',mirror*door,0,portal,.18]
        if floor+1<self.floors:
            yield ['stairs',mirror*self.stair_x,(self.stair_start+self.stair_end)/2,2,6]

    def slabs(self, floor):
        # The wall covers the outer 18 cm of the stairwell. Keep the whole flight open overhead.
        half = self.width/2
        if not floor:
            yield -half, 0, half, self.depth
            return
        edge = self.stair_x-self.stair_side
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
            yield [u-1, start, u+1, end, low, high]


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

    left,right = u-.85,u+.85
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


def emit_building(plan, x, front_y, side, door_x, wall, roof, glazing, *, pitched=False, base_z=0):
    half, depth, height = plan.width/2, plan.depth, plan.height
    if abs(door_x)+1.22 > half:
        raise ValueError('Door intersects side wall')

    def at(u, v, z):
        return x+u, front_y+side*v, base_z+z

    def slab(u, v, z, width, length, thickness, color):
        # The continuous wall owns the perimeter, including the open side of the stairwell.
        if z:
            a,c = max(-half+.18,u-width/2),min(half-.18,u+width/2)
            b,d = max(.18,v-length/2),min(depth-.18,v+length/2)
            box(*at((a+c)/2,(b+d)/2,z-thickness/2),c-a,d-b,thickness,color)
        else:
            box(*at(u,v,-.0225),width,length,.045,color)

    # Window openings are cut in the mesh, with one continuous solid span for the glass and frame.
    def span(u, v, z, along_y):
        a,b=-1,1
        if along_y:
            u-=.09 if u>0 else -.09
            if v==1: a+=.18
            if v==depth-1: b-=.18
        else:
            v+=.09 if not v else -.09
        def strip(a, b, bottom, top, color=wall):
            mid = (a+b)/2
            center = at(u,v+mid,z+(bottom+top)/2) if along_y else at(u+mid,v,z+(bottom+top)/2)
            size = (.18,b-a) if along_y else (b-a,.18)
            box(*center,*size,top-bottom,color)
        size = (.18,b-a) if along_y else (b-a,.18)
        collider(*at(u,v+(a+b)/2,z+plan.storey/2),*size,plan.storey)
        pane = 1.6
        strip(a,b,0,.84,'cedar' if not along_y and v==.09 else wall)
        strip(a,b,2.3,plan.storey)
        strip(a,-pane/2,.84,2.3)
        strip(pane/2,b,.84,2.3)
        # Recess frames inside the wall, even where two lots share a boundary.
        glazing(*at(u,v,z+1.57),pane,1.46,.16,plan.panes,'beam',along_y)

    for floor in range(plan.floors):
        z = floor*plan.storey
        # Merge coplanar deck colliders to avoid grounding seams between tiles.
        for a,b,c,d in plan.slabs(floor):
            join=.02*plan.stair_side if d-b<depth else 0
            collider(*at((a+c-join)/2,(b+d)/2,z-.12),c-a+abs(join),d-b,.18)
        if floor+1==plan.floors:
            collider(*at(0,depth/2,height-.11),plan.width,depth,.16)
        for kind,u,v,w,d in plan.modules(floor,door_x):
            if kind=='slab':
                slab(u,v,z,w,d,.18,'cedar')
            elif kind=='window':
                span(u,v,z,w==.18)
            elif kind=='roof':
                slab(u,v,height,w,d,.16,'cream')
            elif kind=='door':
                lintel=plan.storey-2.38
                box(*at(u,.09,2.38+lintel/2),w,d,lintel,wall)
                collider(*at(u,.09,2.38+lintel/2),w,d,lintel)
                if w==4:
                    for edge in (-1,1):
                        box(*at(u+edge*1.5,.09,1.19),1,d,2.38,wall)
                        collider(*at(u+edge*1.5,.09,1.19),1,d,2.38)
        for edge in (-1,1):
            if not floor:
                jamb=door_x+edge
                box(*at(jamb+edge*.045,-.045,1.19),.09,.09,2.38,'beam')
            box(*at(edge*(half-.24),-.04,z+(plan.storey-.18)/2),.15,.08,plan.storey-.18,'beam')
        box(*at(0,-.075,z+plan.storey-.09),plan.width-.32,.15,.18,'beam')

    for (u,start,low), (_,end,high) in plan.stair_routes():
        run, rise = end-start, high-low
        mid, z = (start+end)/2, (low+high)/2
        angle, length = atan2(rise,run), hypot(run,rise)
        # Displace the slab along its normal: the TOP must meet both decks exactly.
        # The outer wall occupies 18 cm of the bay; keep treads inside its face.
        u-=plan.stair_side*.1
        center = at(u,mid+.08*sin(angle),z-.08*cos(angle))
        collider(center[0],center[1],center[2]-.03,1.8,length,.16,side*angle)
        _flight(at,side,u+plan.stair_side*.05,start,end,low,high)
        edge = u-plan.stair_side*.9
        rail = edge+plan.stair_side*.05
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
            collider(*at(u,end-.06,rise/2-.14),1.8,.12,rise-.28)
        if high == (plan.floors-1)*plan.storey:
            box(*at(u,start-.05,high+.48),1.8,.1,.96,'cedar')
            collider(*at(u,start,high+.48),1.8,.1,.96)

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
        box(*at(0,depth/2,height+.1),plan.width,depth,.2,roof)
        box(*at(0,depth/2,height+.26),plan.width-.12,depth,.12,'slate')
