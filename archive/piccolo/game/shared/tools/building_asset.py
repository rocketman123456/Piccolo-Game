"""Building Studio jobs. Preview and bake use the same structure emitters."""
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
from tempfile import NamedTemporaryFile, TemporaryDirectory

import geometry
from palette import colors, VARIANTS
from prefabs import DEFAULTS
from market_square import SHOP_SIGNS
from building_grid import PALETTE
import environment_models as environment

PROJECT = Path(__file__).resolve().parents[1]
GOODS = ('果蔬','鲜鱼','面包','汽水','刨冰','牛奶')
QUAY = (37,42,47,52,57,71,76)
LABELS = dict(floors='楼层', width='面宽', depth='进深', storey='层高', panes='窗格', roofStyle='屋顶',
              wall='外墙', roof='屋面', trim='棚布', post='立柱', striped='条纹')
RANGES = dict(floors=(1,5), width=(7.5,8.0), depth=(11,12.25), storey=(3.0,3.25), panes=(2,5))
CHOICES = dict(wall=('cream','chalk','mint','wood','cedar','stone','slate','clay'), roof=('tile','clay','slate','ink','red'),
               post=('beam','wood','cedar','steel'), trim=('redCloth','blueCloth','greenCloth','brownCloth','blackCloth'),
               roofStyle=('auto','flat','pitched'))
TITLES = dict(auto='自动',flat='平顶',pitched='双坡',cream='米黄',chalk='象牙白',mint='薄荷绿',wood='原木',cedar='杉木',
              stone='石灰',slate='青灰',tile='青瓦',clay='陶瓦',ink='墨色',red='朱红',beam='深木',steel='钢灰',
              redCloth='红布',blueCloth='蓝布',greenCloth='绿布',brownCloth='棕布',blackCloth='黑布')


def fields(spec):
    for key,label in LABELS.items():
        if key not in spec:
            continue
        field = dict(key=key,label=label)
        if key in RANGES:
            field.update(lo=RANGES[key][0],hi=RANGES[key][1],integer=key in ('floors','panes'))
        elif key in CHOICES:
            field['options'] = [dict(value=c,label=TITLES[c],color=colors.get(VARIANTS.get(c,c))) for c in CHOICES[key]]
        yield field


def validate(spec, original, recipes):
    if spec.keys()!=original.keys() or spec.get('sign')!=original.get('sign'):
        raise ValueError('不能更改建筑身份或增删字段')
    for key,value in spec.items():
        if key in RANGES:
            lo,hi=RANGES[key]
            if (type(value) not in (int,float) or not lo<=value<=hi or value % (.5 if key=='width' else .25) or
                    key in ('floors','panes') and type(value) is not int):
                raise ValueError(f'{LABELS[key]}超出范围：{lo} – {hi}')
        elif key in CHOICES and value not in CHOICES[key] or key=='striped' and type(value) is not bool:
            raise ValueError('无效选项：'+key)
        elif key=='prefab' and value not in recipes:
            raise ValueError('建筑预设不存在')


def lots(layout):
    for side in ('north','south'):
        for i,row in enumerate(r for r in layout[side] if isinstance(r,dict)):
            if row['x'] not in layout['plots'][side]:
                yield side.title()+'Block'+str(i),row


def targets(catalog, layout):
    rows = dict(lots(layout))
    recipes = {name:{**DEFAULTS,**spec} for name,spec in catalog['buildings'].items()}
    for name,recipe in recipes.items():
        count=sum(row['prefab']==name for row in rows.values())
        yield 'preset:'+name, f'建筑预设 · {recipe["floors"]} 层 / {name}', 'buildings', name, recipe, f'共用 {count} 栋，地块覆盖优先'
    for model,row in rows.items():
        spec={**recipes[row['prefab']],**row.get('overrides',{}),'prefab':row['prefab']}
        side='北街' if model.startswith('North') else '南街'
        yield model,f'{side} · {row["x"]} / {spec["sign"] or "住宅"}', 'lots', model, spec, '仅此地块，保留招牌与室内业态'
    for i,spec in enumerate(catalog['shops']):
        yield 'MarketShop'+str(i),'集市店铺 · '+SHOP_SIGNS[i], 'shops', i, {'blocks':None,**spec}, '共享店型 · 4 栋 / 6 × 11 米'
    for i,spec in enumerate(catalog['stalls']):
        yield 'MarketStall'+str(i),'集市摊位 · '+GOODS[i], 'stalls', i, spec, '共享摊型 · 6 摊，保留商品'
    for i,spec in enumerate(catalog['quay']):
        yield 'Quay'+str(i),'海边摊位 · '+str(QUAY[i]), 'quay', i, spec, '仅此摊位，保留商品'
    for kind,title in [('shrine','神社'),('tower','灯塔')]:
        yield kind,'地标 · '+title,'landmarks',kind,catalog['landmarks'][kind],'单层地标 · 保留原入口'
    for kind,title in [('Ruin','表世界废神社'),('Hall','里世界旧神社')]:
        yield 'Kitayama'+kind,'北山 · '+title,'kitayama',kind,catalog['kitayama'][kind],'单层神社 · 保留原场景入口'


def preview(group,index,spec,shops):
    from facade import emit_preview
    try:
        if group=='environment':
            environment.emit(index,spec)
        elif group=='kitayama':
            from kitayama import shrine
            shrine(index=='Ruin',spec)
        elif group=='landmarks':
            from landmarks import emit_landmark
            emit_landmark(index,0,spec,preview=True)
        elif group in ('buildings','lots'):
            emit_preview('buildings',0,spec,shops)
        else:
            emit_preview(group,index,spec,shops)
        pigments={tile:int(colors[VARIANTS.get(key,geometry.signs.get(key,key))],16)
                  for key,tile in geometry.tiles.items() if VARIANTS.get(key,geometry.signs.get(key,key)) in colors}
        if spec.get('blocks') is not None and sum(3*(len(f[0])-2) for f in geometry.faces)>=65536:
            raise ValueError('拼装网格过于复杂，请合并相邻材料或减少窗格')
        faces=[]
        for points,normal,_,uv,_ in geometry.faces:
            u,v=uv[0][:2]
            faces.append([pigments[int(8*u),int(8*v)],0,*normal,
                          *(round(n,5) for point in points for n in point)])
        if not faces:
            raise ValueError('未生成模型网格')
        return dict(faces=faces,floors=spec.get('floors',1 if group in ('landmarks','kitayama') else 0),
                    storey=spec.get('storey',3.25))
    finally:
        geometry.faces.clear()
        geometry.shapes.clear()


def encoded(data):
    return (json.dumps(data,ensure_ascii=False,indent=2,separators=(',',':'))+'\n').encode()


def revision(prefabs,street):
    return hashlib.sha256(prefabs+b'\0'+street).hexdigest()


def publish(files,project,version,levels):
    staged={}
    backups={}
    try:
        for path,data in files.items():
            old=path.read_bytes() if path.exists() else None
            if old==data:
                continue
            path.parent.mkdir(parents=True,exist_ok=True)
            with NamedTemporaryFile(dir=path.parent,delete=False) as f:
                staged[path]=(Path(f.name),old)
                f.write(data)
        # Serialize the short commit, not the bake. Recheck the authoring inputs under the lock.
        lock=project/'data/.building-publish'
        lock.mkdir()
        try:
            if revision(*(p.read_bytes() for p in inputs(project)))!=version:
                raise ValueError('预设配置已变更，请重置后重试')
            for path,before in levels.items():
                if (path.read_bytes() if path.exists() else None)!=before:
                    raise ValueError('关卡正在被其他工具修改，请重试')
            for path,(tmp,old) in staged.items():
                tmp.replace(path)
                backups[path]=old
        except OSError:
            for path,old in backups.items():
                if old is None:
                    path.unlink(missing_ok=True)
                else:
                    path.write_bytes(old)
            raise
        finally:
            lock.rmdir()
    finally:
        for tmp,_ in staged.values():
            tmp.unlink(missing_ok=True)


def merge_lights(previous,baked,prefixes):
    # Keep both copies' player, residents, triggers and instance overrides, even on generated objects.
    pattern='|'.join(re.escape(prefix)+(r'(?:_\d+)?' if prefix.startswith('Room') else r'\d*') for prefix in prefixes)
    affected=re.compile(pattern).fullmatch
    lights={o['name']:o for o in baked['objects'] if affected(o['name'])}
    managed=set(previous.get('generated_instances',()))
    if not managed:
        raise ValueError('请先更新旧版场景后再发布建筑')
    for obj in previous['objects']:
        if obj['name'] not in managed and obj['name'] in lights:
            raise ValueError('与自定义对象重名：'+obj['name'])
    def update(rows,key,values):
        result=[]
        added=set()
        for row in rows:
            name=key(row)
            if name not in managed or not affected(name):
                result.append(row)
            elif name in values:
                result.append(values[name])
                added.add(name)
        result.extend(v for k,v in values.items() if k not in added)
        return result
    previous['objects']=update(previous['objects'],lambda o:o['name'],lights)
    previous['generated_instances']=update(previous['generated_instances'],str,{k:k for k in lights})
    return previous


def bake(project,stage,group,index,layout,config,roots,levels):
    for folder in ('data','asset/level','asset/maps','asset/objects/narusaka','asset/world','asset/scripts'):
        (stage/folder).mkdir(parents=True,exist_ok=True)
    for path,data in config.items():
        (stage/'data'/path.name).write_bytes(data)
    if group=='environment' and index.startswith('Kitayama'):
        from kitayama import export
        dest=stage/'asset/objects/narusaka'
        environment.emit(index,json.loads(config[project/'data/prefabs.json'])['environment'][index])
        export(index.removeprefix('Kitayama'),dest)
        return {root/'objects/narusaka'/p.name:p.read_bytes() for p in dest.iterdir() for root in roots}
    if group=='kitayama':
        from kitayama import shrine, export
        dest=stage/'asset/objects/narusaka'
        shrine(index=='Ruin',json.loads(config[project/'data/prefabs.json'])['kitayama'][index])
        export(index,dest)
        return {root/'objects/narusaka'/p.name:p.read_bytes() for p in dest.iterdir() for root in roots}
    for path in (project/'asset/level').glob('*.level.json'):
        (stage/'asset/level'/path.name).write_bytes(path.read_bytes())
    result=subprocess.run([sys.executable,'-B',project/'tools/narusaka.py','--structures',stage],
                          capture_output=True,text=True)
    if result.returncode:
        raise ValueError('生成失败：'+(result.stderr.strip() or result.stdout.strip())[-500:])
    scene='market' if group in ('shops','stalls') else 'narusaka'
    models=set()
    tree_models=set()
    lights=[]
    if group=='environment':
        models={side.title()+'Block'+str(i) for side in ('north','south')
                for i,_ in enumerate(row for row in layout[side] if isinstance(row,dict))} if index=='StreetTree' else {index}
    elif group in ('lots','buildings'):
        # Each tree belongs to the house on the left of the shared gap.
        by_lot={(model.split('Block')[0],row['x']):model for model,row in lots(layout)}
        for model,row in lots(layout):
            if (model if group=='lots' else row['prefab'])!=index:
                continue
            side=model.split('Block')[0]
            street=sorted(layout[side.lower()],key=lambda r:r['x'] if isinstance(r,dict) else r[1])
            pos=street.index(row)
            if pos and isinstance(street[pos-1],dict) and (side,street[pos-1]['x']) in by_lot:
                tree_models.add(by_lot[side,street[pos-1]['x']])
            models.update((model,side+'Interior'+str(row['x']),'NightWindows',
                           'NorthOrchard' if side=='North' else 'SouthMarket'))
            lights.append('Room'+side.lower()+str(layout[side.lower()].index(row)))
    elif group=='shops':
        name='MarketShop'+str(index)
        models.update((name,name+'Interior',name+'Lights'))
    elif group=='stalls':
        models.add('MarketStall'+str(index))
    else:
        models.add('NorthShrine' if index=='shrine' else 'SouthMarket')
    files={}
    for model in tuple(models|tree_models):
        directory=stage/'asset/objects/narusaka'
        if not (directory/(model+'Base.obj')).exists(): continue
        if model in models:
            models.add(model+'Base')
            models.update(p.stem for p in directory.glob(model+'Shell[1-5].obj'))
        else:
            tree_models.add(model+'Base')
    for model in models|tree_models:
        base=Path('objects/narusaka')/model
        for suffix in (('.obj',) if group=='environment' or model not in models else ('.obj','.object.json','Glass.obj')):
            relative=base.with_name(model+suffix)
            path=stage/'asset'/relative
            if suffix=='Glass.obj' and not path.exists():
                continue
            data=path.read_bytes()
            for root in roots:
                files[root/relative]=data
    if group in ('lots','buildings','shops') and models:
        for root in roots:
            files[root/'rooms/catalog.json']=(stage/'asset/rooms/catalog.json').read_bytes()
        relative=Path('maps')/(scene+'.minimap.json')
        for root in roots:
            files[root/relative]=(stage/'asset'/relative).read_bytes()
        for suffix in ('','_night'):
            relative=Path('level')/(scene+suffix+'.level.json')
            baked=json.loads((stage/'asset'/relative).read_bytes())
            if group=='shops':
                lights=[obj['name']+'Lamp' for obj in baked['objects'] if obj.get('definition','').endswith('/'+name+'.object.json')]
            for root in roots:
                path=root/relative
                levels[path]=path.read_bytes() if path.exists() else None
                if levels[path] is not None:
                    files[path]=encoded(merge_lights(json.loads(levels[path]),baked,lights))
                else:
                    files[path]=encoded(baked)
    return files


def inputs(project):
    return project/'data/prefabs.json',project/'data/street.json'


def run(request,project=PROJECT):
    paths=inputs(project)
    config={path:path.read_bytes() for path in paths}
    version=revision(*config.values())
    catalog,layout=map(json.loads,config.values())
    def documents():
        return environment.targets(catalog) if request.get('environment') else targets(catalog,layout)
    entries=list(documents())
    source=request.get('source') or entries[0][0]
    entry=next((e for e in entries if e[0]==source),None)
    if not entry:
        raise ValueError('未找到模型：'+source)
    _,label,group,index,original,scope=entry
    action=request['action']
    recipes=catalog['buildings']
    is_environment=group=='environment'
    def check(spec):
        if is_environment: environment.validate(index,spec,original)
        else: validate(spec,original,recipes)
    if action=='open':
        check(original)
        return dict(source=source,version=version,label=label,group=group,spec=original,scope=scope,
                    fields=list(environment.fields(index,original) if is_environment else fields(original)),
                    gridPalette=PALETTE if group in ('lots','buildings','shops') else [],
                    targets=[[e[0],e[1]] for e in entries],
                    presets={k:{**DEFAULTS,**v} for k,v in recipes.items()} if group=='lots' else {},
                    **preview(group,index,original,layout['shops']))
    if request['version']!=version:
        raise ValueError('预设配置已变更，请重置后重试')
    spec=request['spec']
    check(spec)
    if action=='preview':
        return preview(group,index,spec,layout['shops'])
    if action!='save':
        raise ValueError('未知建筑操作')
    name=request.get('name','')
    if spec.get('blocks') is not None:
        # Reject an invalid or over-budget draft before staging any scene assets.
        preview(group,index,spec,layout['shops'])
    if name:
        if group not in ('lots','buildings') or not re.fullmatch('[A-Za-z][A-Za-z0-9_]{0,47}',name):
            raise ValueError('预设名限英文开头，英文、数字或下划线，最多 48 位')
        if name.lower() in {k.lower() for k in recipes}:
            raise ValueError('同名预设已存在，请更换名称')
        recipes[name]={k:v for k,v in spec.items() if k!='prefab'}
        source='preset:'+name
    elif group=='lots':
        row=dict(lots(layout))[index]
        row['prefab']=spec['prefab']
        base={**DEFAULTS,**recipes[row['prefab']]}
        diff={k:spec[k] for k,v in base.items() if v!=spec[k] or k=='sign'}
        if diff:
            row['overrides']=diff
        else:
            row.pop('overrides',None)
    else:
        catalog[group][index]=spec
    path=paths[1] if group=='lots' and not name else paths[0]
    config[path]=encoded(layout if path==paths[1] else catalog)
    files={}
    levels={}
    if not name and (group!='buildings' or any(r['prefab']==index for _,r in lots(layout))):
        roots=dict.fromkeys(((project/'asset').resolve(),Path(request['runtime']).resolve()))
        with TemporaryDirectory() as tmp:
            files=bake(project,Path(tmp),group,index,layout,config,roots,levels)
    reload_scene=bool(files)
    files[path]=config[path]
    updated=[[e[0],e[1]] for e in documents()]
    publish(files,project,version,levels)
    return dict(saved=True,source=source,version=revision(*config.values()),reload=reload_scene,targets=updated)


if __name__=='__main__':
    directory=Path(sys.argv[1])
    try:
        response=run(json.loads((directory/'request.json').read_bytes()))
    except (OSError,KeyError,TypeError,ValueError,IndexError) as exc:
        response={'error':str(exc)}
    (directory/'result.json').write_text(json.dumps(response,separators=(',',':')),encoding='utf8')
