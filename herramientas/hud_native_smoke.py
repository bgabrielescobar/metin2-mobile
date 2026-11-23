"""Run HUD math and encrypted point-feed contracts on the owned Android."""
import hashlib,json,subprocess
from datetime import datetime,timezone
import dynamic_shadow_native_smoke as graphics
import combat_native_smoke as combat
from build import PROJECT,sdk_directory


def main():
    graphics.main();combat.main()
    report=json.loads((PROJECT/'build/resultado-sombras-dinamicas-nativo-android.json').read_bytes())
    combat_report=json.loads((PROJECT/'build/resultado-combate-nativo-android.json').read_bytes())
    report['contracts'].append(dict(name='m2_combat_client_test',sha256=combat_report['executable_sha256'],output=combat_report['output']))
    adb=sdk_directory(None)/'platform-tools/adb.exe'
    def cmd(*parts):return subprocess.run([str(adb),*parts],capture_output=True,text=True,encoding='utf-8',check=True,timeout=90).stdout.strip()
    devices=[line.split()[0] for line in cmd('devices').splitlines()[1:] if len(line.split())==2 and line.split()[1]=='device']
    if len(devices)!=1:raise RuntimeError('Se requiere un único Android autorizado.')
    def device(*parts):return cmd('-s',devices[0],*parts)
    for name in ('m2_player_hud_test','m2_game_client_test'):
        source=PROJECT/('build/android-'+report['abi'])/'compartido'/name;digest=hashlib.sha256(source.read_bytes()).hexdigest();remote='/data/local/tmp/m2-hud-'+digest[:16]
        try:
            device('push',str(source),remote);device('shell','chmod','700',remote);output=device('shell',remote)
            if not output.startswith('PASS '):raise RuntimeError('Falló el contrato HUD nativo: '+name)
            report['contracts'].append(dict(name=name,sha256=digest,output=output))
        finally:device('shell','rm','-f',remote);device('shell','test','!','-e',remote)
    raw=json.loads(device('shell','run-as','dev.metin2local.portable','cat','files/world-state.json'))
    if raw.get('hud_ready') is not False or any(raw.get(k)!=0 for k in ('hud_revision','hud_draws','hud_level','hud_hp','hud_max_hp','hud_sp','hud_max_sp','hud_exp','hud_next_exp')) or raw.get('hud_exp_orbs')!=[0,0,0,0]:raise RuntimeError('El HUD retiene una sesión anterior.')
    report.update(success=True,completed_utc=datetime.now(timezone.utc).isoformat(),temporary_hud_executables_removed=True,app_hud_state_cleared=True)
    (PROJECT/'build/resultado-hud-nativo-android.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(success=True,contracts=len(report['contracts']),app_hud_state_cleared=True)))
if __name__=='__main__':main()
