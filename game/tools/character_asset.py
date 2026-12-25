"""Single-character compiler shared by the editor and district bake. No Pillow dependency."""
import json
import os
import re
import sys
from pathlib import Path
from tempfile import NamedTemporaryFile

import geometry
from geometry import transform, tiles
from palette import colors, VARIANTS
from people import assemble, model_scale, skin
from motions import motion_set
from person_catalog import catalog

project = Path(__file__).resolve().parents[1]
url = 'asset/objects/narusaka/'


def component(name, **data):
    return {'$typeName':name+'Component','$context':data}


def mesh(name):
    return dict(material=url+'paint.material.json',obj_file_ref=url+name,transform=transform())


def validate_fields(look, schema):
    options, ranges = schema['options'], schema['ranges']
    if not isinstance(look, dict) or ('extras' in options and not isinstance(look.get('extras'), list)):
        raise ValueError('Incomplete character recipe')
    fields = options.keys() | ranges.keys()
    if look.keys() != fields:
        raise ValueError('Missing or unknown character fields: ' + ', '.join(sorted(fields ^ look.keys())))
    for key, choices in options.items():
        values = look[key] if key == 'extras' else [look[key]]
        for value in values:
            if value not in choices:
                raise ValueError(f'Invalid {key}: {value}')
    for key, (low, high, _) in ranges.items():
        if type(look[key]) is not int or not low <= look[key] <= high:
            raise ValueError(f'{key} must be an integer in {low}..{high}')


def validate(look):
    validate_fields(look, catalog)
    extras = look['extras']
    if len(set(extras)) != len(extras) or any(len(set(extras).intersection(group)) > 1 for group in catalog['exclusive']):
        raise ValueError('Duplicate accessory or conflicting hats')
    return look


def read_look(path):
    return validate(json.loads(path.read_text(encoding='utf8')))


def playback(look):
    speed = look['tempo'] / 100
    return [(stem, duration / speed) for stem, duration in motion_set(look, catalog)]


def preview(look, include_motion=True, animal=False):
    if animal:
        import animals, quadruped
        validate_fields(look, animals.catalog)
        animals.assemble(look)
        scale = quadruped.scale(look)
        rig, motions = quadruped.RIG, quadruped.playback
    else:
        assemble(validate(look))
        scale = model_scale(look)['z']
        rig, motions = 'Ritsu', playback
    pigments = {tile: int(colors[VARIANTS.get(key, key)], 16) for key, tile in tiles.items()
                if VARIANTS.get(key, key) in colors}
    faces = []
    for points, normal, _, uv, joint in geometry.faces:
        u, v = uv[0]
        faces.append([pigments[int(8*u), int(8*v)], joint - 1, *normal,
                      *[round(c, 6) for point in points for c in point]])
    geometry.faces.clear()
    result = {'faces': faces, 'scale': scale, 'animal': animal}
    if include_motion:
        result['colors'] = {key: pigments[tile] for key, tile in tiles.items() if tile in pigments}
        folder = project / url
        result['skeleton'] = json.loads((folder / (rig + '.skeleton.json')).read_text(encoding='utf8'))
        result['clips'] = []
        for stem, duration in motions(look):
            clip = json.loads((folder / (stem + '.animation_clip.json')).read_text(encoding='utf8'))
            result['clips'].append({'duration': duration, 'clip': clip['clip_data']})
    return result


def object_path(name, root, recipe):
    if not re.fullmatch('[A-Za-z][A-Za-z0-9_]{0,47}', name):
        raise ValueError('Use 1-48 letters, digits or underscores. Start with a letter.')
    obj = Path('objects/narusaka') / (name + '.object.json')
    if (root / obj).exists() and not (root / recipe).is_file():
        raise ValueError(f'Object already exists: {name}')
    return obj


def compile_animal(name, look, root):
    import animals, quadruped
    obj = object_path(name, root, Path('animals') / (name + '.animal.json'))
    validate_fields(look, animals.catalog)
    animals.assemble(look)
    size = quadruped.scale(look)
    model = mesh(name + '.mesh_bind.json')
    model['transform']['scale'] = geometry.vec(size, size, size)
    rig = url + quadruped.RIG
    clips = quadruped.playback(look)
    blend = dict(clip_count=3, blend_ratio=[0]*3, blend_weight=[1]*3,
                 blend_clip_file_path=[url + stem + '.animation_clip.json' for stem, _ in clips],
                 blend_clip_file_length=[duration for _, duration in clips],
                 blend_anim_skel_map_path=[rig + '.skeleton_map.json']*3,
                 blend_mask_file_path=[rig + '.skeleton_mask.json']*3)
    animation = dict(locomotion=True, skeleton_file_path=quadruped.SKELETON, frame_position=0, blend_state=blend)
    definition = dict(components=[component('Transform', transform=transform()),
                                  component('Animation', animation_res=animation),
                                  component('Mesh', mesh_res=dict(sub_meshes=[model]))])
    return {obj: json.dumps(definition, indent=2, separators=(',', ':')) + '\n',
            obj.parent / (name + '.mesh_bind.json'): json.dumps(skin(), separators=(',', ':')) + '\n'}


def compile_look(name, look, root):
    obj = object_path(name, root, Path('people') / (name + '.person.json'))
    folder = obj.parent
    look = validate(look)
    assemble(look)
    result = {folder / (name + '.mesh_bind.json'): json.dumps(skin(), separators=(',', ':')) + '\n'}

    # The player owns the authored camera, motor and scripts. Copies inherit only the shared rig.
    definition = json.loads((root / folder / 'Ritsu.object.json').read_text(encoding='utf8'))
    if name != 'Ritsu':
        parts = [p for p in definition['components'] if p['$typeName'] in
                 ('TransformComponent', 'AnimationComponent', 'MeshComponent')]
        parts.extend([component('AudioSource', play_on_start=False, spatial=True),
                      component('Lua', script_file='asset/scripts/footsteps.lua')])
        definition = dict(components=parts)
    components = {part['$typeName']: part['$context'] for part in definition['components']}
    # Preserve the player's authored mix level. NPCs share a quieter baseline.
    if components.get('LuaComponent', {}).get('script_file') == 'asset/scripts/footsteps.lua':
        pitch, weight = {'boots': (.955, 1.07), 'loafers': (1., 1.),
                         'highTops': (1.025, .94), 'sneakers': (1.045, .87)}[look['shoes']]
        audio = components['AudioSourceComponent']
        audio.update(pitch=round(pitch + (look['tempo']-100)*.001, 3), follow=False)
        if name != 'Ritsu':
            audio['volume'] = round(.085 * weight, 3)
    meshes = components['MeshComponent']['mesh_res']['sub_meshes']
    if name != 'Ritsu':
        meshes[:] = [mesh(name + '.mesh_bind.json')]
    meshes[0]['transform']['scale'] = model_scale(look)
    blend = components['AnimationComponent']['animation_res']['blend_state']
    motions = playback(look)
    blend['blend_clip_file_path'] = [url + stem + '.animation_clip.json' for stem, _ in motions]
    blend['blend_clip_file_length'] = [duration for _, duration in motions]
    result[obj] = json.dumps(definition, indent=2, separators=(',', ':')) + '\n'
    return result


def bake(name,look,root):
    for path,data in compile_look(name,look,root).items():
        (root/path).write_text(data)


def publish(name,look,source,project_assets,runtime,animal=False):
    if name == 'Ritsu' and (animal or source != name):
        raise ValueError('Cannot replace the player with a copy')
    if animal:
        files = compile_animal(name, look, project_assets)
        recipe = Path('animals') / (name + '.animal.json')
    else:
        files = compile_look(name, look, project_assets)
        recipe = Path('people') / (name + '.person.json')
    files[recipe]=json.dumps(look,separators=(',',':'))+'\n'
    staged={}
    backups={}
    try:
        for root in dict.fromkeys((project_assets.resolve(),runtime.resolve())):
            for relative,contents in files.items():
                target=root/relative
                target.parent.mkdir(parents=True,exist_ok=True)
                if target.exists() and (source!=name or not (root/recipe).is_file()):
                    raise ValueError(f'Asset already exists: {target.name}')
                with NamedTemporaryFile('w',dir=target.parent,delete=False,encoding='utf8') as tmp:
                    staged[target]=Path(tmp.name)
                    tmp.write(contents)
        for target,tmp in staged.items():
            if source!=name:
                # An exclusive link also protects case-insensitive filesystems and concurrent saves.
                os.link(tmp,target)
                backups[target]=None
            else:
                backups[target]=target.read_bytes() if target.exists() else None
                tmp.replace(target)
    except (OSError,ValueError):
        for target,old in backups.items():
            if old is None:
                target.unlink(missing_ok=True)
            else:
                target.write_bytes(old)
        raise
    finally:
        for tmp in staged.values():
            tmp.unlink(missing_ok=True)


def editor_job(directory):
    request=json.loads((directory/'request.json').read_text(encoding='utf8'))
    try:
        animal = request.get('type') == 'animal'
        if request['action']=='preview':
            response = preview(request['look'], request.get('motion', True), animal)
        elif request['action']=='save':
            publish(request['name'],request['look'],request['source'],project/'asset',Path(request['runtime']),animal)
            response={'saved':True}
        else:
            raise ValueError('Unknown character operation')
    except (OSError,KeyError,TypeError,ValueError) as error:
        response={'error':str(error)}
    (directory/'result.json').write_text(json.dumps(response,separators=(',',':')),encoding='utf8')


if __name__=='__main__':
    editor_job(Path(sys.argv[1]))
