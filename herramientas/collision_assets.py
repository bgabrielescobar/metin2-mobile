"""Copy original MDATR attributes; reproduce native missing-file bounding boxes."""
import argparse,json,math,shutil,struct,subprocess
from world_objects_assets import PROJECT,GAME,ROOT as WORLD,files as world_files,sha,MAPS
ROOT=PROJECT/'dependencias/colisiones-mundo'

def inspect(data):
    if not 22<=len(data)<=8*1024*1024 or data[:14]!=b'AttributeData\0':raise ValueError('MDATR inválido')
    count,heights=struct.unpack_from('<II',data,14);at=22;types={}
    if count>4096 or heights>4096:raise ValueError('Demasiados registros MDATR')
    def take(fmt):
        nonlocal at
        size=struct.calcsize(fmt)
        if at+size>len(data):raise ValueError('MDATR truncado')
        values=struct.unpack_from(fmt,data,at);at+=size;return values
    for _ in range(count):
        t,=take('<I');take('32s')
        if t not in (0,2,3,4,5):raise ValueError('Tipo MDATR incompatible')
        pos=take('<3f');dims=take('<'+'f'*{0:2,2:1,3:2,4:3,5:3}[t]);quat=take('<4f')
        if any(not math.isfinite(v) or abs(v)>2000000 for v in pos+dims+quat) or any(v<0 or v>100000 for v in dims) or abs(sum(v*v for v in quat)-1)>=.001:raise ValueError('Geometría MDATR inválida')
        types[str(t)]=types.get(str(t),0)+1
    vertices=0
    for _ in range(heights):
        take('32s');n,=take('<I');vertices+=n
        if n%3 or vertices>300000:raise ValueError('Alturas MDATR inválidas')
        for _ in range(n):
            if any(not math.isfinite(v) or abs(v)>2000000 for v in take('<3f')):raise ValueError('Altura MDATR inválida')
    if at!=len(data):raise ValueError('Bytes sobrantes MDATR')
    return dict(shapes=count,types=types,height_triangles=vertices//3)

def fallback(model):
    data=model.read_bytes();n,indices,materials=struct.unpack_from('<III',data,12);at=48+n*8+indices*4
    for _ in range(materials):
        length,=struct.unpack_from('<I',data,at+8);at+=12+length
    points=[struct.unpack_from('<3f',data,at+i*24) for i in range(n)]
    low=[min(v[j] for v in points) for j in range(3)];high=[max(v[j] for v in points) for j in range(3)]
    center=[(a+b)*.5 for a,b in zip(low,high)];half=[(b-a)*.5 for a,b in zip(low,high)]
    return b'AttributeData\0'+struct.pack('<II',1,0)+struct.pack('<I32s10f',5,b'DummyCollisionOBB',*center,*half,0,0,0,1)

def files():
    m=json.loads((ROOT/'manifest.json').read_bytes());world,unused=world_files()
    if m.get('format')!='m2world-collision-v1' or m.get('world_manifest_sha256')!=sha(WORLD/'manifest.json') or set(m['models'])!=set(world['models']):raise ValueError('Catálogo de colisiones incompatible')
    entries=[(ROOT/'manifest.json','manifest.json')]
    for crc,row in m['models'].items():
        n='models/'+crc+'.mdatr';p=ROOT/n
        if row['file']!=n or p.is_symlink() or not p.is_file() or sha(p)!=row['sha256'] or p.stat().st_size!=row['bytes'] or inspect(p.read_bytes())!=row['geometry']:raise ValueError('Colisión modificada: '+n)
        entries.append((p,n))
    return m,entries

def package_collisions(archive):
    m,entries=files()
    for p,n in entries:archive.write(p,'assets/world-collision/'+n)
    return dict(format=m['format'],manifest_sha256=sha(ROOT/'manifest.json'),models=len(m['models']),bytes=sum(p.stat().st_size for p,n in entries))

def generate():
    world,_=world_files();ROOT.mkdir(parents=True,exist_ok=True);(ROOT/'models').mkdir(exist_ok=True);models={};sources=[]
    probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
    for crc,row in world['models'].items():
        source=GAME/'client/assets/Zone'/row['source'];source=source.with_suffix('.mdatr');n='models/'+crc+'.mdatr';dest=ROOT/n
        if source.is_file():
            entry='d:/'+source.relative_to(GAME/'client/assets/Zone').as_posix()
            r=subprocess.run([str(probe),str(GAME/'client/pack/Zone.pck'),entry],check=True,capture_output=True,text=True,timeout=30)
            if json.loads(r.stdout)['resource_sha256']!=sha(source):raise ValueError('Atributo distinto del PCK: '+entry)
            shutil.copyfile(source,dest);origin='original-mdatr'
            sources.append(dict(path=source.relative_to(GAME).as_posix(),pack='Zone.pck',entry=entry,sha256=sha(source)))
        else:
            entry='d:/'+source.relative_to(GAME/'client/assets/Zone').as_posix()
            r=subprocess.run([str(probe),str(GAME/'client/pack/Zone.pck'),entry],capture_output=True,text=True,timeout=30)
            if r.returncode!=1 or json.loads(r.stderr).get('error')!='Resource is absent from pack':raise ValueError('Fallback sin verificar ausencia original')
            dest.write_bytes(fallback(WORLD/row['file']));origin='native-missing-file-obb' 
        models[crc]=dict(file=n,sha256=sha(dest),bytes=dest.stat().st_size,origin=origin,source=row['source'].rsplit('.',1)[0]+'.mdatr',geometry=inspect(dest.read_bytes()))
    inputs=[n for n in ('client-src/src/EterLib/AttributeData.cpp','client-src/src/EterLib/CollisionData.cpp','client-src/src/EterLib/AttributeInstance.cpp','client-src/src/GameLib/Area.cpp','client-src/src/EterLib/Camera.cpp','client/assets/season1/season1/pc/warrior.msm')]
    m=dict(format='m2world-collision-v1',world_manifest_sha256=sha(WORLD/'manifest.json'),models=models,original_pack_sources=sources,source_inputs=[dict(path=n,sha256=sha(GAME/n)) for n in inputs],source_assets_modified=False,player_sphere=dict(radius=40,z=100),camera_radius=50)
    (ROOT/'manifest.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8');files()
    print(json.dumps(dict(success=True,models=len(models),original=len(sources),fallbacks=sum(r['origin']!='original-mdatr' for r in models.values()),shapes=sum(r['geometry']['shapes'] for r in models.values()),height_triangles=sum(r['geometry']['height_triangles'] for r in models.values()))))
if __name__=='__main__':generate()
