"""Bind original HUD art, server observations and cleanup to the tested APK."""
import argparse,json,re,subprocess,zipfile
from datetime import datetime,timezone
from verificar_hito41 import PROJECT,GAME,sha,read,need
from build import sdk_directory


def cleaned(report):
    return (report.get('cleanup_results')==[True,True] and report.get('android_qa_gate_removed') is True
            and report.get('temporary_accounts_characters_indexes_removed') is True
            and len(report.get('qa_accounts',[]))==2 and all(a.get('removed') for a in report['qa_accounts']))


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--capturas-revisadas',action='store_true');args=parser.parse_args()
    need(args.capturas_revisadas,'Revisar las capturas actuales antes de cerrar el hito.')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk)
    build=read('build/resultado-android.json');core=read('build/resultado-core.json');pc=read('build/resultado-pc.json')
    need(build.get('success') and build['apk']['sha256']==digest and build['abis_compiled']==['arm64-v8a','x86_64'],'Falta compilación Android actual.')
    need(core.get('success') and core.get('tests_passed') and pc.get('success') and pc.get('pack_adapter_verified') and pc.get('deployed') is False,'Falta PC/núcleo.')
    need('100% tests passed, 0 tests failed out of 70' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan los 70 contratos.')
    log=(PROJECT/'build/hito43/python-tests-final.log').read_text(encoding='utf-8');count=re.search(r'Ran (\d+) tests',log)
    need(count and int(count.group(1))>=411 and re.search(r'^OK \(skipped=1\)\s*$',log,re.M),'Falta suite Python actual.')
    physical={};captures=[]
    for mode in ('potions','combat'):
        report=read('build/hito43-hud-'+mode+'.json')
        need(report.get('success') and report.get('apk_sha256')==digest and cleaned(report),'Falta HUD/limpieza: '+mode)
        for key in ('android_actor_npc','android_actor_enemy'):
            result=report['results'][key];test=result['hud_test']
            need(all(test.get(k) is True for k in ('values_match_server_points','geometry_inside_surface','geometry_inside_safe_area','touch_did_not_move','reset_verified')),'Falta estado/entrada del HUD: '+mode+'/'+key)
            need(test['samples'] and all(s['hud_revision']>0 and s['hud_draws']>0 for s in test['samples']),'Faltan muestras dibujadas.')
            need(result['actor_test']['session_cleared_after_back'] and result['target_test']['session_cleared_after_back'],'Sesión anterior retenida.')
        physical[mode]=report
    healing=physical['potions']['results']['android_actor_npc']
    need(healing['hud_test'].get('real_hp_sp_healing_verified') and all(healing['consumables_test'].get(k) is True for k in ('red_potion_consumed','blue_potion_consumed','hp_sp_recovery_verified','server_inventory_persistence_verified')),'Falta curación real y persistencia.')
    combat=physical['combat']['results']['android_actor_enemy']
    need(combat['hud_test'].get('real_experience_gain_verified') and combat['hud_test'].get('real_death_zero_hp_verified'),'Falta EXP o muerte real en el HUD.')
    cycle=combat['life_loot_test']
    need(all(cycle.get(k) is True for k in ('ground_draw_verified','ground_visual_delete_verified','ui_pickup_verified','paired_receipt_verified','death_packet_verified','early_request_kept_dead','reentry_verified','revival_confirmed')),'Falta ciclo de objetos/muerte/reentrada.')
    expected={'potions':['hud-potions-npc-initial','hud-potions-chest','hud-potions-hp','hud-potions-sp','hud-potions-full','hud-potions-enemy-initial'],
              'combat':['hud-combat-npc-initial','hud-combat-enemy-initial','ciclo-suelo','ciclo-panel','ciclo-recogido','ciclo-muerte','ciclo-revivido','ciclo-reentrada']}
    for mode,phases in expected.items():
        started=datetime.fromisoformat(physical[mode]['started_utc']).timestamp()
        for phase in phases:
            path=PROJECT/'verificacion/evidencia-hito-43'/(mode+'-npc-'+phase+'.png')
            need(path.is_file() and path.stat().st_mtime>=started and path.read_bytes().startswith(b'\x89PNG\r\n\x1a\n'),'Captura ausente o antigua: '+path.name)
            captures.append(dict(file=path.relative_to(PROJECT).as_posix(),sha256=sha(path)))
    attempts=[]
    for path in sorted((PROJECT/'build').glob('hito43-hud-*-antes-*.json')):
        report=read(path.relative_to(PROJECT));need(cleaned(report),'Falta limpieza de un intento previo.')
        attempts.append(dict(file=path.relative_to(PROJECT).as_posix(),sha256=sha(path),report=report))
    native=read('build/resultado-hud-nativo-android.json')
    need(native.get('success') and len(native['contracts'])==22 and native['completed_utc']>=build['completed_utc']
         and native.get('temporary_hud_executables_removed') and native.get('app_hud_state_cleared'),'Faltan contratos nativos actuales.')
    for row in native['contracts']:need(sha(PROJECT/('build/android-'+native['abi'])/'compartido'/row['name'])==row['sha256'],'Contrato nativo distinto: '+row['name'])
    lifecycle=read('build/resultado-actividad-recreada.json');device=read('build/resultado-android-dispositivo.json')
    need(lifecycle.get('success') and lifecycle['apk_sha256']==digest and lifecycle['recreations']==3 and lifecycle['same_process']
         and device.get('success') and device['apk_sha256']==digest and device['pc_android_resource_hashes_match'],'Falta arranque/recreación actual.')
    elf=read('build/resultado-python-artefactos.json');audit=read('build/resultado-recursos-mobs.json')
    need(elf.get('success') and elf.get('apk_bytes_match') and sum(len(v) for v in elf['libraries'].values())==116,'Falta auditoría ELF.')
    need(audit.get('success') and audit['apk_sha256']==digest and audit['models']==10 and audit['clips']==38,'Falta procedencia de modelos.')
    original=['d:/ymir work/ui/game/taskbar/'+n+'.sub' for n in ('gauge','exp_gauge','exp_gauge_point')]
    original+=['d:/ymir work/ui/pattern/'+role+'gauge/0'+str(i)+'.tga' for role in ('hp','sp','st') for i in range(1,8)]
    original+=['d:/ymir work/ui/TaskBar.tga']
    resources=read('build/telefono/recursos.json');loaded={r['entry']:r for r in resources['resources']};provenance={}
    need(resources.get('resources_loaded') and not resources.get('error'),'Faltan recursos de pantalla.')
    for entry in original:
        path=GAME/'client/assets/ETC'/entry.removeprefix('d:/')
        need(entry in loaded and loaded[entry]['pack']=='ETC.pck' and loaded[entry]['resource_sha256']==sha(path),'Recurso HUD distinto del original: '+entry)
        provenance[path.relative_to(GAME).as_posix()]=sha(path)
    for name in ('client/assets/root/uitaskbar.py','client/assets/uiscript/uiscript/taskbar.py'):
        provenance[name]=sha(GAME/name)
    prior=PROJECT/'entregas/hito-42/Metin2-Android-0.42.0.apk'
    need(sha(prior)=='8b09db61022e57b03204e82a6d9d2d1f686446d15d89eca2f68dbcb433ac76d5','Cambió la entrega anterior.')
    with zipfile.ZipFile(prior) as old,zipfile.ZipFile(apk) as current:
        old_assets={n for n in old.namelist() if n.startswith('assets/')};new_assets={n for n in current.namelist() if n.startswith('assets/')}
        need(len(old_assets)==1549 and new_assets-old_assets=={'assets/player-hud-es.json'} and not old_assets-new_assets,'Cambió el conjunto de recursos.')
        for name in old_assets:need(old.read(name)==current.read(name),'Cambió un recurso anterior: '+name)
        need(current.read('assets/player-hud-es.json')==(PROJECT/'python/player_hud_es.json').read_bytes(),'Etiquetas distintas del fuente.')
    screen=read('build/hito43/pantalla-instalacion.json')
    need(screen.get('restored') and screen['previous']==screen['current']=='0','Ajuste de pantalla sin restaurar.')
    adb=sdk_directory(None)/'platform-tools/adb.exe'
    def command(*parts):
        result=subprocess.run([str(adb),'-s','R5CY93RPZVD',*parts],capture_output=True,timeout=30)
        need(result.returncode==0,'No se pudo comprobar el estado final del teléfono.');return result.stdout.strip()
    command('shell',"run-as dev.metin2local.portable sh -c 'test ! -e files/enable-auth-qa'")
    need(command('shell','settings','get','global','stay_on_while_plugged_in')==b'0','Ajuste de pantalla distinto del original.')
    sources={p.relative_to(PROJECT).as_posix():sha(p) for directory in ('compartido','plataformas','herramientas','python') for p in (PROJECT/directory).rglob('*') if p.is_file() and '__pycache__' not in p.parts and p.suffix not in ('.pyc','.exe','.dll','.obj','.log')}
    proof=dict(success=True,status='verified-original-player-hud',version='0.43.0',version_code=45,created_utc=datetime.now(timezone.utc).isoformat(),apk_sha256=digest,apk_bytes=apk.stat().st_size,
        shared_contracts=70,python_checks=int(count.group(1)),python_skipped=1,physical=physical,previous_attempts=attempts,captures=captures,native=native,lifecycle=lifecycle,device=device,elf=elf,audit=audit,
        original_hud_source_sha256=provenance,preserved_asset_files=len(old_assets),added_assets=['assets/player-hud-es.json'],screen_setting=screen,cleanup_complete=True,source_sha256=sources,server_code_deployed=False,pc_deployed=False,
        limitations=['Physical ARM64 verification on Samsung; x86_64 is compiled and audited.','Level 1000 and unsigned EXP are covered by CPU contracts; no physical level-up is claimed.','Character statistics window, other classes/maps and remaining systems are pending.'])
    (PROJECT/'verificacion/hito-43.json').write_text(json.dumps(proof,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(success=True,version=proof['version'],apk_sha256=digest,shared_contracts=70,python_checks=proof['python_checks'],captures=len(captures))))
if __name__=='__main__':main()
