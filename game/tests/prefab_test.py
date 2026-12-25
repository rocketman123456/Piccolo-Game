import json
from pathlib import Path
import sys
import unittest

GAME = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(GAME/'tools'))
from prefabs import expand, instantiate


class PrefabTest(unittest.TestCase):
    def test_district(self):
        catalog = json.loads((GAME/'data/prefabs.json').read_text())
        layout = expand(json.loads((GAME/'data/street.json').read_text()),catalog)
        self.assertEqual(layout['north'][1],['house',5,5.15,'cream','tile','鳴坂商店'])
        base = 'asset/objects/narusaka/'
        result = dict(objects=[],triggers=[])
        instantiate(result,layout['instances'],catalog,base)
        for level in ('narusaka','narusaka_night'):
            scene = json.loads((GAME/'asset/level'/(level+'.level.json')).read_text())
            existing = {o['name']:o for o in scene['objects']}
            for obj in result['objects']:
                self.assertEqual(obj,existing[obj['name']])
            self.assertIn(result['triggers'][0],scene['triggers'])
        instance={'prefab':'street_piano','at':[5,2,1],'yaw':90}
        instantiate(result,{'other':instance},catalog,base)
        self.assertEqual(result['triggers'][0]['center'],dict(x=5,y=2,z=1))
        self.assertEqual(result['triggers'][0]['target'],'other')
        self.assertEqual([o['name'] for o in result['objects']],['other','other.light'])
        point=result['objects'][1]['instanced_components'][0]['$context']['transform']['position']
        self.assertAlmostEqual(point['x'],5-.61363448,places=5)
        model=json.loads((GAME/result['objects'][0]['definition']).read_text())
        self.assertIn('RigidBodyComponent',[c['$typeName'] for c in model['components']])
        with self.assertRaises(ValueError):
            instantiate(dict(objects=[],triggers=[]),{k:dict(instance,triggerId='same') for k in ('a','b')},catalog,base)


if __name__=='__main__':
    unittest.main()
