"""Fifteen native phone contracts, including all original tree scenes and crowns."""
import json,subprocess
from datetime import datetime,timezone
import collision_native_smoke as collision
from build import sdk_directory
from tree_assets import ROOT,PROJECT,MAPS,sha
def main():
    collision.main();report=json.loads((PROJECT/'build/resultado-colisiones-nativo-android.json').read_bytes());adb=sdk_directory(None)/'platform-tools/adb.exe'
    def cmd(*args):return subprocess.run([str(adb),*args],check=True,capture_output=True,text=True,encoding='utf-8',timeout=90).stdout.strip()
    devices=[r.split()[0] for r in cmd('devices').splitlines()[1:] if len(r.split())==2 and r.split()[1]=='device']
    if len(devices)!=1:raise RuntimeError('Se requiere un Android autorizado')
    def device(*args):return cmd('-s',devices[0],*args)
    name='m2_tree_geometry_test';source=PROJECT/('build/android-'+report['abi'])/'compartido'/name;remote='/data/local/tmp/m2-trees-'+sha(source)[:16]
    try:
        device('shell','mkdir','-p',remote);device('push',str(source),remote+'/test');device('push',str(ROOT/'models'),remote+'/models')
        for n in MAPS:device('push',str(ROOT/(n+'.m2objects')),remote+'/'+n+'.m2objects')
        device('shell','chmod','700',remote+'/test');output=device('shell',remote+'/test',remote)
        if 'PASS ' not in output or 'fixtures=16 scenes=3' not in output:raise RuntimeError('Falló el contrato de árboles originales')
        report['contracts'].append(dict(name=name,sha256=sha(source),output=output))
    finally:
        device('shell','rm','-rf',remote);device('shell','test','!','-e',remote)
    raw=json.loads(device('shell','run-as','dev.metin2local.portable','cat','files/world-state.json'))
    keys=('trees_models','trees_textures','trees_placements','trees_visible','trees_cell_culls','trees_frustum_culls','trees_frames','trees_draws','trees_instances','trees_leaf_draws','trees_shadow_draws','trees_fog_draws','trees_geometry_bytes','trees_texture_bytes','trees_leaf_table_bytes','trees_pose_changes','trees_wind_updates','trees_wind_changes','trees_wind_vertices','trees_wind_weighted_vertices','trees_collision_shapes','trees_collision_index_entries')
    if raw.get('trees_ready') is not False or raw.get('trees_collision_ready') is not False or raw.get('trees_manifest_sha256') or raw.get('trees_map') or any(raw.get(k)!=0 for k in keys):raise RuntimeError('Árboles retenidos tras salir')
    report.update(completed_utc=datetime.now(timezone.utc).isoformat(),app_trees_state_cleared=True,temporary_tree_files_removed=True)
    (PROJECT/'build/resultado-arboles-nativo-android.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(dict(success=True,contracts=len(report['contracts']),app_trees_state_cleared=True)))
if __name__=='__main__':main()
