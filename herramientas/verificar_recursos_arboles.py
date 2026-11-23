"""Re-export every SPT with the original SDK and verify all APK tree bytes."""
import json,struct,subprocess,zipfile
from tree_assets import ROOT,PROJECT,GAME,files,attributes,sha

def main():
    m,entries=files();probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe';exporter=PROJECT/'build/tree-export30/Release/m2_tree_export.exe';test=PROJECT/'build/windows/compartido/Release/m2_tree_geometry_test.exe'
    for r in m['source_inputs']:
        if sha(GAME/r['path'])!=r['sha256']:raise RuntimeError('Fuente de árbol modificada: '+r['path'])
    if sha(exporter)!=m['exporter_sha256']:raise RuntimeError('Exportador de árboles diferente')
    mip_sizes={}
    for r in m['original_pack_sources']:
        out=subprocess.run([str(probe),str(GAME/'client/pack'/r['pack']),r['entry']],capture_output=True,text=True,check=True,timeout=30);decoded=json.loads(out.stdout)
        if decoded['resource_sha256']!=r['sha256']:raise RuntimeError('Árbol distinto del PCK original')
        if r['entry'].lower().endswith('.dds'):
            w,h=decoded.get('width',0),decoded.get('height',0)
            if not decoded.get('image') or not 1<=w<=2048 or not 1<=h<=2048:raise RuntimeError('Textura de árbol incompatible')
            size=0
            while True:
                size+=w*h*4
                if w==h==1:break
                w=max(1,w//2);h=max(1,h//2)
            mip_sizes[r['entry'].removeprefix('d:/')]=size
    temp=PROJECT/'build/audit-trees30';temp.mkdir(exist_ok=True);total_refs=0;maximum_error=0
    for crc,row in m['models'].items():
        dest=temp/(crc+'.m2tree');subprocess.run([str(exporter),str(dest),str(GAME/'client/assets/Tree'/row['source'])],capture_output=True,check=True,timeout=60)
        if dest.read_bytes()!=(ROOT/row['file']).read_bytes():raise RuntimeError('Árbol distinto de la muestra SDK')
        meta=json.loads(dest.with_suffix('.m2tree.json').read_bytes())
        if attributes(meta['collisions'])!=(ROOT/row['attribute']).read_bytes():raise RuntimeError('Colisión de árbol distinta del SDK')
        if any(meta[k]!=row[k] for k in ('vertices','indices','leaves','table_floats','bounds','sdk_reference_values','sdk_maximum_leaf_error','textures')):raise RuntimeError('Catálogo de árbol distinto del SDK')
        total_refs+=meta['sdk_reference_values'];maximum_error=max(maximum_error,meta['sdk_maximum_leaf_error'])
    out=subprocess.run([str(test),str(ROOT)],capture_output=True,text=True,check=True,timeout=60)
    if 'fixtures=16 scenes=3' not in out.stdout:raise RuntimeError('Faltan árboles originales compartidos')
    maps={}
    for line in out.stdout.splitlines():
        if line.startswith('metin2_map_'):
            name,*values=line.split();maps[name]={k:int(v) for k,v in (s.split('=') for s in values)}
    gpu={}
    for name,row in m['maps'].items():
        models=[m['models'][str(crc)] for crc in row['models']];textures={n for model in models for n in model['textures'] if n}
        geometry=4096*12+sum(v['vertices']*44+v['indices']*4 for v in models);tex=4+sum(mip_sizes[n] for n in textures);tables=sum(v['table_floats']*181*4 for v in models)
        if geometry+tex>32*1024*1024 or tables>4*1024*1024:raise RuntimeError('Árboles fuera del presupuesto de memoria')
        gpu[name]=dict(models=len(models),textures=len(textures),geometry_bytes=geometry,texture_bytes=tex,leaf_table_bytes=tables,total_bytes=geometry+tex)
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    with zipfile.ZipFile(apk) as z:
        if {n for n in z.namelist() if n.startswith('assets/world-trees/')}!={'assets/world-trees/'+n for p,n in entries}:raise RuntimeError('Árboles incompletos en APK')
        for p,n in entries:
            if z.read('assets/world-trees/'+n)!=p.read_bytes():raise RuntimeError('Árbol distinto en APK')
    report=dict(success=True,apk_sha256=sha(apk),manifest_sha256=sha(ROOT/'manifest.json'),models=len(m['models']),textures=len(m['textures']),placements=sum(r['count'] for r in m['maps'].values()),files=len(entries),original_pack_sources=len(m['original_pack_sources']),sdk_reference_values=total_refs,sdk_maximum_leaf_error=maximum_error,all_sdk_trees_reexported=True,all_textures_decoded=True,original_tree_configuration=m['configuration'],maps=maps,map_gpu_bytes=gpu,source_assets_modified=False)
    (PROJECT/'build/resultado-recursos-arboles.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report))
if __name__=='__main__':main()
