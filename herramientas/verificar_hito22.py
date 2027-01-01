"""Bind compiled and, separately, physical skill evidence to the exact APK."""
import argparse,io,json,shutil,unittest
from datetime import datetime,timezone
from skill_assets import PROJECT,sha
MODULES=['tests_skills','tests_touch_controls_live_smoke','tests_world_actions_live_smoke','tests_combo_assets','tests_combo_live_smoke','tests_battle_live_smoke','tests_world_live_smoke','tests_inventory_live_smoke','tests_consumables_live_smoke','test_terrain_materials','tests_terrain_live_smoke']
def need(v,why):
    if not v:raise RuntimeError(why)
def main():
    p=argparse.ArgumentParser();p.add_argument('--solo-compilacion',action='store_true');p.add_argument('--capturas-revisadas',action='store_true');args=p.parse_args()
    read=lambda n:json.loads((PROJECT/'build'/n).read_bytes())
    built=read('resultado-android.json');pc=read('resultado-pc.json');resources=read('resultado-recursos-habilidades.json');combo=read('resultado-recursos-combo.json');elf=read('resultado-python-artefactos.json')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk)
    need(built['success'] and built['apk']['kind']=='original-warrior-skills' and digest==built['apk']['sha256']==resources['apk_sha256']==combo['apk_sha256'],'APK distinto del auditado')
    need(set(built['abis_compiled'])=={'arm64-v8a','x86_64'} and pc['success'] and not pc['deployed'] and pc['pack_adapter_verified'],'Faltan compilaciones')
    need(resources['success'] and resources['original_pack_sources']==34 and resources['files']==14 and '28 armor appearances, 11 clips' in resources['numerical'],'Habilidades originales incompletas')
    need(combo['success'] and combo['numerical']['armor_clips']==80,'Regresión de combo incompleta')
    need(all(elf.get(k) is True for k in ('success','all_loads_16k','dependency_closure','apk_bytes_match')),'Auditoría ELF incompleta')
    need('100% tests passed, 0 tests failed out of 38' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan los 38 contratos')
    stream=io.StringIO();r=unittest.TextTestRunner(stream=stream).run(unittest.TestLoader().loadTestsFromNames(MODULES));need(r.wasSuccessful() and r.testsRun==122,'Falló Python: '+stream.getvalue())
    report=dict(version='0.22.0',status='compiled-awaiting-device',created_utc=datetime.now(timezone.utc).isoformat(),apk_sha256=digest,apk_bytes=apk.stat().st_size,
                shared_contracts=38,python_checks=r.testsRun,pc_compiled=True,pc_deployed=False,android_abis=built['abis_compiled'],resources=resources,combo_regression=combo,
                physical_test_complete=False,limits=['Three standing warrior buffs only; other classes/offensive skills remain pending','Choose doctrine with the original PC/master flow; mobile doctrine quests not yet ported','Original body/weapon motion and UI icons; MSE particles/auras not yet ported','Cooldown countdown is conservative client timing; buffs, SP, stats and learning need server packets','PC and Android have separate frontends over shared components; full gameplay remains pending'])
    if not args.solo_compilacion:
        need(args.capturas_revisadas,'Revisa las siete capturas finales')
        live=read('resultado-world-live-android.json');device=read('resultado-android-dispositivo.json');native=read('resultado-habilidades-nativo-android.json')
        need(live['success'] and digest==live['apk_sha256']==device['apk_sha256'],'Falta probar el APK final en el teléfono')
        need(live['temporary_accounts_characters_indexes_removed'] and live['android_qa_gate_removed'] and all(live['cleanup_results']),'Limpieza QA incompleta')
        need(native['success'] and len(native['contracts'])==4 and native['temporary_executables_removed'] and native['app_controls_state_cleared'] and not native['uses_lan_server'],'Faltan contratos nativos')
        for row in native['contracts']:need(sha(PROJECT/('build/android-'+native['abi'])/'compartido'/row['name'])==row['sha256'],'El ejecutable nativo cambió')
        cases=[];reentries={}
        for key in ('android_target_npc','android_target_enemy'):
            t=live['results'][key]['skills_test'];need(t['ordinary_training_verified'] and t['server_persistence_verified'],'Faltan aprendizaje o persistencia')
            reentries[key]=dict(levels_and_effects=t['reentry'],persisted_buffs=t['persisted_buffs'],aura_removed_on_logout_verified=t['aura_removed_on_logout_verified'])
            ids={c['id'] for c in t['cases']}
            need(set(t['persisted_buffs'])==ids-{4},'Falta comprobar los buffs persistentes')
            if 4 in ids:need(t['aura_removed_on_logout_verified'],'Falta comprobar retirada original de Aura')
            for row in t['reentry']:
                if row['id'] in ids:need(row['level']==1 and ((row['active_ms']==0) if row['id']==4 else (row['active_ms']>0)),'La reentrada no coincide con el servidor')
            for c in t['cases']:
                need(c['original_motion_observed'] and c['weapon_body_synchronized'] and c['body_frame']==c['weapon_frame'] and c['body_frame']>0 and c['server_effect_received'] and c['cooldown_repeat_blocked'] and c['mana_debit_observed']>0 and c['after_stat']>c['before_stat'],'Efecto real no confirmado');cases.append(c)
        need({c['id'] for c in cases}=={3,4,19},'Falta alguna habilidad física')
        captures=[]
        for name in ('habilidades-menu-npc','habilidades-menu-enemy','habilidad-4','habilidad-3','habilidad-19','habilidades-final-npc','habilidades-final-enemy'):
            source=PROJECT/'build/telefono'/('npc-'+name+'.png');need(source.read_bytes().startswith(b'\x89PNG\r\n\x1a\n') and source.stat().st_mtime>=datetime.fromisoformat(live['started_utc']).timestamp(),'Captura antigua o ausente')
            target=PROJECT/'verificacion'/('hito-22-'+name+'.png');shutil.copyfile(source,target);captures.append(dict(file=target.name,sha256=sha(target)))
        report.update(status='verified-warrior-skills',physical_test_complete=True,cleanup_complete=True,physical_cases=cases,physical_reentry=reentries,native=native,captures=captures)
        need(datetime.fromisoformat(native['completed_utc'])>=datetime.fromisoformat(live['completed_utc']),'Contratos nativos anteriores a la prueba LAN')
        evidence=[]
        for name,source in [('world.json',PROJECT/'build/resultado-world-live-android.json'),('native.json',PROJECT/'build/resultado-habilidades-nativo-android.json'),('elf.json',PROJECT/'build/resultado-python-artefactos.json'),('core-tests.log',PROJECT/'build/logs/core-tests.log'),('device.json',PROJECT/'build/resultado-android-dispositivo.json')]:
            target=PROJECT/'verificacion'/('hito-22-'+name);shutil.copyfile(source,target);evidence.append(dict(file=target.name,sha256=sha(target)))
        report['evidence_files']=evidence
    names=['plataformas/android/'+n for n in ('GameResources.cpp','SkillUi.inc','MobileControlsUi.inc','BattleUi.inc','ArmorView.inc','AndroidManifest.xml')]
    names+=['compartido/'+n for n in ('include/m2/net/GameClient.h','include/m2/net/Skills.h','src/GameClient.cpp','src/SkillsClient.inc','src/InventoryClient.inc','src/WorldActionsClient.inc','src/AnimationSet.cpp','include/m2/input/TouchControls.h','src/TouchControls.cpp','tests/skills_client_test.cpp','tests/skill_models_test.cpp','tests/game_client_test.cpp','tests/game_probe.cpp','tests/touch_controls_test.cpp','tests/animation_set_test.cpp','GameClient.cmake','ModelRuntime.cmake')]
    names+=['herramientas/'+n+'.py' for n in ('skill_assets','skills_live_smoke','skills_native_smoke','world_live_smoke','build','verificar_recursos_habilidades','verificar_recursos_combo','verificar_hito22','entregar_hito22',*MODULES)]
    names+=['dependencias/habilidades-guerrero/manifest.json','dependencias/habilidades-guerrero/reglas-publicas.json','HITO-22.md','README.md','ESTADO.md']
    report['source_sha256']={n:sha(PROJECT/n) for n in names}
    dest=PROJECT/'verificacion'/('hito-22-compilacion.json' if args.solo_compilacion else 'hito-22.json');dest.write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(success=True,status=report['status'],apk_sha256=digest,contracts=38,python_checks=r.testsRun,physical_test_complete=report['physical_test_complete'])))
if __name__=='__main__':main()
