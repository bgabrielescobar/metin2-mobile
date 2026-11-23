"""Freeze exact joystick/action APK, shared contracts and physical evidence."""
import argparse,io,json,shutil,unittest
from datetime import datetime,timezone
from combo_assets import PROJECT,sha
def need(ok,why):
    if not ok:raise RuntimeError(why)
def main():
    p=argparse.ArgumentParser();p.add_argument('--capturas-revisadas',action='store_true');args=p.parse_args();need(args.capturas_revisadas,'Revisa las cinco capturas finales.')
    read=lambda n:json.loads((PROJECT/'build'/n).read_bytes())
    built=read('resultado-android.json');device=read('resultado-android-dispositivo.json');live=read('resultado-world-live-android.json');native=read('resultado-controles-nativo-android.json')
    resources=read('resultado-recursos-combo.json');elf=read('resultado-python-artefactos.json');pc=read('resultado-pc.json');apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk)
    need(built['success'] and built['apk']['kind']=='original-touch-controls' and built['apk']['sha256']==device['apk_sha256']==live['apk_sha256']==resources['apk_sha256']==digest,'APK distinto entre compilación y pruebas.')
    need(device['success'] and device['device_run_verified'] and device['original_buttons_verified'] and device['native_ime_verified'] and device['pause_resume_verified'],'Falta la regresión general del teléfono.')
    need(live['success'] and live['cleanup_results']==[True,True] and live['temporary_accounts_characters_indexes_removed'] and live['android_qa_gate_removed'],'Prueba o limpieza incompleta.')
    t=live['results']['android_target_npc']['touch_controls_test'];fight=live['results']['android_target_enemy']['touch_combat_test'];combo=live['results']['android_target_enemy']['combo_test']
    need(all(t[k] is True for k in ('real_touchscreen_events','multitouch_camera_verified','stick_movement_verified','release_without_drift','modal_cancellation_verified','fresh_server_position_verified')),'Falta comprobar movimiento/cámara/cancelación reales.')
    need(t['stick_distance']>=100 and t['move_packets']>=2 and t['stop_packets']>=1 and t['camera_drags']>=1 and t['camera_pinches']>=1 and not t['touch_invalid_sequences'],'Faltan transporte o gestos físicos.')
    need(all(fight[k] is True for k in ('simultaneous_stick_attack','joystick_movement_observed','release_stopped','target_cycle_verified','automatic_target_verified')) and fight['touch_attack_clicks']>=2 and not fight['touch_invalid_sequences'],'Combate multitáctil incompleto.')
    need(combo['linked_input_verified'] and combo['reentry_verified'] and combo['attacks_sent']>=2 and combo['target_damage_packets']>=2 and combo['render_mask']&3==3 and combo['sync_mask']&3==3,'Regresión de combo incompleta.')
    need(native['success'] and native['temporary_executables_removed'] and native['app_controls_state_cleared'] and native['uses_lan_server'] is False and len(native['contracts'])==3,'Contratos del teléfono incompletos.')
    for row in native['contracts']:need(sha(PROJECT/('build/android-'+native['abi'])/'compartido'/row['name'])==row['sha256'],'El contrato ejecutado cambió.')
    need(resources['success'] and resources['original_pack_sources']==24 and resources['numerical']['armor_clips']==80,'Recursos originales incompletos.')
    need(all(elf.get(k) is True for k in ('success','all_loads_16k','dependency_closure','apk_bytes_match')),'Auditoría ELF incompleta.')
    need(pc['success'] and pc['deployed'] is False and pc['pack_adapter_verified'],'Falta compilar PC.')
    need('100% tests passed, 0 tests failed out of 36' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan 36 contratos.')
    modules=['tests_touch_controls_live_smoke','tests_world_actions_live_smoke','tests_combo_assets','tests_combo_live_smoke','tests_battle_live_smoke','tests_world_live_smoke','tests_inventory_live_smoke','tests_consumables_live_smoke','test_terrain_materials','tests_terrain_live_smoke']
    stream=io.StringIO();r=unittest.TextTestRunner(stream=stream).run(unittest.TestLoader().loadTestsFromNames(modules));need(r.wasSuccessful() and r.testsRun==114,'Falló Python: '+stream.getvalue())
    dest=PROJECT/'verificacion';captures=[]
    for name in ('antes','mover','inventario','combate','reentrada'):
        source=PROJECT/'build/telefono'/('npc-touch-'+name+'.png');need(source.read_bytes().startswith(b'\x89PNG\r\n\x1a\n'),'Captura ausente.')
        need(source.stat().st_mtime>=datetime.fromisoformat(live['started_utc']).timestamp(),'Captura anterior a la prueba final.')
        target=dest/('hito-21-'+name+'.png');shutil.copyfile(source,target);captures.append(dict(file=target.name,sha256=sha(target)))
    names=['plataformas/android/'+n for n in ('GameResources.cpp','MobileControlsUi.inc','BattleUi.inc','NpcUi.inc','InventoryUi.inc','WorldActionsUi.inc','CMakeLists.txt','AndroidManifest.xml')]
    names+=['compartido/'+n for n in ('include/m2/input/TouchControls.h','include/m2/input/AnalogMovement.h','src/TouchControls.cpp','tests/touch_controls_test.cpp','TouchControls.cmake','CMakeLists.txt')]
    names+=['herramientas/'+n+'.py' for n in ('build','touch_controls_live_smoke','touch_controls_native_smoke','combo_live_smoke','verificar_hito21','entregar_hito21','verificar_recursos_combo',*modules)]
    names+=['herramientas/android_qa/TouchControlsGesture.java','HITO-21.md','README.md','ESTADO.md']
    report=dict(version='0.21.0',status='verified-touch-controls',created_utc=datetime.now(timezone.utc).isoformat(),apk_sha256=digest,apk_bytes=apk.stat().st_size,shared_contracts=36,python_checks=114,
                pc_compiled=True,pc_deployed=False,android_abis=built['abis_compiled'],resources=resources,native=native,physical_controls=t,physical_combat=fight,physical_combo=combo,
                cleanup_complete=True,captures=captures,source_sha256={n:sha(PROJECT/n) for n in names},
                limits=['Fixed left stick and right basic-attack/target buttons; no skill buttons or gamepad analog axes yet','Physical test: Samsung landscape, male warrior, NPC and ordinary dogs','Safe areas/aspects and malformed/cancelled pointer streams additionally covered by shared contracts','Separate PC/Android frontends over shared components; full gameplay remains pending'])
    (dest/'hito-21.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    for name,source in (('world',PROJECT/'build/resultado-world-live-android.json'),('core-tests',PROJECT/'build/logs/core-tests.log')):shutil.copyfile(source,dest/('hito-21-'+name+'.txt'))
    print(json.dumps(dict(success=True,apk_sha256=digest,contracts=36,python_checks=114,physical_stick_camera=True,physical_stick_attack=True)))
if __name__=='__main__':main()
