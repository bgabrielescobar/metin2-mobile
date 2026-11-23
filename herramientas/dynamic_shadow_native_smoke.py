"""Nineteen phone contracts, including original actor color and shadow reset."""
import json,subprocess
from datetime import datetime,timezone
import terrain_shadow_native_smoke as ground
from build import sdk_directory
from dynamic_shadow_assets import ROOT,PROJECT,sha
def main():
    ground.main();report=json.loads((PROJECT/'build/resultado-sombras-nativo-android.json').read_bytes());adb=sdk_directory(None)/'platform-tools/adb.exe'
    def cmd(*args):return subprocess.run([str(adb),*args],check=True,capture_output=True,text=True,encoding='utf-8',timeout=90).stdout.strip()
    devices=[r.split()[0] for r in cmd('devices').splitlines()[1:] if len(r.split())==2 and r.split()[1]=='device']
    if len(devices)!=1:raise RuntimeError('Se requiere un Android autorizado')
    def device(*args):return cmd('-s',devices[0],*args)
    name='m2_dynamic_shadow_test';source=PROJECT/('build/android-'+report['abi'])/'compartido'/name;remote='/data/local/tmp/m2-dynamic-shadow-'+sha(source)[:16]
    try:
        device('shell','mkdir','-p',remote);device('push',str(source),remote+'/test');device('push',str(ROOT/'original.m2shadow'),remote+'/original.m2shadow');device('shell','chmod','700',remote+'/test');output=device('shell',remote+'/test',remote+'/original.m2shadow')
        if 'PASS ' not in output or 'fixtures=1' not in output:raise RuntimeError('Falló la proyección dinámica original')
        report['contracts'].append(dict(name=name,sha256=sha(source),output=output))
    finally:
        device('shell','rm','-rf',remote);device('shell','test','!','-e',remote)
    raw=json.loads(device('shell','run-as','dev.metin2local.portable','cat','files/world-state.json'))
    keys=[k for k in raw if k.startswith('dynamic_shadow_') and k not in ('dynamic_shadow_ready','dynamic_shadow_manifest','dynamic_shadow_white_border')]
    if raw.get('dynamic_shadow_ready') is not False or raw.get('dynamic_shadow_manifest') or raw.get('dynamic_shadow_white_border') is not False or any(raw[k]!=0 for k in keys):raise RuntimeError('Sombra dinámica retenida tras salir')
    from actor_shadow_assets import ROOT as actor_shadow_root
    name='m2_actor_shadow_test';source=PROJECT/('build/android-'+report['abi'])/'compartido'/name;remote='/data/local/tmp/m2-actor-shadow-'+sha(source)[:16]
    try:
        device('shell','mkdir','-p',remote);device('push',str(source),remote+'/test');device('push',str(actor_shadow_root/'cells'),remote+'/cells')
        device('shell','chmod','700',remote+'/test');output=device('shell',remote+'/test',remote)
        if 'PASS ' not in output:raise RuntimeError('Falló el color original de actores en Android')
        report['contracts'].append(dict(name=name,sha256=sha(source),output=output))
    finally:
        device('shell','rm','-rf',remote);device('shell','test','!','-e',remote)
    report.update(completed_utc=datetime.now(timezone.utc).isoformat(),app_dynamic_shadow_state_cleared=True,temporary_dynamic_shadow_files_removed=True,temporary_actor_shadow_files_removed=True)
    (PROJECT/'build/resultado-sombras-dinamicas-nativo-android.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(dict(success=True,contracts=len(report['contracts']),app_dynamic_shadow_state_cleared=True)))
if __name__=='__main__':main()
