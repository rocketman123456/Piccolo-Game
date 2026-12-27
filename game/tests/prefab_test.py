import json
from pathlib import Path
import sys
import unittest

GAME = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(GAME/'tools'))
from buildings import Building, emit_building
from district import tree_spaces
from environment_models import street_tree
from facade import glazing, panes
from geometry import faces, shapes
from market_square import shop, shop_plan
from level_bake import merge_level
from prefabs import expand, instantiate


class PrefabTest(unittest.TestCase):
    def test_tree_between_houses(self):
        spec=dict(json.loads((GAME/'data/prefabs.json').read_text())['environment']['StreetTree'],
                  radius=1.7,wind=.45,height=5)
        for distance,width in ((9,8),(10,6)):
            lots=[('house',0,Building(8,12,1)),('house',distance,Building(width,12,2))]
            x,clearance=tree_spaces(lots)[0]
            try:
                street_tree(spec,x,5.7,1.25,clearance=clearance)
                self.assertTrue(faces)
                for points,_,_,uv,_ in faces:
                    for (px,_,_),(_,_,wind) in zip(points,uv):
                        self.assertGreater(px-abs(wind),4.25)
                        self.assertLess(px+abs(wind),distance-width/2-.25)
            finally:
                faces.clear()

    def test_stair_clearance(self):
        for floors in (0,6,1.5,True):
            with self.assertRaises(ValueError):
                Building(8,12,floors)
        for depth,storey in ((10.7,3.2),(8,3.2),(10,2.5),(10,4)):
            with self.assertRaises(ValueError):
                Building(6,depth,2,storey)
        for side in (-1,1):
            plan=Building(6,10,5,storey=3.4,stair_side=side)
            for (u,start,low),(_,end,high) in plan.stair_routes():
                # The front wall and rail must leave room to brake, turn and walk past the open door.
                self.assertGreaterEqual(start-.18,1.3)
                self.assertGreaterEqual(plan.depth-end-.18,1.3)
                self.assertLessEqual((high-low)/(end-start),.65)
                self.assertGreaterEqual(plan.depth-end-1.1-.18,.7)  # Furniture behind the landing.
                deck=[(a,b,c,d) for a,b,c,d,z,w in plan.surfaces() if z==w==high]
                def covered(x,y):
                    return any(a<=x<=c and b<=y<=d for a,b,c,d in deck)
                self.assertTrue(covered(u,start-.4) and covered(u,end+.4))
                self.assertTrue(covered(u-side*1.5,(start+end)/2))
                self.assertFalse(covered(u,(start+end)/2))

    def test_oriented_stairs(self):
        plan=Building(6,10,2,stair_side=-1)
        for c,s,mirror in ((1,0,1),(1,0,-1),(-1,0,1),(0,1,1),(0,-1,1)):
            ramp,=[p for p in plan.navigation(20,10,c,s,mirror) if p[4]!=p[5]]
            x,y=20+c*plan.stair_x-s*mirror*plan.stair_start,10+s*plan.stair_x+c*mirror*plan.stair_start
            axis=int(not s)
            self.assertEqual(ramp[6:],['x'] if s else [])
            self.assertAlmostEqual((x,y)[axis],ramp[axis if ramp[4]==0 else axis+2])
            self.assertAlmostEqual((y,x)[axis],(ramp[1-axis]+ramp[3-axis])/2)

    def test_stair_surfaces(self):
        for side in (-1,1):
            plan=Building(6,10,2,storey=3.4,stair_side=side)
            try:
                emit_building(plan,0,0,side,0,'cream','tile',glazing)
                self.assert_no_duplicate_surfaces()
                treads=[]
                for points,normal,*_ in faces:
                    xs,ys,zs=zip(*points)
                    if not min(xs)<plan.stair_x<max(xs) or normal[2]<=0:
                        continue
                    if max(zs)<=0 or min(zs)>=plan.storey:
                        continue
                    if min(abs(y) for y in ys)<plan.stair_start-1e-6 or max(abs(y) for y in ys)>plan.stair_end+1e-6:
                        continue
                    self.assertEqual(min(zs),max(zs),'A ramp cuts through the treads')
                    treads.append((min(map(abs,ys)),max(map(abs,ys)),zs[0]))
                last=plan.stair_start
                for start,end,z in sorted(treads):
                    self.assertAlmostEqual(start,last)
                    self.assertAlmostEqual(z,plan.storey*((start+end)/2-plan.stair_start)/(plan.stair_end-plan.stair_start))
                    last=end
                self.assertAlmostEqual(last,plan.stair_end)
            finally:
                faces.clear(); shapes.clear(); panes.clear()

    def assert_no_duplicate_surfaces(self):
        # Only compare axis-aligned rectangles with the same outward normal.
        # Opposed end caps and contacts along a shared edge are legitimate.
        planes={}
        for points,normal,*_ in faces:
            if len(points)!=4 or sum(n!=0 for n in normal)!=1:
                continue
            axis=next(i for i,n in enumerate(normal) if n)
            axes=[set(v) for i,v in enumerate(zip(*points)) if i!=axis]
            if any(len(coords)!=2 for coords in axes):
                continue
            span=[sorted(coords) for coords in axes]
            plane=tuple(normal),round(points[0][axis],6)
            others=planes.setdefault(plane,[])
            for other in others:
                if all(min(b,d)-max(a,c)>1e-6 for (a,b),(c,d) in zip(span,other)):
                    self.fail(f'Overlapping surfaces on {plane}: {span}, {other}')
            others.append(span)

    def test_market_lot_clearance(self):
        spec=json.loads((GAME/'data/prefabs.json').read_text())['shops'][0]
        plan=shop_plan(spec)
        try:
            shop(0,False,glazing,plan,spec)
            self.assert_no_duplicate_surfaces()
            for points,*_ in faces:
                xs,ys,_=zip(*points)
                self.assertLessEqual(max(map(abs,xs)),plan.width/2+1e-6)
                if min(ys)<-1e-6:
                    self.assertLessEqual(max(ys),1e-6,'Exterior trim extends into the shop')
        finally:
            faces.clear(); shapes.clear(); panes.clear()

    def test_rebake(self):
        player=dict(name='Ritsu',position=[1,2,0])
        extra=dict(name='DeskLamp',definition='Lamp.object.json')
        trigger=dict(target='DeskLamp',prompt='Lamp')
        inspect=dict(target='Ritsu',prompt='Inspect')
        old=dict(objects=[player,extra,dict(name='NorthBlock0')],triggers=[trigger,inspect])
        generated=dict(character_name='Ritsu',objects=[dict(name='Ritsu'),dict(name='Shop')],
                       triggers=[dict(target='Shop'),dict(prompt='Bridge')])
        first=merge_level(old,generated)
        self.assertEqual(merge_level(first,generated),first)
        second=merge_level(first,dict(character_name='Ritsu',objects=[dict(name='Ritsu')],triggers=[]))
        self.assertEqual(second['objects'],[player,extra])
        self.assertEqual(second['triggers'],[trigger,inspect])

    def test_district(self):
        catalog = json.loads((GAME/'data/prefabs.json').read_text())
        layout = expand(json.loads((GAME/'data/street.json').read_text()),catalog)
        kind,x,plan,wall,roof,sign=layout['north'][1]
        self.assertEqual((kind,x,wall,roof,sign),('house',5,'cream','tile','鳴坂商店'))
        self.assertGreater(plan.width*plan.depth,7*6)
        plans=[row[2] for side in ('north','south') for row in layout[side] if row[0]=='house']
        self.assertEqual({p.floors for p in plans},set(range(1,6)))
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
