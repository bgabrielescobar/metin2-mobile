"""Fourteen native phone contracts, including all original city collision data."""
import json,subprocess
from datetime import datetime,timezone
import world_objects_native_smoke as objects
from build import sdk_directory
from collision_assets import ROOT,PROJECT,WORLD,MAPS,sha
def main():
    objects.main();report=json.loads((PROJECT/'build/resultado-objetos-nativo-android.json').read_bytes());adb=sdk_directory(None)/'platform-tools/adb.exe'
    def cmd(*args):return subprocess.run([str(adb),*args],check=True,capture_output=True,text=True,encoding='utf-8',timeout=90).stdout.strip()
    devices=[r.split()[0] for r in cmd('devices').splitlines()[1:] if len(r.split())==2 and r.split()[1]=='device']
    if len(devices)!=1:raise RuntimeError('Se requiere un Android autorizado')
    def device(*args):return cmd('-s',devices[0],*args)
    name='m2_world_collision_test';source=PROJECT/('build/android-'+report['abi'])/'compartido'/name;remote='/data/local/tmp/m2-collision-'+sha(source)[:16]
    try:
        device('shell','mkdir','-p',remote+'/world');device('push',str(source),remote+'/test');device('push',str(ROOT/'models'),remote+'/models')
        for n in MAPS:device('push',str(WORLD/(n+'.m2objects')),remote+'/world/'+n+'.m2objects')
        device('shell','chmod','700',remote+'/test');output=device('shell',remote+'/test',remote,remote+'/world')
        if 'PASS ' not in output or 'fixtures=208' not in output:raise RuntimeError('Falló el contrato de colisiones originales')
        report['contracts'].append(dict(name=name,sha256=sha(source),output=output))
    finally:
        device('shell','rm','-rf',remote);device('shell','test','!','-e',remote)
    raw=json.loads(device('shell','run-as','dev.metin2local.portable','cat','files/world-state.json'))
    if raw.get('collision_ready') is not False or raw.get('collision_manifest_sha256') or any(raw.get(k)!=0 for k in ('collision_shapes','collision_height_triangles','collision_index_entries','collision_blocks','camera_collision_frames','camera_collision_property','camera_effective_distance','camera_unobstructed_distance')):raise RuntimeError('Colisiones retenidas tras salir')
    report.update(completed_utc=datetime.now(timezone.utc).isoformat(),app_collision_state_cleared=True,temporary_collision_files_removed=True)
    (PROJECT/'build/resultado-colisiones-nativo-android.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(dict(success=True,contracts=len(report['contracts']),app_collision_state_cleared=True)))
if __name__=='__main__':main()
