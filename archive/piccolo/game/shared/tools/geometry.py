"""Shared flat-shaded mesh builder. Z is up, +X points to the ferry."""
from math import cos, sin, pi, hypot
from palette import VARIANTS, colors

faces = []
shapes = []
joint = 0
signs = {'鳴坂商店':'red','松田写真館':'blue','ラムネ':'blue','潮風食堂':'pine','鳴坂港':'blue','〒':'red',
         '氷':'white','牛乳':'blue','本屋':'pine','喫茶':'red','パン':'clay','魚屋':'blue'}
night_start = len(colors)+len(signs)
tiles = {key:(i%8,i//8) for i,key in enumerate((*colors,*signs))}
tiles.update({key:(i%8,i//8) for i,key in enumerate(VARIANTS,night_start+8)})


def vec(x=0, y=0, z=0):
    return dict(x=x,y=y,z=z)


def transform(x=0, y=0, z=0):
    return dict(position=vec(x,y,z),rotation=dict(w=1,**vec()),scale=vec(1,1,1))


def sub(a,b):
    return tuple(x-y for x,y in zip(a,b))


def unit(a):
    length = hypot(*a)
    return tuple(x/length for x in a)


def cross(a,b):
    x,y,z=a
    u,v,w=b
    return y*w-z*v,z*u-x*w,x*v-y*u


def sway(root, height, amplitude):
    """One height profile for a whole plant, including attached fruit and flowers."""
    return lambda x,y,z: amplitude * min(1,max(0,(z-root)/height))**1.5


def drape(top, height, amplitude):
    return lambda x,y,z: -amplitude * min(1,max(0,(top-z)/height))


def face(color,*points,wind=None):
    a,b,c=points[:3]
    t=unit(sub(b,a))
    n=unit(cross(t,sub(c,a)))
    x,y=tiles[color]
    if len(points)>4:
        uv=tuple(((x+.5+.43*cos(i*2*pi/len(points)))/8,(y+.5-.43*sin(i*2*pi/len(points)))/8)
                 for i in range(len(points)))
    else:
        l,r=(.36,.64) if color in signs else (.07,.93)
        uv=tuple(((x+u)/8,(y+v)/8) for u,v in ((l,.93),(r,.93),(r,.07),(l,.07))[:len(points)])
    if wind:
        # OBJ's optional vt.w stores displacement independently of the atlas.
        uv=tuple((*tcoord,wind(*point)) for tcoord,point in zip(uv,points))
    faces.append((points,n,t,uv,joint))


def box(x,y,z,w,d,h,color,angle=0,*,wind=None):
    c,s=cos(angle),sin(angle)
    p=[(x+i*w/2,y+(j*d*c-k*h*s)/2,z+(j*d*s+k*h*c)/2)
       for k in (-1,1) for j in (-1,1) for i in (-1,1)]
    for f in [(0,1,5,4),(3,2,6,7),(1,3,7,5),(2,0,4,6),(4,5,7,6),(2,3,1,0)]:
        face(color,*(p[i] for i in f),wind=wind)


def rings(x,y,levels,color,count=8,*,wind=None):
    last=None
    for z,w,d in levels:
        row=[(x+w*cos((i+.5)*2*pi/count),y+d*sin((i+.5)*2*pi/count),z) for i in range(count)]
        if last:
            for i in range(count):
                face(color,last[i-1],last[i],row[i],row[i-1],wind=wind)
        else:
            face(color,*reversed(row),wind=wind)
        last=row
    face(color,*row,wind=wind)


def puff(x,y,z,w,d,h,color,*,wind=None):
    rings(x,y,[(z+h*a,w*b,d*b) for a,b in [(-.92,.43),(-.2,1),(.55,.85),(.98,.33)]],color,7,wind=wind)


def collider(x,y,z,w,d,h,angle=0):
    pose=transform(x,y,z)
    if angle:
        pose['rotation'].update(w=cos(angle/2),x=sin(angle/2))
    shapes.append(dict(geometry={'$typeName':'Box','$context':dict(half_extents=vec(w/2,d/2,h/2))},local_transform=pose))


def write_obj(out,name,faces):
    indices=sum(3*(len(p)-2) for p,*_ in faces)
    if not 0<indices<65536:
        raise ValueError(f'{name}: {indices} OBJ indices outside engine limits')
    with (out/(name+'.obj')).open('w') as f:
        if any(len(uv[0])==3 for _,_,_,uv,_ in faces):
            f.write('o wind\n')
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
