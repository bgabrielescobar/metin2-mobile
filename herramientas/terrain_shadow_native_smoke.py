"""Seventeen native phone contracts, including all sixty baked shadow maps."""
import json,subprocess
from datetime import datetime,timezone
import water_native_smoke as water
from build import sdk_directory
from terrain_shadow_assets import ROOT,PROJECT,sha
def main():
    water.main();report=json.loads((PROJECT/'build/resultado-agua-nativo-android.json').read_bytes());adb=sdk_directory(None)/'platform-tools/adb.exe'
    def cmd(*args):return subprocess.run([str(adb),*args],check=True,capture_output=True,text=True,encoding='utf-8',timeout=90).stdout.strip()
    devices=[r.split()[0] for r in cmd('devices').splitlines()[1:] if len(r.split())==2 and r.split()[1]=='device']
    if len(devices)!=1:raise RuntimeError('Se requiere un Android autorizado')
    def device(*args):return cmd('-s',devices[0],*args)
    name='m2_terrain_shadow_test';source=PROJECT/('build/android-'+report['abi'])/'compartido'/name;remote='/data/local/tmp/m2-shadows-'+sha(source)[:16]
    try:
        device('shell','mkdir','-p',remote);device('push',str(source),remote+'/test');device('push',str(ROOT/'cells'),remote+'/cells')
        for p in ROOT.glob('*.m2shadow'):device('push',str(p),remote+'/'+p.name)
        device('shell','chmod','700',remote+'/test');output=device('shell',remote+'/test',remote)
        if 'PASS ' not in output or 'fixtures=60 lights=6' not in output:raise RuntimeError('Falló el contrato de sombras e iluminación originales')
        report['contracts'].append(dict(name=name,sha256=sha(source),output=output))
    finally:
        device('shell','rm','-rf',remote);device('shell','test','!','-e',remote)
    raw=json.loads(device('shell','run-as','dev.metin2local.portable','cat','files/world-state.json'))
    if raw.get('terrain_shadow_ready') is not False or raw.get('terrain_shadow_manifest') or raw.get('terrain_shadow_map') or raw.get('lighting_map') or any(raw.get(k)!=0 for k in ('terrain_shadow_cells','terrain_shadow_bytes','terrain_shadow_draws','object_lighting_draws','character_lighting_draws','weapon_lighting_draws','actor_lighting_draws')):raise RuntimeError('Sombras o luces retenidas tras salir')
    report.update(completed_utc=datetime.now(timezone.utc).isoformat(),app_terrain_shadow_state_cleared=True,app_original_lighting_state_cleared=True,temporary_terrain_shadow_files_removed=True)
    (PROJECT/'build/resultado-sombras-nativo-android.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(dict(success=True,contracts=len(report['contracts']),app_terrain_shadow_state_cleared=True)))
if __name__=='__main__':main()
