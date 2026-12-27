"""Resolve authored buildings and grouped props before emitting the two district layers."""
from math import sin, cos, radians, isfinite
from geometry import transform, vec
from buildings import Building

DEFAULTS = dict(storey=3.25, panes=3, roofStyle='auto', blocks=None)


def street_plan(spec):
    plan = Building(spec['width'],spec['depth'],spec['floors'],spec['storey'],
                    panes=spec['panes'],roof_style=spec['roofStyle'],blocks=spec.get('blocks'))
    if plan.width not in (7.5,8) or not 11 <= plan.depth <= 12.25 or plan.storey not in (3,3.25) or plan.depth % .25:
        raise ValueError('Building does not fit the street lot or room layout')
    return plan


def expand(layout, catalog):
    def lot(row):
        if not isinstance(row,dict):
            if row[0] != 'lane':
                raise ValueError('Expected a building prefab or lane')
            return row
        spec = {**DEFAULTS,**catalog['buildings'][row['prefab']]}
        params = row.get('overrides',{})
        if set(params)-set(spec) or not isfinite(row['x']) or row['x'] % .25:
            raise ValueError('Unknown building option or invalid position')
        result = {**spec,**params}
        plan = street_plan(result)
        if result['sign'] and result['sign'] not in layout['shops']:
            raise ValueError('Unknown shop sign')
        return ['house',row['x'],plan,result['wall'],result['roof'],result['sign']]
    for side in ('north','south'):
        layout[side] = [lot(row) for row in layout[side]]
        if len({row[1] for row in layout[side]})!=len(layout[side]):
            raise ValueError(f'Duplicate building position on {side}')
    return layout


def instantiate(level, instances, catalog, url):
    # Object IDs are independent of the asset ID. Remove only previously generated groups.
    managed = set(level.pop('prefab_instances',[]))
    level['objects'][:] = [o for o in level['objects'] if o['name'] not in managed]
    level['triggers'][:] = [t for t in level['triggers'] if t.get('target') not in managed]
    names = {o['name'] for o in level['objects']}
    triggers = {t.get('id') for t in level['triggers']}
    emitted = []
    for name,entry in instances.items():
        group = catalog['groups'][entry['prefab']]
        x,y,z = entry['at']
        yaw = radians(entry.get('yaw',0))
        if not name or not all(map(isfinite,(x,y,z,yaw))):
            raise ValueError('Invalid prefab pose')
        for module in group:
            key = entry.get('names',{}).get(module.get('suffix',''),name + module.get('suffix',''))
            if key in names:
                raise ValueError('Duplicate prefab instance: '+key)
            names.add(key)
            emitted.append(key)
            a,b,c = module.get('offset',[0,0,0])
            pose = transform(round(x+a*cos(yaw)-b*sin(yaw),6), round(y+a*sin(yaw)+b*cos(yaw),6), round(z+c,6))
            angle = 0 if 'light' in module else yaw+radians(module.get('yaw',0))
            pose['rotation'].update(w=cos(angle/2),z=sin(angle/2))
            parts = [{'$typeName':'TransformComponent','$context':{'transform':pose}}]
            if 'light' in module:
                parts.append({'$typeName':'PointLightComponent','$context':{'flux':vec(*module['light']),
                              'cast_shadows':module.get('shadows',False)}})
            level['objects'].append(dict(name=key,definition=url+module['asset']+'.object.json',instanced_components=parts))
            if 'trigger' in module:
                trigger = dict(module['trigger'])
                trigger['id'] = entry.get('triggerId',trigger['id'].replace('$id',name))
                if trigger['id'] in triggers or trigger['radius']<=0:
                    raise ValueError('Invalid trigger: '+trigger['id'])
                triggers.add(trigger['id'])
                level['triggers'].append(dict(trigger,center=pose['position'],target=key))
    level['prefab_instances'] = emitted
