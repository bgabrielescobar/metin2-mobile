"""Exact original cell shadow DDS and background MSENV material/light data."""
import json,math,re,shutil,struct,subprocess
from pathlib import Path
from skybox_assets import PROJECT,GAME,MAPS,outdoor,cell_codes,sha,block
ROOT=PROJECT/'dependencias/sombras-terreno'
def group(text,name):
    starts=list(re.finditer(r'\bGroup\s+'+name+r'\s*\{',text,re.I))
    if len(starts)!=1:raise ValueError('Grupo de luz ausente o duplicado')
    start=starts[0].end();depth=1
    for i in range(start,len(text)):
        depth+=int(text[i]=='{')-int(text[i]=='}')
        if not depth:return text[start:i]
    raise ValueError('Grupo de luz truncado')
def parse_light(text,role='Background'):
    if role not in ('Background','Character'):raise ValueError('Rol de luz desconocido')
    directional=group(text,'DirectionalLight');selected=block(directional,'Group',role);material=block(text,'Group','Material')
    def values(body,key,n,color=False):
        rows=re.findall(r'^\s*'+key+r'\s+([^\r\n]+)',body,re.M|re.I)
        if len(rows)!=1:raise ValueError('Campo de luz ausente o duplicado')
        v=list(map(float,rows[0].split()))
        # Trent02 adds 0.15 to the background ambient. Clamp the final lit
        # color like D3D, never the individual light before material modulation.
        limit=1.15 if body is selected and role=='Character' and key=='Ambient' else 1.
        if (len(v)!=n or any(not math.isfinite(f) or abs(f)>100 for f in v)
                or color and (not 0<=v[3]<=1 or any(not 0<=f<=limit for f in v[:3]))):
            raise ValueError('Valor de luz inválido')
        return v
    enabled,=values(selected,'Enable',1)
    if enabled not in (0,1):raise ValueError('Enable de luz inválido')
    direction=values(directional,'Direction',3)
    if sum(f*f for f in direction)<.000001:raise ValueError('Dirección nula')
    colors=[values(b,k,4,True)[:3] for b,k in ((selected,'Ambient'),(selected,'Diffuse'),(material,'Diffuse'),(material,'Ambient'),(material,'Emissive'))]
    return b'M2SHDW01'+struct.pack('<I18f',int(enabled),*direction,*(f for c in colors for f in c))
def files(root=ROOT):
    if root.is_symlink():raise ValueError('Dependencia de sombras enlazada')
    raw=(root/'manifest.json').read_bytes()
    if len(raw)>1024*1024:raise ValueError('Catálogo de sombras demasiado grande')
    m=json.loads(raw)
    if m.get('format')!='m2terrain-shadow-v1' or set(m.get('maps',{}))!=set(MAPS):raise ValueError('Catálogo de sombras incompatible')
    wanted=set()
    for name,row in m['maps'].items():
        if row['light']!=name+'.m2shadow' or row['character_light']!=name+'.character.m2shadow' or set(row['cells'])!=cell_codes(name):raise ValueError('Mapa de sombras incompleto')
        wanted.update((row['light'],row['character_light']))
        for code,n in row['cells'].items():
            if not re.fullmatch('[0-9]{6}',code) or int(code[:3])>=64 or int(code[3:])>=64 or n!='cells/'+name+'/'+code+'.dds':raise ValueError('Celda de sombra inválida')
            wanted.add(n)
    out=[(root/'manifest.json','manifest.json')];seen=set();size=0
    for row in m['files']:
        n=row['file'];p=root/n
        if n not in wanted or n in seen or p.is_symlink() or not p.is_file() or not p.resolve().is_relative_to(root.resolve()) or not 1<=row['bytes']<=1024*1024 or p.stat().st_size!=row['bytes'] or sha(p)!=row['sha256']:raise ValueError('Recurso de sombra modificado')
        size+=row['bytes'];seen.add(n);out.append((p,n))
    if seen!=wanted or size>8*1024*1024:raise ValueError('Sombras incompletas o fuera de presupuesto')
    return m,out
def package_shadows(archive):
    m,entries=files()
    for p,n in entries:archive.write(p,'assets/terrain-shadows/'+n)
    return dict(format=m['format'],manifest_sha256=sha(ROOT/'manifest.json'),cells=sum(len(row['cells']) for row in m['maps'].values()),lights=2*len(m['maps']),files=len(entries))
def generate():
    ROOT.mkdir(parents=True,exist_ok=True);inputs={};original=[];payloads=set();maps={};probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
    def record(p):
        n=p.relative_to(GAME).as_posix();inputs[n]=dict(path=n,sha256=sha(p))
    def source(p,pack,entry):
        record(p);r=json.loads(subprocess.run([str(probe),str(GAME/'client/pack'/pack),entry],capture_output=True,text=True,check=True,timeout=30).stdout)
        if r['resource_sha256']!=sha(p):raise ValueError('Sombra distinta del PCK original')
        if entry.endswith('.dds') and (not r.get('image') or r.get('width')!=256 or r.get('height')!=256):raise ValueError('Sombra original incompatible')
        original.append(dict(path=p.relative_to(GAME).as_posix(),pack=pack,entry=entry,sha256=sha(p)))
    for name in MAPS:
        stem=outdoor(name);base=GAME/'client/assets'/stem/name;pack=stem+'.pck';source(base/'setting.txt',pack,name+'/setting.txt');env=GAME/'client/assets/ETC/ymir work/environment'/(name[-2:]+'.msenv');source(env,'ETC.pck','d:/ymir work/environment/'+env.name)
        text=env.read_text(encoding='utf-8-sig');light=name+'.m2shadow';character=name+'.character.m2shadow'
        (ROOT/light).write_bytes(parse_light(text,'Background'));(ROOT/character).write_bytes(parse_light(text,'Character'));payloads.update((light,character));cells={}
        for p in sorted(base.glob('*/shadowmap.dds')):
            code=p.parent.name;source(p,pack,name+'/'+code+'/shadowmap.dds');n='cells/'+name+'/'+code+'.dds';dest=ROOT/n;dest.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(p,dest);payloads.add(n);cells[code]=n
        maps[name]=dict(light=light,character_light=character,cells=cells)
    for n in ('GameLib/MapOutdoorLoad.cpp','GameLib/MapOutdoorRenderHTP.cpp','GameLib/AreaTerrain.cpp','GameLib/MapManager.cpp','GameLib/MapUtil.cpp','UserInterface/PythonBackground.cpp','EterLib/StateManager.cpp','EterLib/TextFileLoader.cpp'):record(GAME/'client-src/src'/n)
    record(Path(__file__));record(PROJECT/'compartido/src/TerrainShadow.cpp')
    m=dict(format='m2terrain-shadow-v1',maps=maps,files=[dict(file=n,bytes=(ROOT/n).stat().st_size,sha256=sha(ROOT/n)) for n in sorted(payloads)],source_inputs=list(inputs.values()),original_pack_sources=original,source_assets_modified=False)
    (ROOT/'manifest.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8');_,entries=files();print(json.dumps(dict(success=True,files=len(entries),cells=sum(len(row['cells']) for row in maps.values()),lights=2*len(maps),original_pack_sources=len(original))))
if __name__=='__main__':generate()
