"""Export exact original city terrain DDS textures and TextureSet UV rules."""
import json,re,shutil,struct,subprocess
from pathlib import Path
from skybox_assets import GAME,MAPS,PROJECT,sha
ROOT=PROJECT/'dependencias/materiales-terreno'
def root():
    if not (ROOT/'manifest.json').is_file():
        raise RuntimeError('Falta la dependencia materiales-terreno.')
    return ROOT
def files(base):
    payload=(base/'manifest.json').read_bytes();m=json.loads(payload)
    if len(payload)>1024*1024 or m.get('format')!='m2terrain-materials-v1' or set(m.get('maps',{}))!=set(MAPS):raise ValueError('Catálogo de terreno inválido.')
    wanted=set()
    for name,rows in m['maps'].items():
        count=11 if name.endswith('3') else 17
        if len(rows)!=count or [r['index'] for r in rows]!=list(range(1,count+1)):raise ValueError('Índices de terreno inválidos.')
        for r in rows:
            n=r['file'];values=r['uv']
            if not re.fullmatch('textures/[a-f0-9]{64}\.dds',n) or not isinstance(values,list) or len(values)!=4 or any(type(v) not in (float,int) or not -10000<=v<=10000 for v in values) or not all(0<v<=64 for v in values[:2]):raise ValueError('Material de terreno inválido.')
            wanted.add(n)
    result=[(base/'manifest.json','manifest.json')];seen=set()
    for r in m['files']:
        n=r['file']
        if n not in wanted or n in seen:raise ValueError('Ruta de terreno inválida.')
        p=base/n
        if p.is_symlink() or not p.is_file() or not p.resolve().is_relative_to(base.resolve()) or p.stat().st_size!=r['bytes'] or sha(p)!=r['sha256'] or not 1<=r['bytes']<=1024*1024:raise ValueError('Textura de terreno modificada.')
        seen.add(n);result.append((p,n))
    if seen!=wanted:raise ValueError('Materiales de terreno incompletos.')
    return m,result
def package_materials(archive):
    base=root();m,entries=files(base)
    for p,n in entries:archive.write(p,'assets/terrain-materials/'+n)
    return dict(format=m['format'],maps=len(m['maps']),textures=len(m['files']),manifest_sha256=sha(base/'manifest.json'))
def generate():
    out=ROOT;out.mkdir(parents=True,exist_ok=True);textures={};maps={};inputs={}
    def record(p):
        n=p.relative_to(GAME).as_posix();inputs[n]=dict(path=n,bytes=p.stat().st_size,sha256=sha(p))
    record(Path(__file__))
    for p in (GAME/'client-src/src/PRTerrainLib/TextureSet.cpp',GAME/'client-src/src/GameLib/MapOutdoorLoad.cpp',GAME/'client-src/src/PRTerrainLib/TerrainType.h'):record(p)
    probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
    for name in MAPS:
        p=GAME/'client/assets/textureset/textureset'/f'metin2_{name[-2:]}.txt';record(p);text=p.read_text(encoding='utf-8-sig');rows=[]
        result=subprocess.run([str(probe),str(GAME/'client/pack/textureset.pck'),'textureset/'+p.name],check=True,capture_output=True,text=True,timeout=30)
        if json.loads(result.stdout).get('resource_sha256')!=sha(p):
            raise ValueError('Configuración distinta del paquete original textureset.pck.')
        for match in re.finditer(r'Start\s+Texture(\d+)\s+"([^"]+)"\s+([\s\S]*?)End\s+Texture\d+',text,re.I):
            index=int(match[1]);entry=match[2].lower().replace('\\','/');entry=entry[3:] if entry.startswith('d:/') else entry
            if not entry.startswith('ymir work/terrainmaps/') or '..' in entry:raise ValueError('Ruta original de terreno inválida.')
            values=match[3].split();uv=list(map(float,values[:4]));source=GAME/'client/assets/Terrain'/entry;record(source)
            payload=source.read_bytes();height,width=struct.unpack_from('<II',payload,12)
            if (width,height)!=(256,256):raise ValueError('Dimensiones de terreno no compatibles con esta fase.')
            result=subprocess.run([str(probe),str(GAME/'client/pack/Terrain.pck'),'d:/'+entry],capture_output=True,text=True,timeout=30)
            if result.returncode or json.loads(result.stdout).get('resource_sha256')!=sha(source):raise ValueError('Textura distinta del paquete original Terrain.pck.')
            n='textures/'+sha(source)+'.dds';target=out/n;target.parent.mkdir(exist_ok=True);shutil.copyfile(source,target);textures[n]=dict(file=n,bytes=len(payload),sha256=sha(source));rows.append(dict(index=index,file=n,uv=uv,source=source.relative_to(GAME).as_posix()))
        maps[name]=rows
    m=dict(format='m2terrain-materials-v1',maps=maps,files=list(textures.values()),source_inputs=list(inputs.values()),source_assets_modified=False,uv_base=3200,blend='Bilinear neighboring original tile IDs; undefined IDs retain local minimap fallback')
    (out/'manifest.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8');files(out)
    print('PASS terreno:',len(maps),'mapas,',len(textures),'texturas originales,',sum(r['bytes'] for r in textures.values()),'bytes')
if __name__=='__main__':generate()
