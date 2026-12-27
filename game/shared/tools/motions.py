"""Bake shared locomotion and gesture clips on the district's flat skeleton."""
from math import asin, atan2, cos, hypot, pi, sin, sqrt
from geometry import sub, unit, vec
from people import BONES

SLOTS = ('idle', 'walk', 'run')


def rotation(pitch, roll, yaw):
    # Pitch about X, roll about Y, then turn around the vertical axis.
    x,y,z = pitch/2, roll/2, yaw/2
    a,b,c = cos(x),cos(y),cos(z)
    i,j,k = sin(x),sin(y),sin(z)
    return dict(w=round(a*b*c+i*j*k,7), x=round(i*b*c-a*j*k,7),
                y=round(a*j*c+i*b*k,7), z=round(a*b*k-i*j*c,7))


def locomotion(gait, profile, slot, t):
    stride, swing = profile['stride'], profile['swing']
    moving, running = slot > 0, slot == 2
    lean = profile['lean'] + (0 if not moving else .17 if running else .045)
    breath = .014*sin(t)
    bounce = .003*sin(t) if not moving else -.024-(.046 if running else .024)*cos(2*t)
    crouch = .37 if gait == 'sneak' else 0
    if gait == 'energetic':
        bounce += .012*(1-cos(2*t))
    pose = {'hips': (0,0,0,bounce*stride**2-.78*(1-cos(crouch))),
            'chest': (lean+breath,0,(.08 if moving else .03)*sin(t),0),
            'head': (-lean*.7-breath,0,(.06 if moving else profile['turn'])*sin(t),0)}
    # Both speeds share the same foot contact phase at 0 and 0.5.
    for side, sign in [('R',-1), ('L',1)]:
        cycle = sign*cos(t)
        lift = max(0,-sign*sin(t))
        if gait == 'march': lift **= .65
        thigh = -crouch - stride*((0,.44,.72)[slot]*cycle+(0,.31,.48)[slot]*lift)
        knee = 2*crouch + stride*(0,.62,1.13)[slot]*lift
        if gait == 'march' and moving:
            thigh -= .29*lift
            knee += .19*lift
        pose[side+'Thigh'] = (thigh,0,0,0)
        pose[side+'Knee'] = (knee,0,0,0)
        pose[side+'Shoe'] = (-(thigh+knee)*.9,0,0,0)
        arm = (.05+breath*2,.32*cycle+.10,.56*cycle+.31)[slot]*swing
        elbow = profile['elbow'] - (.62 if running else 0 if moving else -.08)
        if gait == 'sneak': arm -= .25
        if gait == 'relaxed': arm += .07*sin(2*t)
        pose[side+'Arm'] = (arm, -sign*(.065 if running else .03),0,0)
        pose[side+'Elbow'] = (elbow,0,0,0)
    return pose


def gesture(action, spec, t):
    if 'tracks' in spec:
        pose = {}
        phase = t/(2*pi)
        for bone, keys in spec['tracks'].items():
            for a,b in zip(keys,keys[1:]):
                if phase <= b[0]:
                    amount = (phase-a[0])/(b[0]-a[0])
                    pose[bone] = (*(x+(y-x)*amount for x,y in zip(a[1:],b[1:])),0)
                    break
        return pose
    # All gestures return to a relaxed pose with a short pause between repetitions.
    f = min(1, (1-cos(t))*.78)
    pose = {'hips':(0,0,0,.003*sin(t)), 'chest':(.014*sin(t),0,0,0)}
    if action == 'wave':
        pose['RArm'] = (-.22*f,1.34*f,0,0)
        pose['RElbow'] = (-.24*f,(1.49+.4*sin(4*t))*f,0,0)
        pose['head'] = (0,-.09*f,-.15*f,0)
    elif action == 'bow':
        pose['chest'] = (.74*f,0,0,0)
        pose['head'] = (.12*f,0,0,0)
        for side in 'RL': pose[side+'Arm'] = (-.62*f,0,0,0)
    elif action == 'nod':
        pose['head'] = (.32*f*(.55+.45*cos(3*t)),0,0,0)
    elif action == 'lookAround':
        pose['head'] = (.08*sin(2*t),0,.68*sin(t),0)
        pose['chest'] = (0,0,.15*sin(t),0)
    elif action in ('stretch','cheer'):
        cheer = action == 'cheer'
        raise_arms = f*(2.53+.26*cos(4*t)) if cheer else 2.89*f
        pose['head'] = (-.21*f,0,0,0)
        pose['chest'] = (-.1*f,0 if cheer else .21*sin(2*t)*f,0,0)
        for side, sign in [('R',1), ('L',-1)]:
            pose[side+'Arm'] = (0,sign*raise_arms,0,0)
            pose[side+'Elbow'] = (-.28*f,sign*.22*f,0,0)
        if cheer: pose['hips'] = (0,0,0,.055*f*(1-cos(4*t)))
    return pose


# Normalized time, spine pitch, knee half-angle, shoulder turn, rear grip
# reach/height, shaft pitch. The working edge meets the bed at frame 13.
SWINGS = {
    'hoe': ((.14,.18,.20,0,.34,.96,.38), (.35,.06,.11,.17,.33,1.23,-.52),
            (13/24,.73,.65,-.08,.39,.81,.74), (.73,.75,.70,-.12,.26,.77,.67),
            (.87,.26,.27,0,.31,.95,.30)),
    'axe': ((.14,.12,.18,0,.34,.98,.28), (.32,-.10,.12,.30,.31,1.36,-1.05),
            (13/24,.64,.57,-.17,.36,.87,.66), (.63,.69,.61,-.19,.34,.85,.65),
            (.87,.20,.22,0,.33,1.02,.21)),
    'pick': ((.14,.16,.22,0,.34,1,.25), (.33,-.12,.10,.12,.31,1.43,-1.25),
             (13/24,.71,.64,-.06,.36,.86,.61), (.65,.76,.68,-.06,.34,.84,.59),
             (.87,.23,.25,0,.32,1.02,.24)),
    'water': ((.14,.14,.12,0,.31,1.04,0), (.32,.42,.19,-.13,.45,1.10,.72),
              (.50,.50,.23,0,.49,1.07,.84), (.70,.43,.20,.13,.45,1.09,.74),
              (.87,.15,.13,0,.32,1.04,0)),
}


def _arm(pose, side, sign, hand, weight):
    # Solve in chest space. Project the elbow pole off the shoulder-to-palm
    # line so both palms stay on the handle even through the overhead arc.
    bend, _, turn, _ = pose['chest']
    drop = pose['hips'][3]
    x,y,z = sub(hand,(0,0,.96+drop))
    x,y = x*cos(turn)+y*sin(turn), y*cos(turn)-x*sin(turn)
    delta = (x-sign*.214,y*cos(bend)+z*sin(bend),z*cos(bend)-y*sin(bend)-.362)
    axis = unit(delta)
    reach = min(.536,hypot(*delta))
    pole = (sign,.55,-.65)
    dot = sum(a*b for a,b in zip(axis,pole))
    out = unit(tuple(b-dot*a for a,b in zip(axis,pole)))
    along = (reach**2+.267**2-.269**2)/(2*reach)
    offset = sqrt(max(0,.267**2-along**2))
    upper = tuple(along*a+offset*b for a,b in zip(axis,out))
    pitch = atan2(upper[1],-upper[2])
    roll = -asin(upper[0]/.267)
    x,y,z = unit(tuple(reach*a-b for a,b in zip(axis,upper)))
    y,z = y*cos(pitch)+z*sin(pitch),z*cos(pitch)-y*sin(pitch)
    x,z = x*cos(roll)-z*sin(roll),z*cos(roll)+x*sin(roll)
    # The solver swings about X after abduction; rotation() expects Y after X.
    pose[side+'Arm'] = (atan2(sin(pitch),cos(pitch)*cos(roll))*weight,
                        asin(cos(pitch)*sin(roll))*weight,atan2(sin(pitch)*sin(roll),cos(roll))*weight,0)
    pose[side+'Elbow'] = (asin(y)*weight,atan2(-x,-z)*weight,0,0)


def farm_pose(action, t):
    u = t/(2*pi)
    def ease(a,b):
        v = max(0,min(1,(u-a)/(b-a)))
        return v*v*(3-2*v)
    if action in SWINGS:
        keys = SWINGS[action]
        weight = ease(0,.14)-ease(.87,1)
        for a,b in zip(keys,keys[1:]):
            if u <= b[0]: break
        f = ease(a[0],b[0])
        bend,squat,turn,reach,height,angle = (v+(w-v)*f for v,w in zip(a[1:],b[1:]))
        bend *= weight
        squat *= weight
        turn *= weight
        water = action=='water'
        shift = .11*sin(turn*6) if water else -.23*turn
        gap = .16 if water else .235
        hands = ((shift,-reach,height),(shift,-reach-gap*cos(angle),height-gap*sin(angle)))
    else:
        harvest = action=='harvest'
        weight = ease(0,.29)-ease(.76,1)
        down = ease(0,.46)-ease(.54 if harvest else .66,1)
        pull = ease(.49,.73)-ease(.73,1)
        bend,squat = (1.03 if harvest else .86)*down,(.99 if harvest else .84)*down
        turn = (.12 if harvest else .25)*weight-.38*pull
        if harvest:
            hands = [(s*.087,-.34-.25*down+.12*pull,.94-.77*down+.20*pull) for s in (-1,1)]
        else:
            hands = ((-.16+.39*ease(.34,.66),-.38-.26*down,.91-.55*down+.08*pull),
                     (.12,-.32,.96-.38*down))
    pose = {'hips': (0,0,0,-.784*(1-cos(squat))),
            'chest': (bend,0,turn,0), 'head': (.37*weight-.57*bend,0,-.65*turn,0)}
    for side,sign,hand in zip('RL',(-1,1),hands):
        pose[side+'Thigh'] = (-squat,0,0,0)
        pose[side+'Knee'] = (2*squat,0,0,0)
        pose[side+'Shoe'] = (-squat,0,0,0)
        _arm(pose,side,sign,hand,weight)
    return pose


def bake_clip(sample, bones=BONES, skeleton='asset/objects/narusaka/Ritsu.skeleton.json'):
    channels = [dict(name=b['name'],rotation_keys=[],position_keys=[],scaling_keys=[]) for b in bones]
    for frame in range(25):
        pose = sample((frame % 24)*pi/12)
        for channel in channels:
            pitch, roll, yaw, dz = pose.get(channel['name'], (0,0,0,0))
            channel['rotation_keys'].append(rotation(pitch,roll,yaw))
            channel['position_keys'].append(vec(z=round(dz,6)))
            channel['scaling_keys'].append(vec(1,1,1))
    return dict(node_map=dict(convert=[b['name'] for b in bones]),
                clip_data=dict(total_frame=25,node_count=len(bones),node_channels=channels),
                skeleton_file_path=skeleton)


def motion_set(look, catalog):
    gait, action = look['gait'], look['action']
    profile = catalog['gaits'][gait]
    prefix = '' if gait == 'student' else gait + '_'
    durations = profile['idle'], profile['period'], profile['run']
    return [('gesture_'+action, catalog['gestures'][action]['seconds']) if i == 0 and action != 'default' else (prefix+slot, durations[i])
            for i, slot in enumerate(SLOTS)]


def library(catalog):
    result = {}
    for gait in catalog['options']['gait']:
        profile = catalog['gaits'][gait]
        for slot, (stem, _) in enumerate(motion_set(dict(gait=gait, action='default'), catalog)):
            result[stem] = bake_clip(lambda t: locomotion(gait, profile, slot, t))
    for action in (*SWINGS,'sow','harvest'):
        result['farm_'+action] = bake_clip(lambda t: farm_pose(action, t))
    for action, spec in catalog['gestures'].items():
        for bone,keys in spec.get('tracks',{}).items():
            if (bone not in {node['name'] for node in BONES} or len(keys)<2 or
                any(len(key)!=4 for key in keys) or keys[0][0]!=0 or keys[-1][0]!=1 or
                any(a[0]>=b[0] for a,b in zip(keys,keys[1:])) or keys[0][1:]!=keys[-1][1:]):
                raise ValueError(f'Invalid looping track {action}/{bone}')
        result['gesture_'+action] = bake_clip(lambda t: gesture(action, spec, t))
    return result
