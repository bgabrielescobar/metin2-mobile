"""Original per-cell shadowmap.raw data for PC-exact actor tinting."""
import json,shutil
from pathlib import Path
from skybox_assets import PROJECT,GAME,MAPS,outdoor,cell_codes,sha
ROOT=PROJECT/'dependencias/sombras-actores'
BYTES=256*256*2
NATIVE=('client-src/src/PRTerrainLib/Terrain.cpp','client-src/src/GameLib/MapOutdoor.cpp','client-src/src/UserInterface/InstanceBase.cpp',
        'client-src/src/GameLib/ActorInstanceRender.cpp','client-src/extern/include/d3dx9math.inl')
def source_raw(name,code):return GAME/'client/assets'/outdoor(name)/name/code/'shadowmap.raw'
def files(root=ROOT):
    if root.is_symlink():raise ValueError('Dependencia de sombras de actores enlazada')
    raw=(root/'manifest.json').read_bytes()
    if len(raw)>256*1024:raise ValueError('Catálogo de sombras de actores demasiado grande')
    m=json.loads(raw)
    if m.get('format')!='m2actor-shadow-v1' or set(m.get('maps',{}))!=set(MAPS):raise ValueError('Catálogo de sombras de actores incompatible')
    wanted=set()
    for name,row in m['maps'].items():
        if set(row.get('cells',{}))!=cell_codes(name):raise ValueError('Mapa de actores incompleto')
        for code,n in row['cells'].items():
            if n!='cells/'+name+'/'+code+'.raw':raise ValueError('Celda de actores inválida')
            wanted.add(n)
    out=[(root/'manifest.json','manifest.json')];seen=set();size=0
    for row in m['files']:
        n=row['file'];p=root/n
        if n not in wanted or n in seen or p.is_symlink() or not p.is_file() or not p.resolve().is_relative_to(root.resolve()) or row['bytes']!=BYTES or p.stat().st_size!=BYTES or sha(p)!=row['sha256']:raise ValueError('Recurso de actores modificado')
        size+=row['bytes'];seen.add(n);out.append((p,n))
    if seen!=wanted or size!=sum(len(cell_codes(name)) for name in MAPS)*BYTES:raise ValueError('Sombras de actores incompletas o fuera de presupuesto')
    return m,out
def package_actor_shadows(archive):
    m,entries=files()
    for p,n in entries:archive.write(p,'assets/actor-shadows/'+n)
    cells=len(entries)-1
    return dict(format=m['format'],manifest_sha256=sha(ROOT/'manifest.json'),maps=len(m['maps']),cells=cells,files=len(entries),bytes=cells*BYTES)
def generate():
    ROOT.mkdir(parents=True,exist_ok=True);payloads=set();maps={};originals=[];inputs=[]
    for name in MAPS:
        cells={}
        expected=cell_codes(name)
        for p in sorted((GAME/'client/assets'/outdoor(name)/name).glob('*/shadowmap.raw')):
            code=p.parent.name
            if code not in expected or p.is_symlink() or p.stat().st_size!=BYTES:raise ValueError('Sombra de actor original inválida')
            source=source_raw(name,code)
            if source.is_symlink() or source.stat().st_size!=BYTES:raise ValueError('Falta la sombra de actor original')
            n='cells/'+name+'/'+code+'.raw';dest=ROOT/n;dest.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(source,dest);payloads.add(n);cells[code]=n
            originals.append(dict(path=source.relative_to(GAME).as_posix(),sha256=sha(source)))
        if set(cells)!=expected:raise ValueError('Celdas de actores incompletas: '+name)
        maps[name]=dict(cells=cells)
    for path in [*(GAME/p for p in NATIVE),PROJECT/'compartido/include/m2/world/ActorShadow.h',PROJECT/'compartido/src/ActorShadow.cpp',Path(__file__)]:
        inputs.append(dict(path=path.relative_to(GAME).as_posix(),sha256=sha(path)))
    m=dict(format='m2actor-shadow-v1',maps=maps,files=[dict(file=n,bytes=(ROOT/n).stat().st_size,sha256=sha(ROOT/n)) for n in sorted(payloads)],original_shadow_maps=originals,source_inputs=inputs,source_assets_modified=False)
    (ROOT/'manifest.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8');_,entries=files();cells=len(entries)-1;print(json.dumps(dict(success=True,maps=len(maps),cells=cells,files=len(entries),bytes=cells*BYTES,original_shadow_maps=len(originals))))
if __name__=='__main__':generate()
