"""Original Tree PRT/SPT placements, SDK geometry and collision attributes."""
import json,math,re,shutil,struct,subprocess
from pathlib import Path
from skybox_assets import GAME,MAPS,PROJECT,outdoor,sha
from world_objects_assets import placements,scene_bytes
ROOT=PROJECT/'dependencias/arboles-mundo'

def canonical(n):
    n=n.lower().replace('\\','/').removeprefix('d:/')
    if not n.startswith('ymir work/tree/') or any(p in ('','.','..') for p in n.split('/')) or ':' in n:raise ValueError('Ruta de árbol inválida')
    return n

def attributes(rows):
    result=[]
    for r in rows:
        if r['type']==2:continue # Native CSpeedTreeWrapper also ignores CO_BOX.
        if r['type'] not in (0,1):raise ValueError('Colisión de árbol desconocida')
        t=2 if r['type']==0 else 3;dims=r['dimensions'][:1 if t==2 else 2];position=r['position']
        if len(position)!=3 or len(dims)!=(1 if t==2 else 2) or any(not math.isfinite(v) for v in position+dims) or any(v<0 for v in dims):raise ValueError('Colisión de árbol inválida')
        result.append(struct.pack('<I32s',t,b'OriginalSpeedTree')+struct.pack('<3f',*position)+struct.pack('<'+'f'*len(dims),*dims)+struct.pack('<4f',0,0,0,1))
    return b'AttributeData\0'+struct.pack('<II',len(result),0)+b''.join(result)

def files(root=ROOT):
    if root.is_symlink():raise ValueError('Dependencia de árboles enlazada')
    payload=(root/'manifest.json').read_bytes()
    if len(payload)>2*1024*1024:raise ValueError('Catálogo de árboles demasiado grande')
    m=json.loads(payload)
    if m.get('format')!='m2trees-v3' or set(m.get('maps',{}))!=set(MAPS) or not 1<=len(m.get('models',{}))<=128:raise ValueError('Catálogo de árboles incompatible')
    wanted=set()
    for crc,row in m['models'].items():
        if not re.fullmatch('[1-9][0-9]{0,9}',crc) or int(crc)>0xffffffff or row['file']!='models/'+crc+'.m2tree' or row['attribute']!='models/'+crc+'.mdatr' or not 0<=row['sdk_maximum_leaf_error']<.1:raise ValueError('Modelo de árbol inválido')
        levels=row.get('lod_levels');names=('lod_vertices','lod_indices','lod_leaves','lod_distances','lod_leaf_scalars')
        if type(levels) is not int or not 2<=levels<=8 or any(len(row.get(n,[]))!=levels for n in names) or any(row['lod_indices'][i]<=0 or row['lod_indices'][i]>=row['lod_indices'][0] for i in range(1,levels)) or any(row['lod_distances'][i]<=row['lod_distances'][i-1] for i in range(1,levels)) or any(not 0<v<=10 for v in row['lod_leaf_scalars']):raise ValueError('Niveles LOD de árbol inválidos')
        if not math.isfinite(row.get('wind_strength',-1)) or abs(row['wind_strength']-.2)>.000001 or type(row.get('wind_weighted_vertices')) is not int or not 0<row['wind_weighted_vertices']<=row['vertices'] or not 0<row.get('wind_max_weight',0)<=1 or not math.isfinite(row.get('wind_culling_margin',-1)) or row['wind_culling_margin']<=0:raise ValueError('Viento de árbol inválido')
        wanted.update((row['file'],row['attribute']))
    for name,row in m['maps'].items():
        if row['file']!=name+'.m2objects' or not 1<=row['count']<=4096 or not row['models'] or not set(map(str,row['models']))<=set(m['models']):raise ValueError('Escena de árboles inválida')
        wanted.add(row['file'])
    for n in m.get('textures',[]):wanted.add(canonical(n))
    seen=set();out=[(root/'manifest.json','manifest.json')];total=0
    for r in m.get('files',[]):
        n=r['file'];p=root/n
        if n not in wanted or n in seen or p.is_symlink() or not p.is_file() or not p.resolve().is_relative_to(root.resolve()) or p.stat().st_size!=r['bytes'] or not 1<=r['bytes']<=16*1024*1024 or sha(p)!=r['sha256']:raise ValueError('Recurso de árbol modificado: '+n)
        total+=r['bytes'];seen.add(n);out.append((p,n))
    if seen!=wanted or total>64*1024*1024:raise ValueError('Árboles incompletos o fuera de presupuesto')
    return m,out

def package_trees(archive):
    m,entries=files()
    for p,n in entries:archive.write(p,'assets/world-trees/'+n)
    return dict(format=m['format'],manifest_sha256=sha(ROOT/'manifest.json'),models=len(m['models']),placements=sum(r['count'] for r in m['maps'].values()),bytes=sum(p.stat().st_size for p,n in entries))

def generate():
    ROOT.mkdir(parents=True,exist_ok=True);(ROOT/'models').mkdir(exist_ok=True)
    properties={};sources={};inputs={};maps={};models={};output=set();used=set();textures=set()
    exporter=PROJECT/'build/tree-export30/Release/m2_tree_export.exe';probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
    def record(p):
        n=p.relative_to(GAME).as_posix();inputs[n]=dict(path=n,sha256=sha(p));return n
    def original(p,pack,entry):
        n=record(p)
        if n in sources:return
        r=subprocess.run([str(probe),str(GAME/'client/pack'/pack),entry],capture_output=True,text=True,check=True,timeout=30)
        if json.loads(r.stdout)['resource_sha256']!=sha(p):raise ValueError('Árbol distinto del PCK: '+entry)
        sources[n]=dict(path=n,pack=pack,entry=entry,sha256=sha(p))
    for p in sorted((GAME/'client/assets/Property').rglob('*.prt')):
        text=p.read_bytes().decode('latin1');match=re.search(r'(?im)^treefile\s+"([^"]+)"',text)
        if not match:continue
        crc=int(text.splitlines()[1]);n=canonical(match[1])
        if crc in properties and properties[crc][1]!=n:raise ValueError('CRC de árbol ambiguo')
        properties.setdefault(crc,(p,n))
    for name in MAPS:
        stem=outdoor(name);base=GAME/'client/assets'/stem/name;rows=[]
        for p in sorted(base.glob('*/areadata.txt')):
            if not re.fullmatch(r'\d{6}',p.parent.name):raise ValueError('Celda de árboles inválida')
            original(p,stem+'.pck',p.relative_to(base.parent).as_posix());cell=(int(p.parent.name[:3]),int(p.parent.name[3:]))
            batch,_,_=placements(p.read_text(encoding='utf-8-sig'),properties,cell)
            # Native Area::SetTree passes XYZ+bias and CRC only: no rotation,
            # no override by the PRT TreeSize/TreeVariance editor attributes.
            rows.extend((*r[:6],0,0,0) for r in batch)
        n=name+'.m2objects';(ROOT/n).write_bytes(scene_bytes(rows));output.add(n);used.update(r[0] for r in rows)
        maps[name]=dict(file=n,count=len(rows),models=sorted({r[0] for r in rows}))
    for crc in sorted(used):
        prop,n=properties[crc];source=GAME/'client/assets/Tree'/n
        original(prop,'Property.pck',prop.relative_to(GAME/'client/assets/Property').as_posix());original(source,'Tree.pck','d:/'+n)
        dest=ROOT/('models/'+str(crc)+'.m2tree');r=subprocess.run([str(exporter),str(dest),str(source)],check=True,capture_output=True,text=True,timeout=60)
        meta=json.loads(Path(str(dest)+'.json').read_bytes())
        row={k:meta[k] for k in ('vertices','indices','leaves','table_floats','bounds','sdk_reference_values','sdk_maximum_leaf_error','lod_levels','lod_vertices','lod_indices','lod_leaves','lod_distances','lod_leaf_scalars','lod0_vertices','lod0_indices','lod0_parts','lod0_leaf_scalar','lod_near','lod_far','wind_strength','wind_weighted_vertices','wind_max_weight','wind_culling_margin')};row.update(file=dest.relative_to(ROOT).as_posix(),attribute='models/'+str(crc)+'.mdatr',source=n,textures=meta['textures'])
        (ROOT/row['attribute']).write_bytes(attributes(meta['collisions']));output.update((row['file'],row['attribute']));models[str(crc)]=row
        for tex in meta['textures']:
            if not tex:continue
            tex=canonical(tex);p=GAME/'client/assets/Tree'/tex;original(p,'Tree.pck','d:/'+tex)
            target=ROOT/tex;target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(p,target);textures.add(tex);output.add(tex)
        print('Arbol original:',crc,meta['leaves'],'hojas,',meta['wind_weighted_vertices'],'vértices con viento',flush=True)
    for n in ('src/SpeedTreeLib/SpeedTreeConfig.h','src/SpeedTreeLib/SpeedTreeWrapper.cpp','src/SpeedTreeLib/SpeedTreeForest.cpp','src/SpeedTreeLib/SpeedTreeForestDirectX.cpp','src/SpeedTreeLib/VertexShaders.h','src/GameLib/Area.cpp','src/GameLib/MapUtil.cpp','extern/include/SpeedTreeRT.h','extern/library/SpeedTree/speedtree_static.lib'):record(GAME/'client-src'/n)
    for p in (Path(__file__),Path(__file__).parent/'tree_converter30/tree_export.cpp',Path(__file__).parent/'tree_converter30/CMakeLists.txt',PROJECT/'compartido/src/TreeGeometry.cpp',PROJECT/'compartido/src/TreeWind.cpp',PROJECT/'compartido/include/m2/world/TreeWind.h'):record(p.resolve())
    m=dict(format='m2trees-v3',maps=maps,models=models,textures=sorted(textures),files=[dict(file=n,bytes=(ROOT/n).stat().st_size,sha256=sha(ROOT/n)) for n in sorted(output)],source_inputs=list(inputs.values()),original_pack_sources=list(sources.values()),exporter_sha256=sha(exporter),source_assets_modified=False,configuration=dict(seed=1,lod='original SDK discrete levels',lod_near_factor=2,lod_far_factor=9,lighting='static',wind='original four-matrix GPU path; Android only; PC WRAPPER_USE_NO_WIND unchanged',wind_strength=.2,texture_flip=True,leaf_pitch_samples=181,pitch_step=.5,leaf_pose='wind-weighted center, then LOD0 billboard table with original per-level scalar',tree_rotations='native translation only',culling_bounds='static billboard bounds plus conservative maximum wind excursion'))
    (ROOT/'manifest.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8');files();print(json.dumps(dict(success=True,models=len(models),textures=len(textures),placements=sum(r['count'] for r in maps.values()))))
if __name__=='__main__':
    generate()
