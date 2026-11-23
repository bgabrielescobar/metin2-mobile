"""Sixteen native phone contracts, all sixty original water cells and logout."""
import json,subprocess
from datetime import datetime,timezone
import trees_native_smoke as trees
from build import sdk_directory
from water_assets import ROOT,PROJECT,sha

def main():
    trees.main();report=json.loads((PROJECT/'build/resultado-arboles-nativo-android.json').read_bytes());adb=sdk_directory(None)/'platform-tools/adb.exe'
    def cmd(*args):return subprocess.run([str(adb),*args],check=True,capture_output=True,text=True,encoding='utf-8',timeout=90).stdout.strip()
    devices=[r.split()[0] for r in cmd('devices').splitlines()[1:] if len(r.split())==2 and r.split()[1]=='device']
    if len(devices)!=1:raise RuntimeError('Se requiere un Android autorizado')
    def device(*args):return cmd('-s',devices[0],*args)
    name='m2_water_geometry_test';source=PROJECT/('build/android-'+report['abi'])/'compartido'/name;remote='/data/local/tmp/m2-water-'+sha(source)[:16]
    try:
        device('shell','mkdir','-p',remote);device('push',str(source),remote+'/test');device('push',str(ROOT/'cells'),remote+'/cells');device('shell','chmod','700',remote+'/test');output=device('shell',remote+'/test',remote)
        if 'PASS ' not in output or 'fixtures=60' not in output:raise RuntimeError('Falló el contrato del agua original')
        report['contracts'].append(dict(name=name,sha256=sha(source),output=output))
    finally:
        device('shell','rm','-rf',remote);device('shell','test','!','-e',remote)
    raw=json.loads(device('shell','run-as','dev.metin2local.portable','cat','files/world-state.json'))
    keys=('water_cells','water_patches','water_vertices','water_visible','water_culled','water_frames','water_draws','water_near_draws','water_far_draws','water_fog_draws','water_frame','water_frame_mask','water_frame_changes','water_wave_height','water_wave_transitions','water_geometry_bytes','water_texture_bytes','water_uploads','water_evictions','water_revision')
    if raw.get('water_ready') is not False or raw.get('water_manifest_sha256') or raw.get('water_map') or any(raw.get(k)!=0 for k in keys):raise RuntimeError('Agua retenida tras salir')
    report.update(completed_utc=datetime.now(timezone.utc).isoformat(),app_water_state_cleared=True,temporary_water_files_removed=True)
    (PROJECT/'build/resultado-agua-nativo-android.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(dict(success=True,contracts=len(report['contracts']),app_water_state_cleared=True)))
if __name__=='__main__':main()
