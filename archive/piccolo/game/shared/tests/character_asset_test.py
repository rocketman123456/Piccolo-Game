import json
from pathlib import Path
from shutil import copytree, copyfile
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

GAME = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(GAME/'tools'))
import character_asset as studio
from motions import library
from people import BONES

ASSETS = GAME/'asset'
FOLDER = Path('objects/narusaka')


class CharacterAssetTest(unittest.TestCase):
    def test_animals(self):
        for name in ('Cat', 'Dog', 'Rabbit', 'Fox', 'Pig', 'Sheep'):
            look = json.loads((ASSETS/'animals'/(name+'.animal.json')).read_text())
            self.assertEqual(look['species'], name.lower())
            for path, text in studio.compile_animal(name, look, ASSETS).items():
                self.assertEqual(text, (ASSETS/path).read_text(), name)
            preview = studio.preview(look, animal=True)
            z = [z for face in preview['faces'] for z in face[7::3]]
            self.assertAlmostEqual(min(z), 0, places=5)
            self.assertAlmostEqual(max(z)*preview['scale'], look['height']/100, places=5)
            self.assertTrue({0, 1, 3, 4, 5, 6} <= {face[1] for face in preview['faces']} <= set(range(7)))
            self.assertEqual(len(preview['clips']), 3)
            for motion in preview['clips']:
                channels = motion['clip']['node_channels']
                self.assertEqual(len(channels), 7)
                self.assertTrue(any(c['rotation_keys'][0] != c['rotation_keys'][3] for c in channels))
                for channel in channels:
                    for key in ('rotation_keys', 'position_keys'):
                        self.assertEqual(channel[key][0], channel[key][-1])
        with self.assertRaisesRegex(ValueError, 'already exists'):
            studio.compile_animal('Nao', look, ASSETS)

    def test_cast_and_options(self):
        for path in sorted((ASSETS/'people').glob('*.person.json')):
            name = path.name.split('.')[0]
            recipe = json.loads(path.read_text())
            generated = studio.compile_look(name, recipe, ASSETS)
            mesh = FOLDER/(name+'.mesh_bind.json')
            self.assertEqual(generated[mesh].encode(), (ASSETS/mesh).read_bytes(), name)
            obj = FOLDER/(name+'.object.json')
            self.assertEqual(json.loads(generated[obj]), json.loads((ASSETS/obj).read_text()), name)

        original = dict(studio.read_look(ASSETS/'people/Ritsu.person.json'), outfit='uniform', coat='greenCloth',
                        bottom='auto', extras=[])
        with self.assertRaisesRegex(ValueError, 'height'):
            studio.validate({k: v for k, v in original.items() if k != 'height'})
        base = studio.preview(original, False)['faces']
        for key, choices in studio.catalog['options'].items():
            if key in ('gait', 'action'):
                continue
            if key == 'bottom':
                # Automatic trousers follow the top, while a manual selection must survive a top change.
                track = dict(original, outfit='track')
                self.assertNotEqual(studio.preview(track, False)['faces'],
                                    studio.preview(dict(track, bottom='trousers'), False)['faces'])
            for value in choices:
                if key == 'extras':
                    value = [value]
                if value == original[key] or (key == 'bottom' and value == 'trousers'):
                    continue
                with self.subTest(key=key, value=value):
                    faces = studio.preview({**original, key: value}, False)['faces']
                    self.assertTrue(faces != base, f'{key}={value} has no visual effect')
                    self.assertTrue(all(0 <= f[1] < 13 and 14 <= len(f) <= 53 for f in faces))
        for outfit in studio.catalog['sets']:
            faces = studio.preview({**original, **outfit['look']}, False)['faces']
            self.assertTrue(faces != base, outfit['name'])
        for key, (low, high, _) in studio.catalog['ranges'].items():
            if key not in ('tempo', 'height'):
                for limit in (low, high):
                    self.assertTrue(studio.preview({**original, key: limit}, False)['faces'] != base, key)
            for bad in (low - 1, high + 1, True, 100.5, '100'):
                with self.assertRaises(ValueError):
                    studio.validate({**original, key: bad})
        for changes in (dict(gender='x'), dict(action='unknown'), dict(extras=['cap','straw']),
                        dict(extras=['watch','watch']), dict(unknown=1)):
            with self.assertRaises(ValueError):
                studio.validate({**original, **changes})

    def test_eye_relief(self):
        # Cast a ray from the front through the actual eye vertices, not a nominal face depth.
        def skin_depth(x, z, triangles):
            for a, b, c in triangles:
                dx, dz = x-a[0], z-a[2]
                bx, bz = b[0]-a[0], b[2]-a[2]
                cx, cz = c[0]-a[0], c[2]-a[2]
                area = bx*cz - bz*cx
                if area <= 0:
                    continue
                u, v = (dx*cz-dz*cx)/area, (bx*dz-bz*dx)/area
                if min(u, v, 1-u-v) >= -1e-6:
                    return a[1] + u*(b[1]-a[1]) + v*(c[1]-a[1])
            self.fail('Eye extends beyond the cheek')

        base = dict(studio.read_look(ASSETS/'people/Nao.person.json'), extras=[], eyeColor='pine',
                    skinTone='skin', cut='pony', hair='auburn', accent='gold')
        for shape in studio.catalog['options']['face']:
            for width, size, spacing in [(85,130,120), (115,75,80), (100,100,100)]:
                with self.subTest(shape=shape, width=width):
                    look = dict(base, face=shape, faceWidth=width, eyeSize=size, eyeSpacing=spacing)
                    result = studio.preview(look)
                    palette = result['colors']
                    eyes, skin = [], []
                    for color, joint, nx, ny, nz, *coords in result['faces']:
                        if BONES[joint]['name'] != 'head':
                            continue
                        points = [coords[i:i+3] for i in range(0, len(coords), 3)]
                        if color == palette['skin']:
                            skin.extend((points[0], b, c) for b, c in zip(points[1:], points[2:]))
                        elif color in (palette['white'], palette['pine'], palette['ink']):
                            self.assertLess(ny, 0, 'Eye faces away from the viewer')
                            eyes.extend(points)
                    self.assertEqual({x > 0 for x, _, _ in eyes}, {True, False})
                    for x, y, z in eyes:
                        lift = skin_depth(x, z, skin) - y
                        self.assertGreater(lift, 0, 'Eye buried in cheek')
                        self.assertLess(lift, .003, 'Eye floating off cheek')

    def test_motion_and_player_publish(self):
        base = dict(studio.read_look(ASSETS/'people/Ritsu.person.json'), gait='student', action='default',
                    height=180, tempo=100)
        walks, runs, gestures = set(), set(), set()
        baked = library(studio.catalog)
        for stem in ('farm_hoe', 'farm_axe', 'farm_pick', 'farm_sow', 'farm_water', 'farm_harvest'):
            clip = json.loads((ASSETS/FOLDER/(stem+'.animation_clip.json')).read_text())
            self.assertEqual(clip, baked[stem])
            channels = clip['clip_data']['node_channels']
            self.assertEqual([c['name'] for c in channels], [b['name'] for b in BONES])
            for channel in channels:
                for track in ('rotation_keys', 'position_keys'):
                    self.assertEqual(channel[track][0], channel[track][-1], (stem, channel['name']))
            arm = next(c for c in channels if c['name'] == 'RArm')['rotation_keys']
            self.assertNotEqual(arm[0], arm[len(arm)//2])
        for group in studio.catalog['options']['gait']:
            clips = studio.playback(dict(base, gait=group))
            self.assertEqual(len(clips), 3)
            walks.add(json.dumps(baked[clips[1][0]]['clip_data']))
            runs.add(json.dumps(baked[clips[2][0]]['clip_data']))
            self.assertNotEqual(clips[1][0], clips[2][0])
            for stem, duration in clips:
                clip = baked[stem]
                self.assertGreater(duration, 0)
                self.assertEqual([c['name'] for c in clip['clip_data']['node_channels']],
                                 [b['name'] for b in BONES])
                self.assertEqual(clip, json.loads((ASSETS/FOLDER/(stem+'.animation_clip.json')).read_text()))
        self.assertEqual(len(runs), len(studio.catalog['options']['gait']))
        self.assertEqual(len(walks), len(studio.catalog['options']['gait']))
        for action in studio.catalog['options']['action']:
            stem, _ = studio.playback(dict(base, action=action))[0]
            gesture = baked[stem]
            self.assertEqual(gesture, json.loads((ASSETS/FOLDER/(stem+'.animation_clip.json')).read_text()))
            idle = gesture['clip_data']
            self.assertTrue(any(c['rotation_keys'][0] != frame for c in idle['node_channels']
                                for frame in c['rotation_keys'][1:]))
            gestures.add(json.dumps(idle))
        self.assertEqual(len(gestures), len(studio.catalog['options']['action']))

        with TemporaryDirectory() as tmp:
            root, runtime = Path(tmp)/'src', Path(tmp)/'bin'
            (root/FOLDER).mkdir(parents=True)
            copytree(ASSETS/'people', root/'people')
            obj = FOLDER/'Ritsu.object.json'
            copyfile(ASSETS/obj, root/obj)
            def contexts(path):
                return {p['$typeName']: p['$context'] for p in json.loads(path.read_text())['components']}
            authored = contexts(root/obj)
            look = dict(base, height=152, build=113, gender='female', cut='twins', face='heart',
                        gait='sneak', action='wave', tempo=125, extras=['earrings','cap'],
                        **studio.catalog['sets'][2]['look'])
            preview = studio.preview(look)
            studio.publish('Ritsu', look, 'Ritsu', root, runtime)
            player = contexts(runtime/obj)
            for part in ('MotorComponent','CameraComponent','LuaComponent'):
                self.assertEqual(player[part], authored[part])
            sound = player['AudioSourceComponent']
            self.assertFalse(sound['follow'])
            self.assertEqual(sound['volume'], authored['AudioSourceComponent']['volume'])
            self.assertNotEqual(sound['pitch'], authored['AudioSourceComponent']['pitch'])
            scale = player['MeshComponent']['mesh_res']['sub_meshes'][0]['transform']['scale']
            self.assertEqual(scale, dict.fromkeys('xyz', 152 / 180))
            self.assertEqual(scale['z'], preview['scale'])
            blend = player['AnimationComponent']['animation_res']['blend_state']
            for index, path in enumerate(blend['blend_clip_file_path']):
                relative = Path(path).relative_to('asset')
                self.assertEqual(json.loads((ASSETS/relative).read_text())['clip_data'], preview['clips'][index]['clip'])
                self.assertAlmostEqual(blend['blend_clip_file_length'][index],
                                       studio.playback(dict(look, tempo=100))[index][1] / 1.25)
            # A player edit must not become the new defaults for later NPCs.
            studio.publish('Friend', base, 'Ritsu', root, runtime)
            npc = contexts(runtime/FOLDER/'Friend.object.json')
            self.assertNotIn('CameraComponent', npc)
            npc_blend = npc['AnimationComponent']['animation_res']['blend_state']
            self.assertEqual(npc_blend['blend_clip_file_path'],
                             [studio.url + key + '.animation_clip.json' for key in ('idle', 'walk', 'run')])
            self.assertEqual(npc['MeshComponent']['mesh_res']['sub_meshes'][0]['transform']['scale']['z'], 1)
            # A collision in the runtime directory cannot leave partial assets in the project.
            conflict = runtime/FOLDER/'Reject.object.json'
            conflict.write_text('reserved')
            with self.assertRaises(ValueError):
                studio.publish('Reject', look, 'Ritsu', root, runtime)
            self.assertFalse((root/'people/Reject.person.json').exists())
            self.assertFalse((root/FOLDER/'Reject.mesh_bind.json').exists())
            self.assertEqual(conflict.read_text(), 'reserved')

    def test_editor_round_trip(self):
        with TemporaryDirectory() as tmp:
            home = Path(tmp)
            source = home/'asset'
            runtime = home/'published asset'
            copytree(GAME/'tools',home/'tools')
            copytree(GAME/'data',home/'data')
            copytree(GAME/'asset/people',source/'people')
            folder = Path('objects/narusaka')
            (source/folder).mkdir(parents=True)
            copyfile(GAME/'asset'/folder/'Ritsu.object.json',source/folder/'Ritsu.object.json')
            for path in (ASSETS/folder).glob('*.animation_clip.json'):
                copyfile(path, source/folder/path.name)
            copyfile(ASSETS/folder/'Ritsu.skeleton.json', source/folder/'Ritsu.skeleton.json')
            def job(action,name,look,original='Nao'):
                task = dict(action=action,name=name,source=original,look=look,runtime=str(runtime))
                (home/'request.json').write_text(json.dumps(task))
                subprocess.run([sys.executable,'-B',home/'tools/character_asset.py',home],check=True)
                return json.loads((home/'result.json').read_text())

            nao = json.loads((source/'people/Nao.person.json').read_text())
            new = dict(nao,extras=['glasses','satchel'],cut='bob',gait='brisk',action='default')
            self.assertNotEqual(job('preview','Nao',nao)['faces'],job('preview','Aya',new)['faces'])
            self.assertTrue(job('save','Aya',new)['saved'])
            file = Path('people/Aya.person.json')
            self.assertEqual(json.loads((source/file).read_text()),new)
            mesh = folder/'Aya.mesh_bind.json'
            obj = folder/'Aya.object.json'
            for path in (file,mesh,obj):
                self.assertEqual((source/path).read_bytes(),(runtime/path).read_bytes())
            parts = {part['$typeName']:part['$context'] for part in json.loads((source/obj).read_text())['components']}
            self.assertNotIn('MotorComponent',parts)
            self.assertTrue(parts['MeshComponent']['mesh_res']['sub_meshes'][0]['obj_file_ref'].endswith(str(mesh.as_posix())))
            self.assertTrue(parts['AnimationComponent']['animation_res']['blend_state']['blend_clip_file_path'][1].endswith('brisk_walk.animation_clip.json'))
            before = (source/mesh).read_bytes()
            for name in ('Aya','../Gen','Ritsu','Piano/door'):
                self.assertIn('error',job('save',name,nao))
            self.assertEqual((source/mesh).read_bytes(),before)
            self.assertTrue(job('save','Aya',nao,'Aya')['saved'])
            self.assertEqual((source/mesh).read_bytes(),(GAME/'asset'/folder/'Nao.mesh_bind.json').read_bytes())
            self.assertEqual(json.loads((source/'people/Nao.person.json').read_text()),nao)


if __name__=='__main__':
    unittest.main()
