"""Thirteen phone contracts; city placements, original mesh and camera release."""
import json,subprocess
from datetime import datetime,timezone
import fog_native_smoke as fog
from build import sdk_directory
from world_objects_assets import PROJECT,ROOT,MAPS,sha
def main():
    fog.main();report=json.loads((PROJECT/'build/resultado-niebla-nativo-android.json').read_bytes());m=json.loads((ROOT/'manifest.json').read_bytes())
    adb=sdk_directory(None)/'platform-tools/adb.exe'
    def cmd(*args):return subprocess.run([str(adb),*args],check=True,capture_output=True,text=True,encoding='utf-8',timeout=90).stdout.strip()
    devices=[r.split()[0] for r in cmd('devices').splitlines()[1:] if len(r.split())==2 and r.split()[1]=='device']
    if len(devices)!=1:raise RuntimeError('Se requiere un Android autorizado')
    def device(*args):return cmd('-s',devices[0],*args)
    name='m2_world_objects_test';source=PROJECT/('build/android-'+report['abi'])/'compartido'/name
    model=next(v['file'] for v in m['models'].values() if '/house/' in v['source'] or 'house' in v['source'])
    entries=[(source,'/data/local/tmp/m2-world-objects-'+sha(source)[:16])]+[(ROOT/(n+'.m2objects'),'/data/local/tmp/'+n+'.m2objects') for n in MAPS]+[(ROOT/model,'/data/local/tmp/m2-original-house.m2model')]
    try:
        for p,n in entries:device('push',str(p),n)
        device('shell','chmod','700',entries[0][1]);output=device('shell',*[n for _,n in entries])
        if not output.startswith('PASS ') or 'fixtures=4' not in output:raise RuntimeError('Falló el contrato de objetos')
        report['contracts'].append(dict(name=name,sha256=sha(source),output=output))
    finally:
        for _,n in entries:device('shell','rm','-f',n);device('shell','test','!','-e',n)
    name='m2_world_camera_test';source=PROJECT/('build/android-'+report['abi'])/'compartido'/name;remote='/data/local/tmp/m2-camera-end-'+sha(source)[:16]
    try:
        device('push',str(source),remote);device('shell','chmod','700',remote);output=device('shell',remote)
        if not output.startswith('PASS '):raise RuntimeError('Falló el contrato de cierre de cámara')
        report['contracts'].append(dict(name=name,sha256=sha(source),output=output))
    finally:
        device('shell','rm','-f',remote);device('shell','test','!','-e',remote)
    raw=json.loads(device('shell','run-as','dev.metin2local.portable','cat','files/world-state.json'))
    keys=('objects_models','objects_textures','objects_placements','objects_visible','objects_frames','objects_draws','objects_instances','objects_fog_draws','objects_texture_bytes','objects_geometry_bytes')
    if raw.get('objects_ready') is not False or any(raw.get(k)!=0 for k in keys) or raw.get('objects_map') or raw.get('objects_manifest_sha256'):raise RuntimeError('Estado de objetos sin vaciar tras salir')
    report.update(completed_utc=datetime.now(timezone.utc).isoformat(),app_objects_state_cleared=True,temporary_world_object_files_removed=True)
    (PROJECT/'build/resultado-objetos-nativo-android.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(dict(success=True,contracts=len(report['contracts']),app_objects_state_cleared=True)))
if __name__=='__main__':main()
