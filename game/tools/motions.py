"""Bake shared locomotion and gesture clips on the district's flat skeleton."""
from math import cos, sin, pi
from geometry import vec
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


def farm_pose(action, t):
    # Keep feet planted while the hips descend. Reach out, then draw the harvest in.
    f = (1-cos(t))*.5
    lift = sin(t)**2 if t < pi else 0
    pull = sin(t)**2 if t > pi else 0
    bend, squat = {'strike': (.68,.39), 'sow': (.85,.65),
                   'water': (.38,.23), 'harvest': (1.03,.86)}[action]
    bend, squat = bend*f, squat*f
    pose = {'hips': (0,0,0,-.784*(1-cos(squat))),
            'chest': (bend-.15*lift,0,(.24*lift-.18*f) if action=='strike' else .1*f,0),
            'head': (.22*f-bend*.35,0,0,0)}
    for side,sign in [('R',-1),('L',1)]:
        pose[side+'Thigh'] = (-squat,0,0,0)
        pose[side+'Knee'] = (2*squat,0,0,0)
        pose[side+'Shoe'] = (-squat,0,0,0)
        if action == 'strike':
            arm, elbow, roll = -1.22*f-1.55*lift, -.34*f-.81*lift, .32*f
        elif action == 'water':
            arm, elbow, roll = -1.37*f, -.5*f, (.23+.19*sin(2*t))*f
        elif action == 'sow':
            arm, elbow, roll = (-1.32*f,-.26*f,.39*f*sin(2*t)) if side=='R' else (-.58*f,-1.16*f,.16*f)
        else:
            arm, elbow, roll = -1.19*f-.29*pull, -.16*f-1.28*pull, .21*f
        pose[side+'Arm'] = (arm,sign*roll,0,0)
        pose[side+'Elbow'] = (elbow,0,0,0)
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
    for action in ('strike','sow','water','harvest'):
        result['farm_'+action] = bake_clip(lambda t: farm_pose(action, t))
    for action, spec in catalog['gestures'].items():
        for bone,keys in spec.get('tracks',{}).items():
            if (bone not in {node['name'] for node in BONES} or len(keys)<2 or
                any(len(key)!=4 for key in keys) or keys[0][0]!=0 or keys[-1][0]!=1 or
                any(a[0]>=b[0] for a,b in zip(keys,keys[1:])) or keys[0][1:]!=keys[-1][1:]):
                raise ValueError(f'Invalid looping track {action}/{bone}')
        result['gesture_'+action] = bake_clip(lambda t: gesture(action, spec, t))
    return result
