"""Assemble a look on the common rig. Forward is -Y; binding zero is reserved."""
import geometry
from geometry import transform, sub, vec
from portrait import portrait
from wardrobe import dress, limbs
from person_catalog import catalog


def rig_builder():
    bones, pivots = [], []

    def bone(name, parent, x, y, z):
        pivot = x,y,z
        local = sub(pivot,pivots[parent]) if bones else pivot
        inverse = {'v'+str(i):float(i%5==0) for i in range(16)}
        inverse.update(v3=-x,v7=-y,v11=-z)
        index = len(bones)
        bones.append(dict(name=name,index=index,parent_index=parent,binding_pose=transform(*local),tpose_matrix=inverse))
        pivots.append(pivot)
        return index

    return bones, bone


def skeleton():
    bones, bone = rig_builder()
    hip = bone('hips',2147483647,0,0,.9)
    chest = bone('chest',hip,0,0,.96)
    bone('head',chest,0,0,1.46)
    for s,side in [(-1,'R'),(1,'L')]:
        arm = bone(side+'Arm',chest,s*.214,0,1.322)
        bone(side+'Elbow',arm,s*.214,0,1.055)
        leg = bone(side+'Thigh',hip,s*.092,0,.884)
        knee = bone(side+'Knee',leg,s*.092,0,.492)
        bone(side+'Shoe',knee,s*.092,0,.1)
    return bones


BONES = skeleton()
JOINTS = {b['name']:b['index']+1 for b in BONES}


def model_scale(look):
    # Apply height after skinning, not to the vertices of the shared skeleton.
    # 180 cm is the original unadorned figure. Hats and hair can extend above it.
    size = look['height'] / 180
    return vec(size, size, size)


def shape_body(look):
    build = look['build'] / 100
    shoulder, hip = {'neutral': (1, 1), 'male': (1.09, .98), 'female': (.91, 1.04)}[look['gender']]
    if build == shoulder == hip == 1:
        return
    # Keep the head independent of the build slider. Garments move with their
    # body region, and their normals follow the inverse transpose of its scale.
    upper = {index for name, index in JOINTS.items() if name.endswith(('Arm', 'Elbow', 'chest'))}
    depth = (.5 + .5 * build) * (.95 if look['gender']=='female' else 1)
    for i, (points, n, t, uv, joint) in enumerate(geometry.faces):
        if joint == JOINTS['head']:
            continue
        width = build * (shoulder if joint in upper else hip)
        vertices = tuple((x * width, y * depth, z) for x, y, z in points)
        normal = geometry.unit((n[0] / width, n[1] / depth, n[2]))
        tangent = geometry.unit((t[0] * width, t[1] * depth, t[2]))
        geometry.faces[i] = vertices, normal, tangent, uv, joint


def assemble(look):
    look = look.copy()
    pieces = []
    for slot, options in catalog['parts'].items():
        values = look[slot] if slot == 'extras' else [look[slot]]
        for key in values:
            if key not in options:
                continue
            part = options[key]
            pieces.extend(part['pieces'])
            if slot != 'extras':
                look[slot] = part['base']
    try:
        dress(look, JOINTS)
        geometry.joint = JOINTS['head']
        portrait(look)
        limbs(look, JOINTS)
        for piece in pieces:
            geometry.joint = JOINTS[piece['joint']]
            color = piece['color']
            if color.startswith('$'):
                color = look[color[1:]]
            x,y,z = piece['position']
            draw = {'box':geometry.box,'puff':geometry.puff}[piece['shape']]
            for side in (-1,1) if piece.get('mirror') else (1,):
                draw(side*x,y,z,*piece['size'],color)
        shape_body(look)
    except (KeyError, ValueError, TypeError):
        geometry.faces.clear()
        raise
    finally:
        geometry.joint = 0


def skin():
    # Share vertices within a facet, but never across UV, normal or joint seams.
    vertices,indices,bindings = [],[],[]
    fields = 'px py pz nx ny nz tx ty tz u v'.split()
    for points,n,t,uv,j in geometry.faces:
        start = len(vertices)
        for point,tex in zip(points,uv):
            vertices.append(dict(zip(fields,(round(v,6) for v in point+n+t+tex))))
            bindings.append(dict(index0=j,index1=0,index2=0,index3=0,weight0=1,weight1=0,weight2=0,weight3=0))
        for k in range(2,len(points)):
            indices.extend((start,start+k-1,start+k))
    geometry.faces.clear()
    if len(vertices)>65536:
        raise ValueError('Character exceeds 16-bit vertex limit')
    return dict(vertex_buffer=vertices,index_buffer=indices,bind=bindings)
