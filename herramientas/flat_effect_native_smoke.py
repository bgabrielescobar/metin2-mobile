"""Six ARM64 contracts, including exact original effect data; no LAN server."""
import hashlib,json,subprocess
from datetime import datetime,timezone
import offensive_native_smoke as offensive
from flat_effect_assets import ROOT,PROJECT
from build import sdk_directory

def main():
    offensive.main()
    report=json.loads((PROJECT/'build/resultado-giro-nativo-android.json').read_bytes())
    adb=sdk_directory(None)/'platform-tools/adb.exe'
    def cmd(*args):return subprocess.run([str(adb),*args],check=True,capture_output=True,text=True,encoding='utf-8',timeout=45).stdout.strip()
    devices=[r.split()[0] for r in cmd('devices').splitlines()[1:] if len(r.split())==2 and r.split()[1]=='device']
    if len(devices)!=1:raise RuntimeError('Se requiere un Android autorizado.')
    def device(*args):return cmd('-s',devices[0],*args)
    name='m2_flat_effect_test';source=PROJECT/('build/android-'+report['abi'])/'compartido'/name;fixture=ROOT/'spin.m2effect'
    sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
    remote='/data/local/tmp/m2-flat-'+sha(source)[:16];data='/data/local/tmp/m2-flat-data-'+sha(fixture)[:16]
    try:
        device('push',str(source),remote);device('push',str(fixture),data);device('shell','chmod','700',remote)
        output=device('shell',remote,data)
        if not output.startswith('PASS '):raise RuntimeError('Falló el contrato MSE original.')
        report['contracts'].append(dict(name=name,sha256=sha(source),output=output))
    finally:
        for path in (remote,data):device('shell','rm','-f',path);device('shell','test','!','-e',path)
    raw=json.loads(device('shell','run-as','dev.metin2local.portable','cat','files/world-state.json'))
    if raw.get('spin_effect_active') is not False or any(raw.get(k)!=0 for k in ('spin_effect_starts','spin_effect_draws','spin_effect_quads','spin_effect_mask','spin_effect_live','spin_effect_synced')):raise RuntimeError('Estado del efecto sin vaciar tras salir.')
    report.update(completed_utc=datetime.now(timezone.utc).isoformat(),app_effect_state_cleared=True,fixture_sha256=sha(fixture),temporary_effect_fixture_removed=True)
    (PROJECT/'build/resultado-efectos-nativo-android.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(success=True,contracts=len(report['contracts']),app_effect_state_cleared=True,temporary_executables_removed=True)))
if __name__=='__main__':main()
