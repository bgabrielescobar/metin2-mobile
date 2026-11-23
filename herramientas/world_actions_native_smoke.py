"""Run the encrypted world-action fixture on Android, without the LAN server."""
import hashlib,json,subprocess
from datetime import datetime,timezone
from build import PROJECT,sdk_directory
def main():
    adb=sdk_directory(None)/'platform-tools/adb.exe'
    def cmd(*args):return subprocess.run([str(adb),*args],check=True,capture_output=True,text=True,encoding='utf-8',timeout=45).stdout.strip()
    devices=[r.split()[0] for r in cmd('devices').splitlines()[1:] if len(r.split())==2 and r.split()[1]=='device']
    if len(devices)!=1:raise RuntimeError('Se requiere un Android autorizado.')
    def device(*args):return cmd('-s',devices[0],*args)
    abi=device('shell','getprop','ro.product.cpu.abi');name='m2_world_actions_test'
    if abi not in ('arm64-v8a','x86_64'):raise RuntimeError('ABI incompatible.')
    source=PROJECT/('build/android-'+abi)/'compartido'/name;digest=hashlib.sha256(source.read_bytes()).hexdigest();remote='/data/local/tmp/m2-actions-'+digest[:16]
    try:
        device('push',str(source),remote);device('shell','chmod','700',remote);output=device('shell',remote)
        if not output.startswith('PASS '):raise RuntimeError('Falló el contrato nativo de acciones.')
    finally:
        device('shell','rm','-f',remote);device('shell','test','!','-e',remote)
    raw=json.loads(device('shell','run-as','dev.metin2local.portable','cat','files/world-state.json'))
    from world_actions_live_smoke import actions,FLAGS,COUNTS
    state=actions(raw)
    if any(state[k] for k in FLAGS+COUNTS):raise RuntimeError('El estado de acciones no quedó vacío tras Volver.')
    report=dict(success=True,completed_utc=datetime.now(timezone.utc).isoformat(),abi=abi,model=device('shell','getprop','ro.product.model'),api=device('shell','getprop','ro.build.version.sdk'),
                contracts=[dict(name=name,sha256=digest,output=output)],temporary_executables_removed=True,uses_lan_server=False,modifies_app=False,app_actions_state_cleared=True)
    (PROJECT/'build/resultado-acciones-nativo-android.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report))
if __name__=='__main__':main()
