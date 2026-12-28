import json
from pathlib import Path
import shutil
import sys
from tempfile import TemporaryDirectory
import unittest

GAME=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(GAME/'tools'))
from building_asset import encoded, inputs, merge_lights, publish, run
from building_grid import emit_grid
from buildings import Building
from facade import glazing, panes
from geometry import faces, shapes


def course(x,y,material='W',width=30,depth=46):
    rows=['.'*width]*depth
    rows[y]='.'*x+material+'.'*(width-x-len(material))
    return rows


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

    def test_grid_geometry(self):
        wall=course(2,8,'CC')
        wall[9]=wall[8]
        plan=Building(7.5,11.5,1,blocks={'0:-1':course(3,8,'S'),'0:0':wall,'0:1':wall,
                                          '0:2':course(2,8,'G'),'0:12':course(2,8,'T')})
        for items in (faces,shapes,panes): self.addCleanup(items.clear)
        emit_grid(plan,lambda *xyz:xyz,glazing)
        self.assertEqual(len(shapes),3)
        self.assertEqual(len(panes),1)
        self.assertEqual(shapes[0]['local_transform']['position'],dict(x=-3,y=2.25,z=.25))
        for shape,half in zip(shapes,(.25,.125,.125)):
            self.assertEqual(shape['geometry']['$context']['half_extents'],dict(x=half,y=half,z=half))
        self.assertEqual(shapes[2]['local_transform']['position']['z'],3.375)

    def test_stair_footprint(self):
        for side,x in [(-1,2),(1,27)]:
            for layer in (-1,0):
                for y in (1,6,38):
                    plan=Building(7.5,11.5,2,stair_side=side,blocks={f'0:{layer}':course(x,y)})
                    self.assertEqual(plan.grid[0][0][1],(y+.5)*.25)
                for y in (7,37):
                    with self.assertRaises(ValueError):
                        Building(7.5,11.5,2,stair_side=side,blocks={f'0:{layer}':course(x,y)})

    def test_grid_validation(self):
        doc=self.open('SouthBlock0')
        self.assertIsNone(doc['spec']['blocks'])
        self.assertIn('G',{p['value'] for p in doc['gridPalette']})
        for layers in ([],{'0:0':['W']},{'0:0':course(2,8,'?')},{'2:0':course(2,8)},
                       {'0:12':course(2,8)},{'0:0':course(14,0)},{'1:1':course(27,12)},
                       {'0:-1':course(28,8)},{'00:1':course(1,8)}):
            with self.subTest(keys=list(layers)),self.assertRaises(ValueError):
                self.save(doc,'Invalid',blocks=layers)
        mosaic=['GC'*15 if y%2 else 'CG'*15 for y in range(46)]
        with self.assertRaisesRegex(ValueError,'过于复杂'):
            self.save(doc,'Mosaic',blocks={'1:12':mosaic,'1:-1':[row[:18]+'.'*12 for row in mosaic]})
        self.save(doc,'Blank',blocks={})
        blank=self.open('preset:Blank')
        self.assertEqual(blank['spec']['blocks'],{})
        self.assertNotEqual(blank['faces'],doc['faces'])

    def test_grid_publish(self):
        for source,x,w,d in [('SouthBlock0',2,30,46),('MarketShop0',14,24,44)]:
            blocks={'0:0':course(x,8,'G',w,d),'0:-1':course(x,9,'C',w,d)}
            self.assertTrue(self.save(self.open(source),blocks=blocks)['reload'])
            self.assertEqual(self.open(source)['spec']['blocks'],blocks)
            for relative in ('rooms/catalog.json',*(f'objects/narusaka/{source}{suffix}' for suffix in
                    ('Glass.obj','Base.obj','Base.object.json','Shell1.obj','Shell1Glass.obj','Shell1.object.json'))):
                self.assertEqual((self.runtime/relative).read_bytes(),(self.root/'asset'/relative).read_bytes())
            rooms=[r for r in json.loads((self.runtime/'rooms/catalog.json').read_bytes())['rooms']
                   if r['source']==source and r['floor']==1]
            self.assertEqual(len(rooms),1 if w==30 else 4)
            for room in rooms:
                local_x=w-1-x if w==30 else x
                self.assertEqual(room['courses'][(d+8)*w+local_x],'G')
                self.assertEqual(room['courses'][9*w+local_x],'C')
                self.assertEqual(room['courses'].count('.'),13*w*d-2)

    def test_catalog(self):
        targets=dict(self.open('')['targets'])
        for source in targets:
            with self.subTest(source=source):
                doc=self.open(source)
                self.assertTrue(any(len(f)>=14 and f[4]>.9 for f in doc['faces']))
                self.assertEqual(doc['floors'],doc['spec'].get('floors',0 if doc['group'] in ('stalls','quay') else 1))
        doc=self.open('preset:cottage')
        for key,value in [('floors',0),('floors',6),('floors',True),('panes',2.5),('width',9),('storey',3.5),
                          ('width',7.75),('storey',3.2),('depth',11.6),('depth',10),('roof','bogus'),('sign','本屋')]:
            with self.assertRaises(ValueError): self.save(doc,**{key:value})
        for name in ('COTTAGE','../house','1house','a'*49):
            with self.assertRaises(ValueError): self.save(doc,name)
        with self.assertRaises(ValueError): self.save(self.open('MarketStall0'),striped=1)

    def test_preview_edits(self):
        for name,changes in [('NorthBlock0',dict(wall='wood',panes=5,roofStyle='flat',depth=12.25)),
                             ('MarketShop0',dict(floors=5,storey=3.0,trim='blackCloth')),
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
        saved=self.save(lot,'NarrowHouse',width=8,depth=11,floors=5,storey=3.0,panes=5,roofStyle='pitched')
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
            self.assertEqual((lot['floors'],lot['storey']),(5,3.0))
            for suffix in ('','_night'):
                objs=json.loads((base/f'level/narusaka{suffix}.level.json').read_bytes())['objects']
                self.assertIn('Roomnorth1_9',{o['name'] for o in objs})
        self.save(self.open('preset:NarrowHouse'),floors=1)
        self.assertFalse(any(o['name']=='Roomnorth1_2' for o in json.loads(target.read_bytes())['objects']))

    def test_market(self):
        self.save(self.open('MarketShop0'),floors=5,panes=5,storey=3.0)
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
