"""Nine device contracts and a cleared mob presentation state after logout."""
import hashlib,json,subprocess
from datetime import datetime,timezone
import flat_effect_native_smoke as effects
from build import PROJECT,sdk_directory

def main():
    effects.main();report=json.loads((PROJECT/'build/resultado-efectos-nativo-android.json').read_bytes())
    adb=sdk_directory(None)/'platform-tools/adb.exe'
    def cmd(*args):return subprocess.run([str(adb),*args],check=True,capture_output=True,text=True,encoding='utf-8',timeout=90).stdout.strip()
    devices=[r.split()[0] for r in cmd('devices').splitlines()[1:] if len(r.split())==2 and r.split()[1]=='device']
    if len(devices)!=1:raise RuntimeError('Se requiere un Android autorizado')
    def device(*args):return cmd('-s',devices[0],*args)
    for name in ('m2_actor_motion_test','m2_actor_picking_test','m2_game_client_test'):
        source=PROJECT/('build/android-'+report['abi'])/'compartido'/name;digest=hashlib.sha256(source.read_bytes()).hexdigest();remote='/data/local/tmp/m2-mob-'+digest[:16]
        try:
            device('push',str(source),remote);device('shell','chmod','700',remote);output=device('shell',remote)
            if not output.startswith('PASS '):raise RuntimeError('Falló el contrato de mobs '+name)
            report['contracts'].append(dict(name=name,sha256=digest,output=output))
        finally:
            device('shell','rm','-f',remote);device('shell','test','!','-e',remote)
    raw=json.loads(device('shell','run-as','dev.metin2local.portable','cat','files/world-state.json'))
    keys=('actor_attack_events','actor_hit_events','actor_death_events','enemy_attack_draws','enemy_damage_draws','enemy_dead_draws','enemy_attacking_visible','enemy_hurt_visible','enemy_dead_visible')
    if any(raw.get(k)!=0 for k in keys):raise RuntimeError('Estado de mobs sin vaciar tras salir')
    report.update(completed_utc=datetime.now(timezone.utc).isoformat(),app_mob_state_cleared=True)
    (PROJECT/'build/resultado-mobs-nativo-android.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(success=True,contracts=len(report['contracts']),app_mob_state_cleared=True)))
if __name__=='__main__':main()
