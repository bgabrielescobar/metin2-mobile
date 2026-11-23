"""Bind the finishing-hit fix and real per-species combat to the tested APK."""
import argparse,json,re,subprocess,zipfile
from datetime import datetime,timezone
from verificar_hito41 import PROJECT,sha,read,need
from build import sdk_directory


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--capturas-revisadas',action='store_true');args=parser.parse_args()
    need(args.capturas_revisadas,'Revisar las capturas antes de cerrar el hito.')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk)
    build=read('build/resultado-android.json');core=read('build/resultado-core.json');pc=read('build/resultado-pc.json')
    need(build['success'] and build['apk']['sha256']==digest and build['abis_compiled']==['arm64-v8a','x86_64'],'Falta compilación Android actual.')
    need(core.get('success') and core.get('tests_passed') and pc.get('success') and pc.get('pack_adapter_verified') and pc.get('deployed') is False,'Falta PC/núcleo.')
    need('100% tests passed, 0 tests failed out of 69' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan los 69 contratos.')
    log=(PROJECT/'build/hito42/python-tests-final.log').read_text(encoding='utf-8');count=re.search(r'Ran (\d+) tests',log)
    need(count and int(count.group(1))>=408 and re.search(r'^OK(?: \(skipped=\d+\))?\s*$',log,re.M),'Falta suite Python actual.')
    def cleaned(report):
        return report.get('cleanup_results')==[True,True] and report.get('android_qa_gate_removed') and report.get('temporary_accounts_characters_indexes_removed')
    physical={};captures=[]
    for family,key in (('boar','wild_boar'),('bear','bear'),('tiger','tiger')):
        report=read('build/hito42-'+family+'.json')
        need(report.get('success') and report.get('apk_sha256')==digest and cleaned(report),'Falta combate/limpieza: '+family)
        test=report['results']['android_actor_enemy']['species_combat_test']
        need(test['key']==key and all(test.get(k) is True for k in ('selected_model_verified','original_attack_rendered','original_damage_rendered','original_death_rendered','incoming_server_damage','outgoing_server_damage','death_from_server')),'Falta ciclo real de '+family)
        need(test['cold_health_reserve']==60000 and test['selected_enemy_deaths']>=1 and test['target_damage_packets']>=1 and test['own_damage_packets']>=1,'Falta evidencia de servidor: '+family)
        if family=='tiger':need(test.get('cold_strength')==120,'Falta identificar el perfil de fuerza QA del tigre.')
        need(test['lowest_target_hp']<test['initial_target_hp'] and min(r['own_hp'] for r in test['trace'])<max(r['own_hp'] for r in test['trace']),'Falta descenso real de ambas vidas: '+family)
        need(sum(test['draws'].get(k,0) for k in ('attack','attack2'))>0 and test['draws'].get('damage',0)>0 and test['draws'].get('dead',0)>0,'Faltan clips dibujados: '+family)
        need(report['results']['android_actor_enemy']['actor_test']['session_cleared_after_back'] and report['results']['android_actor_enemy']['target_test']['session_cleared_after_back'],'Estado retenido: '+family)
        need(set(test['capture_phases'])=={'attack','damage','dead'},'Faltan capturas de fase: '+family)
        started=datetime.fromisoformat(report['started_utc']).timestamp()
        for phase in ('before',*test['capture_phases']):
            path=PROJECT/'verificacion/evidencia-hito-42'/('npc-species-'+family+'-'+phase+'.png')
            need(path.is_file() and path.stat().st_mtime>=started and path.read_bytes().startswith(b'\x89PNG\r\n\x1a\n'),'Captura ausente o anterior a la prueba: '+path.name)
            captures.append(dict(file=path.relative_to(PROJECT).as_posix(),sha256=sha(path)))
        physical[family]=report
    need(any(r['results']['android_actor_enemy']['species_combat_test']['attack_transmitted_after_zero_percent'] for r in physical.values()),'Falta un ataque transmitido desde 0 % en el teléfono.')
    regression=read('build/resultado-world-live-android.json')
    need(regression.get('success') and regression.get('apk_sha256')==digest and cleaned(regression),'Falta regresión/limpieza normal.')
    cycle=regression['results']['android_actor_enemy']['life_loot_test']
    need(all(cycle.get(k) is True for k in ('ground_draw_verified','ground_visual_delete_verified','ui_pickup_verified','paired_receipt_verified','death_packet_verified','reentry_verified','revival_confirmed')),'Falta ciclo normal de objetos/muerte/reentrada.')
    for phase in ('recogido','muerte','revivido','reentrada'):
        path=PROJECT/'verificacion/evidencia-hito-42'/('normal-'+phase+'.png')
        need(path.is_file() and path.stat().st_mtime>=datetime.fromisoformat(regression['started_utc']).timestamp(),'Captura de regresión ausente o antigua: '+phase)
        captures.append(dict(file=path.relative_to(PROJECT).as_posix(),sha256=sha(path)))
    attempts=[]
    prior_paths=[PROJECT/'build/hito42-boar-primer-intento.json',*sorted((PROJECT/'build').glob('hito42-*-antes-*.json'))]
    for path in prior_paths:
        name=path.relative_to(PROJECT).as_posix()
        report=read(name);need(cleaned(report),'Falta limpieza de un intento previo.');attempts.append(dict(file=name,sha256=sha(PROJECT/name),error=report['error_code'],report=report))
    native=read('build/resultado-sombras-dinamicas-nativo-android.json')
    need(native.get('success') and len(native['contracts'])==19 and native['completed_utc']>=build['completed_utc'],'Faltan contratos nativos actuales.')
    for row in native['contracts']:need(sha(PROJECT/('build/android-'+native['abi'])/'compartido'/row['name'])==row['sha256'],'Contrato nativo distinto: '+row['name'])
    native_combat=read('build/resultado-combate-nativo-android.json')
    need(native_combat.get('success') and native_combat.get('temporary_executable_removed') and native_combat['completed_utc']>=build['completed_utc'] and native_combat['abi']==native['abi'],'Falta contrato cifrado en Android.')
    need(sha(PROJECT/('build/android-'+native_combat['abi'])/'compartido/m2_combat_client_test')==native_combat['executable_sha256'],'El contrato de remate nativo no corresponde a la compilación.')
    lifecycle=read('build/resultado-actividad-recreada.json');device=read('build/resultado-android-dispositivo.json')
    need(lifecycle.get('success') and lifecycle['apk_sha256']==digest and lifecycle['recreations']==3 and device.get('success') and device['apk_sha256']==digest,'Falta arranque/recreación actual.')
    elf=read('build/resultado-python-artefactos.json');audit=read('build/resultado-recursos-mobs.json')
    need(elf.get('success') and elf.get('apk_bytes_match') and sum(len(v) for v in elf['libraries'].values())==116,'Falta auditoría ELF.')
    need(audit.get('success') and audit['apk_sha256']==digest and audit['models']==10 and audit['clips']==38,'Falta procedencia de modelos.')
    prior=PROJECT/'entregas/hito-41/Metin2-Android-0.41.0.apk';need(sha(prior)=='5588a5eaa54f078775a34ce9ff4b913d8a29fe0b942d6e0be3981f1f8fac8352','Cambió la entrega anterior.')
    preserved=0
    with zipfile.ZipFile(prior) as old,zipfile.ZipFile(apk) as current:
        old_assets={n for n in old.namelist() if n.startswith('assets/')};new_assets={n for n in current.namelist() if n.startswith('assets/')}
        need(old_assets==new_assets,'Cambió el conjunto de recursos.')
        for name in old_assets:need(old.read(name)==current.read(name),'Cambió un recurso: '+name);preserved+=1
    adb=sdk_directory(None)/'platform-tools/adb.exe'
    result=subprocess.run([str(adb),'-s','R5CY93RPZVD','shell',"run-as dev.metin2local.portable sh -c 'test ! -e files/enable-auth-qa'"],capture_output=True,timeout=30)
    need(result.returncode==0,'La puerta QA debe quedar retirada.')
    sources={p.relative_to(PROJECT).as_posix():sha(p) for directory in ('compartido','plataformas','herramientas','python') for p in (PROJECT/directory).rglob('*') if p.is_file() and '__pycache__' not in p.parts and p.suffix not in ('.pyc','.exe','.dll','.obj','.log')}
    proof=dict(success=True,status='verified-species-combat-and-finishing-hit',version='0.42.0',version_code=44,created_utc=datetime.now(timezone.utc).isoformat(),apk_sha256=digest,apk_bytes=apk.stat().st_size,
        shared_contracts=69,python_checks=int(count.group(1)),python_skipped=1,models=10,clips=38,physical=physical,regression=regression,previous_attempts=attempts,captures=captures,
        native=native,native_combat=native_combat,lifecycle=lifecycle,device=device,elf=elf,audit=audit,preserved_asset_files=preserved,cleanup_complete=True,source_sha256=sources,server_code_deployed=False,pc_deployed=False,
        limitations=['Per-species combat uses owned cold level-5 QA players with a 60000-point health reserve; tiger QA also has strength 120. It is not a balance test.','The ordinary level-one life/loot regression is verified separately.','Other models, classes, maps and remaining game systems are pending.','Physical verification is ARM64 on Samsung; x86_64 is compiled and audited.'])
    (PROJECT/'verificacion/hito-42.json').write_text(json.dumps(proof,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(success=True,version=proof['version'],apk_sha256=digest,shared_contracts=69,python_checks=proof['python_checks'])))
if __name__=='__main__':main()
