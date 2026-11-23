"""Eleven device contracts, with exact fog fixtures and removed QA files."""
import json,subprocess
from datetime import datetime,timezone
import skybox_native_smoke as sky
from build import sdk_directory
from fog_assets import PROJECT,ROOT,MAPS,sha
def main():
    sky.main();report=json.loads((PROJECT/'build/resultado-cielo-nativo-android.json').read_bytes())
    adb=sdk_directory(None)/'platform-tools/adb.exe'
    def cmd(*args):return subprocess.run([str(adb),*args],check=True,capture_output=True,text=True,encoding='utf-8',timeout=90).stdout.strip()
    devices=[r.split()[0] for r in cmd('devices').splitlines()[1:] if len(r.split())==2 and r.split()[1]=='device']
    if len(devices)!=1:raise RuntimeError('Se requiere un Android autorizado')
    def device(*args):return cmd('-s',devices[0],*args)
    name='m2_fog_environment_test';source=PROJECT/('build/android-'+report['abi'])/'compartido'/name
    entries=[(source,'/data/local/tmp/m2-fog-'+sha(source)[:16])]+[(ROOT/(n+'.m2fog'),'/data/local/tmp/'+n+'.m2fog') for n in MAPS]
    try:
        for p,n in entries:device('push',str(p),n)
        device('shell','chmod','700',entries[0][1]);output=device('shell',*[n for _,n in entries])
        if not output.startswith('PASS ') or 'fixtures=3' not in output:raise RuntimeError('Falló el contrato de niebla')
        report['contracts'].append(dict(name=name,sha256=sha(source),output=output))
    finally:
        for _,n in entries:device('shell','rm','-f',n);device('shell','test','!','-e',n)
    raw=json.loads(device('shell','run-as','dev.metin2local.portable','cat','files/world-state.json'))
    if any(raw.get(k)!=0 for k in ('fog_mode','fog_density','fog_terrain_draws','fog_actor_draws','fog_character_draws','fog_weapon_draws')) or raw.get('fog_map') or raw.get('fog_manifest_sha256'):raise RuntimeError('Estado de niebla sin vaciar tras salir')
    report.update(completed_utc=datetime.now(timezone.utc).isoformat(),app_fog_state_cleared=True,temporary_fog_files_removed=True)
    (PROJECT/'build/resultado-niebla-nativo-android.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(dict(success=True,contracts=len(report['contracts']),app_fog_state_cleared=True)))
if __name__=='__main__':main()
