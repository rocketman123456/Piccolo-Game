"""Quarter-metre courses, shared by Building Studio, mesh bake and Room Studio."""
from geometry import box, collider
from palette import colors, VARIANTS

CELL = .25
MATERIALS = {
    'W': ('cream','米黄'), 'C': ('cedar','杉木'), 'B': ('beam','深木'), 'S': ('stone','石灰'),
    'T': ('tile','青瓦'), 'G': ('glass','玻璃'), 'M': ('mint','薄荷绿'), 'R': ('clay','陶瓦'),
    'D': ('slate','青灰'), 'A': ('chalk','象牙白'), 'F': ('redCloth','红布')
}
PALETTE = [dict(value=key,label=label,color=colors[VARIANTS.get(tile,tile)])
           for key,(tile,label) in MATERIALS.items()]


def compile_grid(plan, layers, door):
    if layers is None:
        return None
    if not isinstance(layers,dict):
        raise ValueError('拼装数据无效')
    nx,ny = int(plan.width*2)*2,int(plan.depth*4)
    shell=plan.room_geometry(0)
    floors = []
    seen = 0
    for floor in range(plan.floors):
        cells = {}
        for z in range(-1,13 if floor==plan.floors-1 else 12):
            key = f'{floor}:{z}'
            if key not in layers:
                continue
            seen += 1
            rows = layers[key]
            if not isinstance(rows,list) or len(rows)!=ny or any(type(row)!=str or len(row)!=nx for row in rows):
                raise ValueError('拼装网格与建筑尺寸不符')
            for y,row in enumerate(rows):
                for x,value in enumerate(row):
                    if value=='.':
                        continue
                    if value not in MATERIALS:
                        raise ValueError('未知拼装材料')
                    edge = x in (0,nx-1) or y in (0,ny-1)
                    stair = (plan.floors>1 and (x if plan.stair_side<0 else nx-1-x)*CELL<shell['stairWidth']
                             and plan.stair_start<=(y+.5)*CELL<plan.stair_end)
                    if 0<=z<10 and floor==0 and y==0 and abs((x+.5-nx/2)*CELL-door)<1:
                        raise ValueError('请留出滑门位置')
                    if (z==-1 and stair) or (0<=z<12 and not edge and (stair or z*CELL>=plan.storey-shell['ceiling'])):
                        raise ValueError('不能占用梯段或楼板')
                    cells[x,y,z] = value
        floors.append(tuple(merge(cells,nx)))
    if seen!=len(layers):
        raise ValueError('拼装楼层或高度无效')
    return tuple(floors)


def merge(cells,nx):
    # Iterate in course, row, column order. Never merge finishes or the roof into a wall.
    for x,y,z in list(cells):
        value = cells.get((x,y,z))
        if not value:
            continue
        a,b,c = x+1,y+1,z+1
        while cells.get((a,y,z))==value:
            a+=1
        while all(cells.get((i,b,z))==value for i in range(x,a)):
            b+=1
        if z>=0:
            while c<12 and all(cells.get((i,j,c))==value for j in range(y,b) for i in range(x,a)):
                c+=1
        for k in range(z,c):
            for j in range(y,b):
                for i in range(x,a):
                    del cells[i,j,k]
        yield ((x+a-nx)*CELL/2,(y+b)*CELL/2,0 if z<0 else (z+c)*CELL/2,
               (a-x)*CELL,(b-y)*CELL,0 if z<0 else (c-z)*CELL,MATERIALS[value][0])


def room_blocks(plan,floor,mirror=1):
    data=dict(top=floor==plan.floors-1)
    if plan.grid is not None:
        codes={tile:key for key,(tile,_) in MATERIALS.items()}
        nx,ny=int(plan.width/CELL),int(plan.depth/CELL)
        cells=['.']*(nx*ny*(14 if data['top'] else 13))
        for x,y,z,w,d,h,tile in plan.grid[floor]:
            left=int((mirror*x+(plan.width-w)/2)/CELL)
            front=int((y-d/2)/CELL)
            bottom=int((z-h/2)/CELL)+1 if h else 0
            for k in range(bottom,bottom+max(1,int(h/CELL))):
                for j in range(front,front+int(d/CELL)):
                    start=(k*ny+j)*nx+left
                    cells[start:start+int(w/CELL)]=codes[tile]*int(w/CELL)
        data['courses']=''.join(cells)
    return data


def emit_grid(plan,at,glazing,part=None):
    for floor,blocks in enumerate(plan.grid):
        if part: part(floor)
        base = floor*plan.storey
        for x,y,z,w,d,h,tile in blocks:
            if not h:
                box(*at(x,y,base+.002),w,d,.004,tile)
                continue
            roof = z>=3
            center = at(x,y,plan.height+h/2 if roof else base+z)
            collider(*center,w,d,h)
            if tile=='glass' and not roof:
                glazing(*center,max(w,d),h,min(w,d),1,'beam',d>w)
            else:
                box(*center,w,d,h,tile)
            # Cap completed walls at the next floor.
            gap = plan.storey-3
            if not roof and z+h/2==3 and gap>0:
                cap = at(x,y,base+3+gap/2)
                box(*cap,w,d,gap,'beam')
                collider(*cap,w,d,gap)
    if part: part(None)
