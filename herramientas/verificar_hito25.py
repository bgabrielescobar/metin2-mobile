"""Bind compiled and, separately, physical skill evidence to the exact APK."""
import argparse,io,json,shutil,unittest
from datetime import datetime,timezone
from skill_assets import PROJECT,sha
MODULES=['tests_mob_combat','tests_actor_models','tests_target_labels','tests_flat_effects','tests_offensive','tests_skills','tests_touch_controls_live_smoke','tests_world_actions_live_smoke','tests_combo_assets','tests_combo_live_smoke','tests_battle_live_smoke','tests_world_live_smoke','tests_inventory_live_smoke','tests_consumables_live_smoke','test_terrain_materials','tests_terrain_live_smoke']
def need(v,why):
    if not v:raise RuntimeError(why)
def main():
    p=argparse.ArgumentParser();p.add_argument('--solo-compilacion',action='store_true');p.add_argument('--capturas-revisadas',action='store_true');args=p.parse_args()
    read=lambda n:json.loads((PROJECT/'build'/n).read_bytes())
    built=read('resultado-android.json');pc=read('resultado-pc.json');resources=read('resultado-recursos-habilidades.json');combo=read('resultado-recursos-combo.json');elf=read('resultado-python-artefactos.json')
    giro=read('resultado-recursos-giro.json')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk)
    effects=read('resultado-recursos-efectos.json')
    need(effects['success'] and effects['apk_sha256']==digest and effects['files']==6 and effects['original_pack_sources']==12,'Falta auditar los efectos originales')
    mobs=read('resultado-recursos-mobs.json')
    need(mobs['success'] and mobs['apk_sha256']==digest and mobs['clips']==17 and mobs['files']==35 and mobs['original_pack_sources']==57,'Faltan los movimientos originales de mobs')
    need(giro['success'] and giro['apk_sha256']==digest and giro['original_pack_sources']==14 and giro['files']==6 and '28 armor appearances, 12 clips' in giro['numerical'],'Falta auditar Giro de espada')
    need(built['success'] and built['apk']['kind']=='original-mob-combat' and digest==built['apk']['sha256']==resources['apk_sha256']==combo['apk_sha256'],'APK distinto del auditado')
    need(set(built['abis_compiled'])=={'arm64-v8a','x86_64'} and pc['success'] and not pc['deployed'] and pc['pack_adapter_verified'],'Faltan compilaciones')
    need(resources['success'] and resources['original_pack_sources']==34 and resources['files']==14 and '28 armor appearances, 11 clips' in resources['numerical'],'Habilidades originales incompletas')
    need(combo['success'] and combo['numerical']['armor_clips']==80,'Regresión de combo incompleta')
    need(all(elf.get(k) is True for k in ('success','all_loads_16k','dependency_closure','apk_bytes_match')),'Auditoría ELF incompleta')
    need('100% tests passed, 0 tests failed out of 43' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan los 43 contratos')
    stream=io.StringIO();r=unittest.TextTestRunner(stream=stream).run(unittest.TestLoader().loadTestsFromNames(MODULES));need(r.wasSuccessful() and r.testsRun==156,'Falló Python: '+stream.getvalue())
    report=dict(version='0.25.0',status='compiled-awaiting-device',created_utc=datetime.now(timezone.utc).isoformat(),apk_sha256=digest,apk_bytes=apk.stat().st_size,
                shared_contracts=43,python_checks=r.testsRun,pc_compiled=True,pc_deployed=False,android_abis=built['abis_compiled'],resources=resources,offensive_resources=giro,combo_regression=combo,
                physical_test_complete=False,mob_resources=mobs,effect_resources=effects,limits=['Dog/wolf catalog basic combat only; advanced mob skills, knockdowns and other races remain pending','96 simultaneously rendered actors, conservative frustum culling and 10 percent residency bias; authoritative DELETE still removes actors','Two original palbang_spin MSE emitters; palbang_sword MSE and other effect types remain pending','Three standing warrior buffs and corporal palbang circular event; other offensive skills/classes remain pending','Choose doctrine with the original PC/master flow; mobile doctrine quests not yet ported','Original palbang Event02 circle only; weapon sweep, sword MSE particles and client pushing remain pending','Cooldown countdown is conservative client timing; buffs, SP, stats and learning need server packets','PC and Android have separate frontends over shared components; full gameplay remains pending'])
    if not args.solo_compilacion:
        need(args.capturas_revisadas,'Revisa las cinco capturas finales')
        live=read('resultado-world-live-android.json');device=read('resultado-android-dispositivo.json');native=read('resultado-mobs-nativo-android.json')
        need(live['success'] and digest==live['apk_sha256']==device['apk_sha256'],'Falta probar el APK final en el teléfono')
        need(live['temporary_accounts_characters_indexes_removed'] and live['android_qa_gate_removed'] and all(live['cleanup_results']),'Limpieza QA incompleta')
        need(native['success'] and len(native['contracts'])==9 and native['temporary_executables_removed'] and native['app_controls_state_cleared'] and not native['uses_lan_server'],'Faltan contratos nativos')
        for row in native['contracts']:need(sha(PROJECT/('build/android-'+native['abi'])/'compartido'/row['name'])==row['sha256'],'El ejecutable nativo cambió')
        self_test=live['results']['android_target_npc']['skills_test']
        need(self_test['ordinary_training_verified'] and self_test['server_persistence_verified'] and self_test['aura_removed_on_logout_verified'],'Regresión de habilidades personales incompleta')
        cases=self_test['cases'];need({c['id'] for c in cases}=={3,4},'Faltan Aura/Berserk')
        for c in cases:need(c['server_effect_received'] and c['weapon_body_synchronized'] and c['after_stat']>c['before_stat'],'Falló una habilidad personal')
        spin=live['results']['android_target_enemy']['offensive_test']
        need(all(spin.get(k) is True for k in ('ordinary_training_verified','original_motion_observed','weapon_body_synchronized','real_server_damage_observed','no_basic_attacks','cooldown_repeat_blocked','server_persistence_verified')),'Falta la prueba física de Giro')
        f=spin['final'];need(f['offensive_level']==1 and f['offensive_hits_sent']>0 and f['offensive_hits_queued']==f['offensive_hits_sent'] and 1<=f['offensive_latest_victims']<=12 and f['offensive_motions_sent']==f['offensive_casts_sent'] and f['offensive_positive_damage_events']>0 and f['offensive_synced_draws']>0,'Giro físico incompleto')
        need(spin['reentry_level']==1 and spin['reentry_points']==3,'El aprendizaje de Giro no se conservó')
        mob=live['results']['android_target_enemy']['mob_combat_test']
        need(all(mob.get(k) is True for k in ('real_mob_attack_received','original_mob_attack_drawn','real_incoming_damage','original_death_pose_drawn','attack_capture')),'Falta comprobar la pelea real de mobs')
        mf=mob['final'];need(mf['actor_attack_events']>0 and mf['enemy_attack_draws']>0 and mf['combat_own_damage_packets']>0 and mf['enemy_dead_draws']>0,'Faltan ataques/daño/muerte de mobs')
        need(native['app_mob_state_cleared'],'Falta limpiar el estado de mobs')
        report['physical_mobs']=mob
        fx=live['results']['android_target_enemy']['flat_effect_test']
        need(all(fx.get(k) is True for k in ('original_rings_verified','original_textures_verified','original_curves_verified','body_frame_synchronized','effect_ended')) and fx['spin_effect_mask']==3 and fx['spin_effect_synced']==fx['spin_effect_draws']>0 and fx['spin_effect_manifest_sha256']==effects['manifest_sha256'],'Falta comprobar los anillos originales')
        need(native['app_effect_state_cleared'] and native['temporary_effect_fixture_removed'] and native['fixture_sha256']==sha(PROJECT/'dependencias/efectos-giro/spin.m2effect'),'Efectos nativos incompletos')
        report['physical_effects']=fx
        reentries=dict(personal=self_test['reentry'],offensive_level=spin['reentry_level'],offensive_points=spin['reentry_points'])
        captures=[]
        for name in ('habilidades-final-npc','giro-animacion','giro-impacto','mobs-ataque','mobs-final'):
            source=PROJECT/'build/telefono'/('npc-'+name+'.png');need(source.read_bytes().startswith(b'\x89PNG\r\n\x1a\n') and source.stat().st_mtime>=datetime.fromisoformat(live['started_utc']).timestamp(),'Captura antigua o ausente')
            target=PROJECT/'verificacion'/('hito-25-'+name+'.png');shutil.copyfile(source,target);captures.append(dict(file=target.name,sha256=sha(target)))
        report.update(status='verified-mob-combat',physical_test_complete=True,cleanup_complete=True,physical_cases=cases,physical_offensive=spin,physical_reentry=reentries,native=native,captures=captures)
        need(datetime.fromisoformat(native['completed_utc'])>=datetime.fromisoformat(live['completed_utc']),'Contratos nativos anteriores a la prueba LAN')
        evidence=[]
        for name,source in [('world.json',PROJECT/'build/resultado-world-live-android.json'),('native.json',PROJECT/'build/resultado-mobs-nativo-android.json'),('elf.json',PROJECT/'build/resultado-python-artefactos.json'),('core-tests.log',PROJECT/'build/logs/core-tests.log'),('device.json',PROJECT/'build/resultado-android-dispositivo.json')]:
            target=PROJECT/'verificacion'/('hito-25-'+name);shutil.copyfile(source,target);evidence.append(dict(file=target.name,sha256=sha(target)))
        report['evidence_files']=evidence
    names=['plataformas/android/'+n for n in ('GameResources.cpp','SkillUi.inc','MobileControlsUi.inc','BattleUi.inc','ArmorView.inc','AndroidManifest.xml')]
    names+=['compartido/'+n for n in ('include/m2/net/GameClient.h','include/m2/net/Skills.h','src/GameClient.cpp','src/SkillsClient.inc','src/InventoryClient.inc','src/WorldActionsClient.inc','src/AnimationSet.cpp','include/m2/input/TouchControls.h','src/TouchControls.cpp','tests/skills_client_test.cpp','tests/skill_models_test.cpp','tests/game_client_test.cpp','tests/game_probe.cpp','tests/touch_controls_test.cpp','tests/animation_set_test.cpp','GameClient.cmake','ModelRuntime.cmake')]
    names+=['herramientas/'+n+'.py' for n in ('skill_assets','skills_live_smoke','skills_native_smoke','world_live_smoke','build','verificar_recursos_habilidades','verificar_recursos_combo','verificar_hito25','entregar_hito25',*MODULES)]
    names+=['plataformas/android/OffensiveUi.inc','compartido/include/m2/net/OffensiveSkill.h','compartido/src/OffensiveSkillClient.inc','compartido/tests/offensive_client_test.cpp','dependencias/giros-android/manifest.json','dependencias/giros-android/reglas-publicas.json']
    names+=['herramientas/'+n+'.py' for n in ('offensive_assets','offensive_live_smoke','offensive_native_smoke','verificar_recursos_giro')]
    names+=['dependencias/habilidades-guerrero/manifest.json','dependencias/habilidades-guerrero/reglas-publicas.json','HITO-25.md','README.md','ESTADO.md']
    names+=['compartido/'+n for n in ('include/m2/effects/FlatEffect.h','src/FlatEffect.cpp','tests/flat_effect_test.cpp','Effects.cmake','CMakeLists.txt')]
    names+=['plataformas/android/'+n for n in ('EffectView.h','EffectView.cpp','EffectGlState.h','EffectUi.inc','CMakeLists.txt')]
    names+=['herramientas/'+n+'.py' for n in ('flat_effect_assets','flat_effect_live_smoke','flat_effect_native_smoke','verificar_recursos_efectos')]
    names+=['dependencias/efectos-giro/manifest.json']
    names+=['compartido/'+n for n in ('include/m2/model/ActorMotion.h','src/ActorMotion.cpp','tests/actor_motion_test.cpp','include/m2/world/ActorPicking.h','src/ActorPicking.cpp','tests/actor_picking_test.cpp')]
    names+=['plataformas/android/'+n for n in ('ActorView.h','ActorView.cpp','CharacterView.h','CharacterView.cpp')]
    names+=['herramientas/'+n+'.py' for n in ('actor_models','actor_converter10/export_actors','mob_combat_live_smoke','mob_combat_native_smoke','verificar_recursos_mobs','target_labels','export_actor_bundle','export_android_assets')]
    names+=['datos/target-labels-es.json','dependencias/actores-combate/manifest.json']
    report['source_sha256']={n:sha(PROJECT/n) for n in names}
    dest=PROJECT/'verificacion'/('hito-25-compilacion.json' if args.solo_compilacion else 'hito-25.json');dest.write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(success=True,status=report['status'],apk_sha256=digest,contracts=43,python_checks=r.testsRun,physical_test_complete=report['physical_test_complete'])))
if __name__=='__main__':main()
