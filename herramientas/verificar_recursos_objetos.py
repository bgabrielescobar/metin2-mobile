"""Re-export all original static meshes; verify PCK provenance and APK bytes."""
import argparse,hashlib,json,subprocess,zipfile
from world_objects_assets import PROJECT,GAME,ROOT,files,sha
def unit_scale_only_change(original,current):
    normalize=lambda b:[s.strip() for s in b.decode('utf-8').replace('\r','').splitlines() if s.strip()]
    before,after=normalize(original),normalize(current)
    addition=['// an instance drawn bigger or smaller (the summoned monsters grow with the skill level): scale first, then rotate, then move',
              'if (m_v3Scale.x != 1.0f || m_v3Scale.y != 1.0f || m_v3Scale.z != 1.0f)','{','D3DXMATRIX matScale;',
              'D3DXMatrixScaling(&matScale, m_v3Scale.x, m_v3Scale.y, m_v3Scale.z);','m_worldMatrix = matScale * m_mRotation;','}']
    start=next((i for i in range(len(after)) if after[i:i+len(addition)]==addition),None)
    return start is not None and after[:start]+after[start+len(addition):]==before

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--preserve-unit-scale-transform',action='store_true');args=parser.parse_args();compatible=[]
    m,entries=files();probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe';test=PROJECT/'build/windows/compartido/Release/m2_world_objects_test.exe';exporter=PROJECT/'build/object-export28/Release/m2_object_export.exe'
    for row in m['source_inputs']:
        if sha(GAME/row['path'])!=row['sha256']:
            if not args.preserve_unit_scale_transform or row['path']!='client-src/src/EterLib/GrpObjectInstance.cpp':raise RuntimeError('Fuente de objetos modificada: '+row['path'])
            original=(PROJECT/'dependencias/referencias-28/GrpObjectInstance.cpp').read_bytes()
            if hashlib.sha256(original).hexdigest()!=row['sha256'] or not unit_scale_only_change(original,(GAME/row['path']).read_bytes()):raise RuntimeError('La transformación cambió para escala unitaria')
            compatible.append(dict(path=row['path'],baseline_sha256=row['sha256'],current_sha256=sha(GAME/row['path']),unit_scale_unchanged=True))
    if sha(exporter)!=m['exporter_sha256']:raise RuntimeError('Conversor de objetos distinto')
    texture_sizes={}
    for row in m['original_pack_sources']:
        r=subprocess.run([str(probe),str(GAME/'client/pack'/row['pack']),row['entry']],check=True,capture_output=True,text=True,timeout=30)
        decoded=json.loads(r.stdout)
        if decoded['resource_sha256']!=row['sha256']:raise RuntimeError('Objeto distinto del PCK: '+row['entry'])
        if row['entry'].lower().endswith(('.dds','.tga')):
            if decoded.get('image') is not True or not 1<=decoded.get('width',0)<=2048 or not 1<=decoded.get('height',0)<=2048:raise RuntimeError('Textura original de objeto incompatible')
            w,h=decoded['width'],decoded['height'];size=0
            while True:
                size+=w*h*4
                if w==1 and h==1:break
                w=max(1,w//2);h=max(1,h//2)
            texture_sizes[row['entry'].removeprefix('d:/')]=size
    temp=PROJECT/'build/audit-world-objects28';temp.mkdir(exist_ok=True)
    paths=[];model_textures={}
    for crc,row in m['models'].items():
        source=GAME/'client/assets/Zone'/row['source'];dest=temp/(crc+'.m2model')
        subprocess.run([str(exporter),str(dest),str(source)],check=True,capture_output=True,timeout=30)
        if dest.read_bytes()!=(ROOT/row['file']).read_bytes():raise RuntimeError('Malla distinta de la muestra SDK original')
        meta=json.loads(dest.with_suffix('.m2model.json').read_bytes())
        if [r['blend'] for r in meta['materials']]!=row['blend']:raise RuntimeError('Opacidad distinta del material original')
        if (meta['vertices'],meta['indices'])!=(row['vertices'],row['indices']):raise RuntimeError('Geometría distinta del catálogo')
        model_textures[crc]={r['texture'] for r in meta['materials']}
        paths.append(ROOT/row['file'])
    for i in range(0,len(paths),20):
        r=subprocess.run([str(test),*map(str,paths[i:i+20])],check=True,capture_output=True,text=True,timeout=30)
        if not r.stdout.startswith('PASS '):raise RuntimeError('Fallo en mallas estáticas originales')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    with zipfile.ZipFile(apk) as z:
        if {n for n in z.namelist() if n.startswith('assets/world-objects/')}!={'assets/world-objects/'+n for p,n in entries}:raise RuntimeError('Objetos incompletos en APK')
        for p,n in entries:
            if z.read('assets/world-objects/'+n)!=p.read_bytes():raise RuntimeError('Objeto distinto en APK')
    gpu={}
    for name,scene in m['maps'].items():
        textures=set().union(*(model_textures[str(crc)] for crc in scene['models']))
        geometry=8192*64+sum(m['models'][str(crc)]['vertices']*32+m['models'][str(crc)]['indices']*4 for crc in scene['models'])
        size=geometry+sum(texture_sizes[t] for t in textures)
        if size>48*1024*1024:raise RuntimeError('Escena fuera del presupuesto GPU')
        gpu[name]=dict(geometry_bytes=geometry,texture_bytes=size-geometry,total_bytes=size)
    report=dict(success=True,apk_sha256=sha(apk),models=len(m['models']),textures=len(m['textures']),placements=sum(r['count'] for r in m['maps'].values()),maps={n:r['count'] for n,r in m['maps'].items()},files=len(entries),original_pack_sources=len(m['original_pack_sources']),manifest_sha256=sha(ROOT/'manifest.json'),all_sdk_meshes_reexported=True,all_reference_samples_identical=True,all_textures_decoded=True,map_gpu_bytes=gpu,source_assets_modified=False,compatible_pc_changes=compatible)
    (PROJECT/'build/resultado-recursos-objetos.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report))
if __name__=='__main__':main()
