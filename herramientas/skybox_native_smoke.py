"""Ten device contracts; exact three sky fixtures, no LAN use, cleaned files."""
import json,subprocess
from datetime import datetime,timezone
import mob_combat_native_smoke as mobs
from build import sdk_directory
from skybox_assets import PROJECT,ROOT,MAPS,sha
def main():
    mobs.main();report=json.loads((PROJECT/'build/resultado-mobs-nativo-android.json').read_bytes())
    adb=sdk_directory(None)/'platform-tools/adb.exe'
    def cmd(*args):return subprocess.run([str(adb),*args],check=True,capture_output=True,text=True,encoding='utf-8',timeout=90).stdout.strip()
    devices=[r.split()[0] for r in cmd('devices').splitlines()[1:] if len(r.split())==2 and r.split()[1]=='device']
    if len(devices)!=1:raise RuntimeError('Se requiere un Android autorizado')
    def device(*args):return cmd('-s',devices[0],*args)
    name='m2_sky_environment_test';source=PROJECT/('build/android-'+report['abi'])/'compartido'/name
    entries=[(source,'/data/local/tmp/m2-sky-'+sha(source)[:16])]+[(ROOT/(n+'.m2sky'),'/data/local/tmp/'+n+'.m2sky') for n in MAPS]
    try:
        for p,n in entries:device('push',str(p),n)
        device('shell','chmod','700',entries[0][1]);output=device('shell',*[n for _,n in entries])
        if not output.startswith('PASS ') or 'fixtures=3' not in output:raise RuntimeError('Falló el contrato de cielo')
        report['contracts'].append(dict(name=name,sha256=sha(source),output=output))
    finally:
        for _,n in entries:device('shell','rm','-f',n);device('shell','test','!','-e',n)
    raw=json.loads(device('shell','run-as','dev.metin2local.portable','cat','files/world-state.json'))
    if raw.get('sky_ready') is not False or any(raw.get(k)!=0 for k in ('sky_draws','cloud_draws','sky_vertices','sky_gpu_bytes')) or raw.get('sky_map') or raw.get('sky_manifest_sha256'):raise RuntimeError('Estado del cielo sin vaciar tras salir')
    report.update(completed_utc=datetime.now(timezone.utc).isoformat(),app_sky_state_cleared=True,temporary_sky_files_removed=True)
    (PROJECT/'build/resultado-cielo-nativo-android.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(dict(success=True,contracts=len(report['contracts']),app_sky_state_cleared=True)))
if __name__=='__main__':main()
