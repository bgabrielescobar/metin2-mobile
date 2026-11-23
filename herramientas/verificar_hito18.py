"""Freeze the exact APK, native/shared contracts and physical melee evidence."""
import argparse,hashlib,io,json,shutil,unittest
from datetime import datetime,timezone
from battle_assets import PROJECT,root,files,sha

def need(ok,why):
    if not ok:raise RuntimeError(why)

def main():
    p=argparse.ArgumentParser();p.add_argument('--capturas-revisadas',action='store_true');args=p.parse_args()
    need(args.capturas_revisadas,'Revisa las cuatro capturas del combate.')
    read=lambda n:json.loads((PROJECT/'build'/n).read_bytes())
    built=read('resultado-android.json');device=read('resultado-android-dispositivo.json');live=read('resultado-world-live-android.json')
    native=read('resultado-combate-nativo-android.json');resources=read('resultado-recursos-combate.json');elf=read('resultado-python-artefactos.json');pc=read('resultado-pc.json')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk)
    need(built['success'] and built['apk']['kind']=='original-basic-melee' and built['apk']['sha256']==device['apk_sha256']==live['apk_sha256']==resources['apk_sha256']==digest,'APK distinto entre compilación y pruebas.')
    need(device['success'] and device['device_run_verified'] and device['original_buttons_verified'] and device['native_ime_verified'] and device['pause_resume_verified'],'Falta la prueba general del teléfono.')
    need(live['success'] and live['cleanup_results']==[True,True] and live['temporary_accounts_characters_indexes_removed'] and live['android_qa_gate_removed'],'Prueba o limpieza incompleta.')
    t=live['results']['android_target_enemy']['combat_test']
    need(all(t.get(k) is True for k in ('single_press_single_attack','original_sword_animation_rendered','weapon_body_frames_synchronized','real_target_damage_received','hp_change_from_server','reentry_verified')),'Falta evidencia física de ataque/equipo.')
    need(t['attacks_sent']==1 and t['target_damage_packets']>=1 and t['own_damage_packets']>=1 and t['attack_draws']>0 and t['initial_target_hp']==100 and t['final_target_hp']==36,'El combate no demuestra el resultado declarado.')
    need(native['success'] and native['scenarios']==3 and native['temporary_executable_removed'] and sha(PROJECT/'build/android-arm64-v8a/compartido/m2_combat_client_test')==native['executable_sha256'],'Contrato Android distinto.')
    need(resources['success'] and resources['original_pack_sources']==12 and resources['numerical']['armor_clips']==32,'Recursos originales incompletos.')
    need(all(elf.get(k) is True for k in ('success','all_loads_16k','dependency_closure','apk_bytes_match')),'Auditoría ELF incompleta.')
    need(pc['success'] and pc['deployed'] is False and pc['pack_adapter_verified'],'Falta compilar PC.')
    need('100% tests passed, 0 tests failed out of 32' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan los 32 contratos.')
    modules=['tests_battle_assets','tests_battle_live_smoke','tests_world_live_smoke','tests_inventory_live_smoke','tests_consumables_live_smoke','test_terrain_materials','tests_terrain_live_smoke']
    stream=io.StringIO();result=unittest.TextTestRunner(stream=stream,verbosity=1).run(unittest.TestLoader().loadTestsFromNames(modules))
    need(result.wasSuccessful() and result.testsRun==92,'Falló una comprobación Python: '+stream.getvalue())
    dest=PROJECT/'verificacion';captures=[]
    for name in ('antes','golpe','despues','reentrada'):
        source=PROJECT/'build/telefono'/('npc-combate-'+name+'.png');need(source.read_bytes().startswith(b'\x89PNG\r\n\x1a\n'),'Captura ausente.')
        target=dest/('hito-18-'+name+'.png');shutil.copyfile(source,target);captures.append(dict(file=target.name,sha256=sha(target)))
    sources=['plataformas/android/'+n for n in ('GameResources.cpp','BattleUi.inc','ArmorView.inc','WeaponView.inc','InventoryUi.inc','NpcUi.inc','AndroidManifest.xml')]
    sources+=['compartido/include/m2/net/GameClient.h','compartido/src/GameClient.cpp','compartido/include/m2/input/StrikeClock.h','compartido/GameClient.cmake','compartido/ModelRuntime.cmake','compartido/tests/combat_client_test.cpp','compartido/tests/strike_clock_test.cpp','compartido/tests/battle_models_test.cpp']
    sources+=['herramientas/'+n+'.py' for n in ('build','battle_assets','battle_live_smoke','world_live_smoke','verificar_recursos_combate','verificar_hito18',*modules)]
    report=dict(version='0.18.0',status='verified-basic-melee',created_utc=datetime.now(timezone.utc).isoformat(),apk_sha256=digest,apk_bytes=apk.stat().st_size,
                shared_contracts=32,python_checks=92,pc_compiled=True,pc_deployed=False,android_abis=built['abis_compiled'],native=native,resources=resources,
                physical_combat=t,physical_npc=live['results']['android_target_npc']['npc_test'],cleanup_complete=True,captures=captures,
                source_sha256={n:sha(PROJECT/n) for n in sources},limits=['Warrior/sword first strike only; male observed physically','No automatic attacks, full combos, skills, PvP or ranged attacks','Death clip decoded; no physical death/revival test','Separate PC/Android frontends over shared components'])
    (dest/'hito-18.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    for name,source in (('world',PROJECT/'build/resultado-world-live-android.json'),('core-tests',PROJECT/'build/logs/core-tests.log')):
        shutil.copyfile(source,dest/('hito-18-'+name+'.txt'))
    print(json.dumps(dict(success=True,apk_sha256=digest,contracts=32,python_checks=92,target_hp=[100,36])))

if __name__=='__main__':main()
