import json
from pathlib import Path
import shutil
import sys
from tempfile import TemporaryDirectory
import unittest

GAME=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(GAME/'tools'))
from building_asset import encoded, inputs, merge_lights, publish, run


class BuildingAssets(unittest.TestCase):
    def setUp(self):
        folder=TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root=Path(folder.name)
        self.runtime=self.root/'runtime'
        for directory in ('tools','data','asset/level'):
            shutil.copytree(GAME/directory,self.root/directory)
        shutil.copytree(GAME/'asset/level',self.runtime/'level')

    def open(self,source):
        return run(dict(action='open',source=source),self.root)

    def save(self,doc,name='',**values):
        return run(dict(action='save',name=name,source=doc['source'],version=doc['version'],
                        spec={**doc['spec'],**values},runtime=str(self.runtime)),self.root)

    def test_catalog(self):
        targets=dict(self.open('')['targets'])
        for source in targets:
            with self.subTest(source=source):
                doc=self.open(source)
                self.assertTrue(any(len(f)>=14 and f[4]>.9 for f in doc['faces']))
                self.assertEqual(doc['floors'],doc['spec'].get('floors',0 if doc['group'] in ('stalls','quay') else 1))
        doc=self.open('preset:cottage')
        for key,value in [('floors',0),('floors',6),('floors',True),('panes',2.5),('width',9),('width',7),
                          ('depth',11),('width',7.2),('storey',3.5),('roof','bogus'),('sign','本屋')]:
            with self.assertRaises(ValueError): self.save(doc,**{key:value})
        for name in ('COTTAGE','../house','1house','a'*49):
            with self.assertRaises(ValueError): self.save(doc,name)
        with self.assertRaises(ValueError): self.save(self.open('MarketStall0'),striped=1)

    def test_preview_edits(self):
        for name,changes in [('NorthBlock0',dict(wall='wood',panes=5,roofStyle='flat',depth=10)),
                             ('MarketShop0',dict(floors=5,storey=3.4,trim='blackCloth')),
                             ('MarketStall0',dict(striped=False,post='steel')),
                             ('Quay1',dict(striped=False,trim='blackCloth')),
                             ('KitayamaRuin',dict(wall='mint',roof='slate'))]:
            doc=self.open(name)
            for key,value in changes.items():
                with self.subTest(source=name,key=key):
                    spec=dict(doc['spec'],**{key:value})
                    result=run(dict(action='preview',source=name,version=doc['version'],spec=spec),self.root)
                    self.assertNotEqual(result['faces'],doc['faces'])
            self.assertEqual(self.open(name)['spec'],doc['spec'])

    def test_environment(self):
        def job(action,source='',**kwargs):
            return run(dict(action=action,source=source,environment=True,runtime=str(self.runtime),**kwargs),self.root)
        building=self.open('NorthBlock0')
        original=(self.runtime/'level/market.level.json').read_bytes()
        for source,_ in job('open')['targets']:
            with self.subTest(source=source):
                doc=job('open',source)
                field=doc['fields'][0]
                value=field['hi'] if 'hi' in field else next(o['value'] for o in field['options']
                                                          if o['value']!=doc['spec'][field['key']])
                spec={**doc['spec'],field['key']:value}
                edited=job('preview',source,spec=spec,version=doc['version'])
                self.assertNotEqual(edited['faces'],doc['faces'])
                job('save',source,spec=spec,version=doc['version'])
                self.assertEqual(job('open',source)['faces'],edited['faces'])
                models=['NorthBlock0','SouthBlock7'] if source=='StreetTree' else [source]
                for model in models:
                    path=Path('objects/narusaka')/(model+'.obj')
                    self.assertEqual((self.root/'asset'/path).read_bytes(),(self.runtime/path).read_bytes())
        self.assertEqual((self.runtime/'level/market.level.json').read_bytes(),original)
        with self.assertRaises(ValueError): self.save(building,wall='mint')
        doc=job('open','KitayamaCedar0')
        for invalid in [dict(layers=3.5),dict(height=-1),dict(trunk='invalid')]:
            with self.assertRaises(ValueError):
                job('save',doc['source'],spec={**doc['spec'],**invalid},version=doc['version'])

    def test_lot_and_copy(self):
        rel='level/narusaka_night.level.json'
        target=self.runtime/rel
        level=json.loads(target.read_bytes())
        level['objects'][0]['note']='local override'
        level['objects'].append(dict(name='Custom'))
        level['triggers'].append(dict(target='Custom',prompt='Inspect'))
        target.write_bytes(encoded(level))
        lot=self.open('NorthBlock1')
        saved=self.save(lot,'NarrowHouse',width=6,depth=10,floors=5,storey=3.4,panes=5,roofStyle='pitched')
        self.assertFalse(saved['reload'])
        self.assertEqual(json.loads(target.read_bytes()),level)
        with self.assertRaisesRegex(ValueError,'已变更'): self.save(lot,floors=2)
        lot=self.open('NorthBlock1')
        recipe=lot['presets']['NarrowHouse']
        self.assertTrue(self.save(lot,prefab='NarrowHouse',**recipe)['reload'])
        neighbor='objects/narusaka/NorthBlock0.obj'
        self.assertEqual((self.runtime/neighbor).read_bytes(),(self.root/'asset'/neighbor).read_bytes())
        self.assertNotEqual((self.runtime/neighbor).read_bytes(),(GAME/'asset'/neighbor).read_bytes())
        self.assertEqual(self.open('NorthBlock1')['spec'],dict(recipe,prefab='NarrowHouse'))
        self.assertEqual(self.open('NorthBlock2')['spec']['sign'],'牛乳')
        changed=json.loads(target.read_bytes())
        self.assertIn(level['objects'][0],changed['objects'])
        self.assertIn(level['objects'][-1],changed['objects'])
        self.assertEqual(changed['triggers'],level['triggers'])
        self.assertNotIn(level['objects'][-1],json.loads((self.root/'asset'/rel).read_bytes())['objects'])
        for base in (self.root/'asset',self.runtime):
            buildings=json.loads((base/'maps/narusaka.minimap.json').read_bytes())['buildings']
            lot,=[b for b in buildings if b['front']==[5,4.25]]
            self.assertEqual((lot['floors'],lot['storey']),(5,3.4))
            for suffix in ('','_night'):
                objs=json.loads((base/f'level/narusaka{suffix}.level.json').read_bytes())['objects']
                self.assertIn('Roomnorth1_9',{o['name'] for o in objs})
        self.save(self.open('preset:NarrowHouse'),floors=1)
        self.assertFalse(any(o['name']=='Roomnorth1_2' for o in json.loads(target.read_bytes())['objects']))

    def test_market(self):
        self.save(self.open('MarketShop0'),floors=5,panes=5,storey=3.4)
        for suffix in ('','_night'):
            level=json.loads((self.runtime/f'level/market{suffix}.level.json').read_bytes())
            shops=[o['name'] for o in level['objects'] if o['definition'].endswith('/MarketShop0.object.json')]
            self.assertEqual(len(shops),4)
            for shop in shops:
                self.assertIn(shop+'Lamp4',level['generated_instances'])
        self.save(self.open('MarketStall0'),striped=False,post='steel')
        self.assertFalse((self.runtime/'objects/narusaka/MarketGoods0.obj').exists())
        for source,model in [('MarketStall0','MarketStall0'),('Quay1','SouthMarket'),('shrine','NorthShrine'),
                             ('tower','SouthMarket'),('KitayamaRuin','KitayamaRuin'),('KitayamaHall','KitayamaHall')]:
            if source!='MarketStall0':
                self.save(self.open(source),**({'trim':'blackCloth'} if source=='Quay1' else {'roof':'slate'}))
            rel='objects/narusaka/'+model+'.obj'
            self.assertEqual((self.runtime/rel).read_bytes(),(self.root/'asset'/rel).read_bytes())

    def test_conflict(self):
        manual=dict(name='Roomnorth10',color='custom')
        before=dict(objects=[manual],generated_instances=['Roomnorth10','Roomnorth1'])
        baked=dict(objects=[dict(name='Roomnorth10'),dict(name='Roomnorth1_2')])
        self.assertIn(manual,merge_lights(before,baked,['Roomnorth1'])['objects'])
        with self.assertRaisesRegex(ValueError,'重名'):
            merge_lights(dict(objects=baked['objects'],generated_instances=['Ritsu']),baked,['Roomnorth1'])
        target=self.runtime/'level/market.level.json'
        old=target.read_bytes()
        prefabs=inputs(self.root)[0]
        prior=prefabs.read_bytes()
        version=self.open('')['version']
        target.write_bytes(old+b'\n')
        with self.assertRaisesRegex(ValueError,'其他工具'):
            publish({prefabs:b'{}',target:old},self.root,version,{target:old})
        self.assertEqual(prefabs.read_bytes(),prior)
        self.assertEqual(target.read_bytes(),old+b'\n')


if __name__=='__main__':
    unittest.main()
