"""Shared four-legged rig. Model coordinates are metres before the recipe's uniform scale."""
import json
from math import cos, pi, sin
from pathlib import Path

import geometry
from motions import bake_clip
from people import rig_builder

RIG = 'Quadruped'
SKELETON = 'asset/objects/narusaka/' + RIG + '.skeleton.json'
CLIPS = (('animal_idle', 3.2), ('animal_walk', .84), ('animal_run', .49))
LEGS = ('frontR', 'frontL', 'backR', 'backL')
# Stride angle, vertical excursion, tail swing, cycle duration (walk / run).
GAITS = {
    'cat': ((.40,.012,.11,.66), (.71,.049,.15,.40)),
    'dog': ((.43,.024,.38,.72), (.74,.074,.32,.44)),
    'fox': ((.46,.016,.15,.69), (.78,.057,.19,.43)),
}


def skeleton():
    bones, bone = rig_builder()
    body = bone('body', 2147483647, 0, 0, .43)
    bone('head', body, 0, -.30, .53)
    bone('tail', body, 0, .34, .45)
    for name in LEGS:
        bone(name, body, -.12 if name.endswith('R') else .12, -.23 if name.startswith('front') else .23, .38)
    return bones


def pose(slot, t, species='animal'):
    if slot == 0:
        return {'head': (.07*sin(2*t), .06*sin(t), .26*sin(t), .009*sin(2*t)),
                'tail': (.09*cos(2*t), .18*sin(3*t), .38*sin(3*t), 0)}
    running = slot == 2
    stride, lift, wag, _ = GAITS[species][slot-1] if species in GAITS else (
        .62 if running else .37, .055 if running else .015, .25, 0)
    # Four-beat walk, diagonal trot, or a bounding gallop with a leading forepaw.
    phases = (0, .48, pi, pi+.48) if running else (0, pi, pi, 0)
    if not running and species == 'cat':
        phases = (0, pi, pi*.65, pi*1.65)
    bounce = lift*(1-cos(t)) if running else -lift*(1+cos(2*t))
    result = {'body': (.08*sin(t) if running else 0, 0, 0, bounce),
              'head': (.07*cos(2*t), 0, .04*sin(t), 0),
              'tail': (.13*sin(t), .08*cos(t), wag*cos(t), 0)}
    for name, phase in zip(LEGS, phases):
        angle = t + phase
        result[name] = (stride*cos(angle), 0, 0, (.104 if running else .066)*max(0, sin(angle)))
    return result


def playback(look):
    species = look['species']
    clips = list(CLIPS)
    if species in GAITS:
        for slot, profile in enumerate(GAITS[species], 1):
            clips[slot] = (species + '_' + ('walk' if slot == 1 else 'run'), profile[3])
    return [(stem, seconds * 100 / look['tempo']) for stem, seconds in clips]


def scale(look):
    top = max(point[2] for points, *_ in geometry.faces for point in points)
    return look['height'] / (100 * top)


def bake_all(root):
    from character_asset import compile_animal
    folder = root / 'objects/narusaka'
    bones = skeleton()
    def save(name, data):
        (folder / (name + '.json')).write_text(json.dumps(data, separators=(',', ':')) + '\n')
    save(RIG + '.skeleton', dict(bones_map=bones, is_flat=True, in_topological_order=True))
    save(RIG + '.skeleton_map', dict(convert=list(range(len(bones)))))
    save(RIG + '.skeleton_mask', dict(skeleton_file_path=SKELETON, enabled=[1]*len(bones)))
    for species in ('animal', *GAITS):
        for slot, (stem, _) in enumerate(playback(dict(species=species, tempo=100))):
            if slot or species == 'animal':
                save(stem + '.animation_clip', bake_clip(lambda t: pose(slot, t, species), bones, SKELETON))
    for recipe in sorted((root / 'animals').glob('*.animal.json')):
        look = json.loads(recipe.read_text(encoding='utf8'))
        for path, text in compile_animal(recipe.stem.split('.')[0], look, root).items():
            (root / path).write_text(text, encoding='utf8')


if __name__ == '__main__':
    bake_all(Path(__file__).resolve().parents[1] / 'asset')
