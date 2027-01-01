"""Run shared skill, multitouch and combo fixtures on Android without the LAN server."""
import hashlib,json,subprocess
from datetime import datetime,timezone
from build import PROJECT,sdk_directory
def main():
    adb=sdk_directory(None)/'platform-tools/adb.exe'
    def cmd(*args):return subprocess.run([str(adb),*args],check=True,capture_output=True,text=True,encoding='utf-8',timeout=45).stdout.strip()
    devices=[r.split()[0] for r in cmd('devices').splitlines()[1:] if len(r.split())==2 and r.split()[1]=='device']
    if len(devices)!=1:raise RuntimeError('Se requiere un Android autorizado.')
    def device(*args):return cmd('-s',devices[0],*args)
    abi=device('shell','getprop','ro.product.cpu.abi')
    if abi not in ('arm64-v8a','x86_64'):raise RuntimeError('ABI incompatible.')
    contracts=[]
    for name in ('m2_offensive_client_test','m2_skills_client_test','m2_touch_controls_test','m2_sword_combo_test','m2_combo_client_test'):
        source=PROJECT/('build/android-'+abi)/'compartido'/name;digest=hashlib.sha256(source.read_bytes()).hexdigest();remote='/data/local/tmp/m2-offensive-'+digest[:16]
        try:
            device('push',str(source),remote);device('shell','chmod','700',remote);output=device('shell',remote)
            if not output.startswith('PASS '):raise RuntimeError('Falló el contrato nativo.')
            contracts.append(dict(name=name,sha256=digest,output=output))
        finally:
            device('shell','rm','-f',remote);device('shell','test','!','-e',remote)
    raw=json.loads(device('shell','run-as','dev.metin2local.portable','cat','files/world-state.json'))
    if any(raw.get(k) is not False for k in ('skills_ready','skills_open','skill_pending')) or any(raw.get(k)!=0 for k in ('skill_sent','skill_queued','skill_confirmed','skill_train_queued','skill_draws','skill_cast_ms')):raise RuntimeError('Estado de habilidades sin vaciar tras Volver.')
    from offensive_live_smoke import snapshot
    area=snapshot(raw)
    if any(area.values()) or raw.get('offensive_cooldown_ms'):raise RuntimeError('Offensive state not cleared on logout')
    from touch_controls_live_smoke import controls,FLAGS,COUNTS
    state=controls(raw)
    if any(state[k] for k in FLAGS+COUNTS) or state['stick_axis']!=[0,0] or state['stick_distance']:raise RuntimeError('Estado de controles sin vaciar tras Volver.')
    report=dict(success=True,completed_utc=datetime.now(timezone.utc).isoformat(),abi=abi,model=device('shell','getprop','ro.product.model'),api=device('shell','getprop','ro.build.version.sdk'),
                contracts=contracts,temporary_executables_removed=True,uses_lan_server=False,modifies_app=False,app_controls_state_cleared=True)
    (PROJECT/'build/resultado-giro-nativo-android.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report))
if __name__=='__main__':main()
