"""Bind original MDATR/PCK data, portable geometry and packaged collision bytes."""
import json,subprocess,zipfile
from collision_assets import ROOT,PROJECT,GAME,WORLD,files,fallback,sha
def main():
    m,entries=files();probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
    for r in m['source_inputs']:
        if sha(GAME/r['path'])!=r['sha256']:raise RuntimeError('Fuente de colisión modificada: '+r['path'])
    for r in m['original_pack_sources']:
        if sha(GAME/r['path'])!=r['sha256']:raise RuntimeError('MDATR original modificado')
        out=subprocess.run([str(probe),str(GAME/'client/pack'/r['pack']),r['entry']],check=True,capture_output=True,text=True,timeout=30)
        if json.loads(out.stdout)['resource_sha256']!=r['sha256']:raise RuntimeError('MDATR distinto del PCK')
    world=json.loads((WORLD/'manifest.json').read_bytes())
    for crc,r in m['models'].items():
        if r['origin']=='native-missing-file-obb':
            absent=subprocess.run([str(probe),str(GAME/'client/pack/Zone.pck'),'d:/'+r['source']],capture_output=True,text=True,timeout=30)
            if absent.returncode!=1 or json.loads(absent.stderr).get('error')!='Resource is absent from pack':raise RuntimeError('MDATR de fallback aparece en el PCK')
            if (GAME/'client/assets/Zone'/r['source']).exists() or (ROOT/r['file']).read_bytes()!=fallback(WORLD/world['models'][crc]['file']):raise RuntimeError('Fallback no corresponde al modelo sin MDATR')
    result=subprocess.run([str(PROJECT/'build/windows/compartido/Release/m2_world_collision_test.exe'),str(ROOT),str(WORLD)],check=True,capture_output=True,text=True,timeout=60)
    if 'fixtures=208' not in result.stdout:raise RuntimeError('Falta decodificar los atributos originales')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    with zipfile.ZipFile(apk) as z:
        if {n for n in z.namelist() if n.startswith('assets/world-collision/')}!={'assets/world-collision/'+n for p,n in entries}:raise RuntimeError('Colisiones extra o ausentes en APK')
        for p,n in entries:
            if z.read('assets/world-collision/'+n)!=p.read_bytes():raise RuntimeError('Colisión distinta en APK')
    maps={}
    for line in result.stdout.splitlines():
        if line.startswith('metin2_map_'):
            name,*values=line.split();maps[name]={k:int(v) for k,v in (s.split('=') for s in values)}
    report=dict(success=True,apk_sha256=sha(apk),manifest_sha256=sha(ROOT/'manifest.json'),models=len(m['models']),original_pack_sources=len(m['original_pack_sources']),fallbacks=sum(r['origin']!='original-mdatr' for r in m['models'].values()),files=len(entries),maps=maps,player_sphere=m['player_sphere'],camera_radius=m['camera_radius'],all_original_attributes_decoded=True,source_assets_modified=False)
    (PROJECT/'build/resultado-recursos-colisiones.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report))
if __name__=='__main__':main()
