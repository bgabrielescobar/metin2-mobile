"""Run both shared combo contracts on Android with loopback fixtures only."""
import hashlib,json,subprocess
from datetime import datetime,timezone
from build import PROJECT,sdk_directory
def main():
    adb=sdk_directory(None)/'platform-tools/adb.exe'
    def cmd(*args,timeout=20):return subprocess.run([str(adb),*args],check=True,capture_output=True,text=True,encoding='utf-8',timeout=timeout).stdout.strip()
    devices=[r.split()[0] for r in cmd('devices').splitlines()[1:] if len(r.split())==2 and r.split()[1]=='device']
    if len(devices)!=1:raise RuntimeError('Se requiere un Android autorizado.')
    def device(*args,timeout=20):return cmd('-s',devices[0],*args,timeout=timeout)
    abi=device('shell','getprop','ro.product.cpu.abi')
    if abi not in ('arm64-v8a','x86_64'):raise RuntimeError('ABI incompatible.')
    rows=[]
    for name in ('m2_sword_combo_test','m2_combo_client_test'):
        source=PROJECT/('build/android-'+abi)/'compartido'/name;digest=hashlib.sha256(source.read_bytes()).hexdigest();remote='/data/local/tmp/m2-combo-'+digest[:16]
        try:
            device('push',str(source),remote);device('shell','chmod','700',remote);output=device('shell',remote,timeout=40)
            if not output.startswith('PASS '):raise RuntimeError('Falló el contrato nativo.')
            rows.append(dict(name=name,sha256=digest,output=output))
        finally:
            device('shell','rm','-f',remote);device('shell','test','!','-e',remote)
    report=dict(success=True,completed_utc=datetime.now(timezone.utc).isoformat(),abi=abi,model=device('shell','getprop','ro.product.model'),api=device('shell','getprop','ro.build.version.sdk'),
                contracts=rows,temporary_executables_removed=True,uses_lan_server=False,modifies_app=False)
    raw=json.loads(device('shell','run-as','dev.metin2local.portable','cat','files/world-state.json'))
    keys=('combat_combo_stage_mask','combat_combo_render_mask','combat_combo_sync_mask','combat_combo_inputs','combat_combo_motions_sent','combat_attacks_sent')
    if any(raw.get(k)!=0 for k in keys) or raw.get('combat_active') is not False or raw.get('combat_approaching') is not False:raise RuntimeError('El estado de combo de la app no quedó vacío tras Volver.')
    report['app_combo_state_cleared']=True
    (PROJECT/'build/resultado-combo-nativo-android.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report))
if __name__=='__main__':main()
