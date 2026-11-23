"""Freeze the exact life/loot APK and both synthetic and physical evidence."""
import argparse,io,json,shutil,unittest
from datetime import datetime,timezone
from combo_assets import PROJECT,sha
def need(ok,why):
    if not ok:raise RuntimeError(why)
def main():
    p=argparse.ArgumentParser();p.add_argument('--capturas-revisadas',action='store_true');args=p.parse_args();need(args.capturas_revisadas,'Revisa las cinco capturas del ciclo.')
    read=lambda n:json.loads((PROJECT/'build'/n).read_bytes())
    built=read('resultado-android.json');device=read('resultado-android-dispositivo.json');live=read('resultado-world-live-android.json')
    native=read('resultado-acciones-nativo-android.json');combos=read('resultado-combo-nativo-android.json')
    resources=read('resultado-recursos-combo.json');elf=read('resultado-python-artefactos.json');pc=read('resultado-pc.json');apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk)
    need(built['success'] and built['apk']['kind']=='original-life-and-loot' and built['apk']['sha256']==device['apk_sha256']==live['apk_sha256']==resources['apk_sha256']==digest,'APK distinto entre compilación y pruebas.')
    need(device['success'] and device['device_run_verified'] and device['original_buttons_verified'] and device['native_ime_verified'] and device['pause_resume_verified'],'Falta la regresión general del teléfono.')
    need(live['success'] and live['cleanup_results']==[True,True] and live['temporary_accounts_characters_indexes_removed'] and live['android_qa_gate_removed'],'Prueba o limpieza incompleta.')
    t=live['results']['android_target_enemy']['life_loot_test'];combo=live['results']['android_target_enemy']['combo_test']
    need(all(t[k] is True for k in ('natural_drop_received','ui_pickup_verified','paired_receipt_verified','loot_modal_blocked_movement','loot_back_and_key_verified','death_packet_verified','early_request_kept_dead','revival_confirmed','reentry_verified')),'Falta comprobar el ciclo real completo.')
    need(t['pickup_sent']>=1 and t['rewards_observed']>=1 and t['ground_removed']>=1 and (t['pickup_yang_after']>t['yang_before'] or t['pickup_items_after']>t['items_before']) and t['final_items'],'Falta recompensa real conservada.')
    need(t['own_death_packets']>=1 and t['death_phases']>=1 and t['death_hp']==0 and t['revived_hp']>0 and t['revival_sent']>=2 and t['close_commands']>=1,'Falta el rechazo temprano o el retorno confirmado.')
    need(combo['linked_input_verified'] and combo['reentry_verified'] and combo['render_mask']&3==3 and combo['sync_mask']&3==3,'Regresión del combo incompleta.')
    for report,n in ((native,1),(combos,2)):
        need(report['success'] and report['temporary_executables_removed'] and report['uses_lan_server'] is False and len(report['contracts'])==n,'Contrato nativo incompleto.')
        for row in report['contracts']:need(sha(PROJECT/('build/android-'+report['abi'])/'compartido'/row['name'])==row['sha256'],'El contrato ejecutado cambió.')
    need(native['app_actions_state_cleared'] and combos['app_combo_state_cleared'],'El estado temporal de la app no se vació.')
    need(resources['success'] and resources['original_pack_sources']==24 and resources['numerical']['armor_clips']==80,'Regresión visual incompleta.')
    need(all(elf.get(k) is True for k in ('success','all_loads_16k','dependency_closure','apk_bytes_match')),'Auditoría ELF incompleta.')
    need(pc['success'] and pc['deployed'] is False and pc['pack_adapter_verified'],'Falta compilar PC.')
    need('100% tests passed, 0 tests failed out of 35' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan 35 contratos.')
    modules=['tests_world_actions_live_smoke','tests_combo_assets','tests_combo_live_smoke','tests_battle_live_smoke','tests_world_live_smoke','tests_inventory_live_smoke','tests_consumables_live_smoke','test_terrain_materials','tests_terrain_live_smoke']
    stream=io.StringIO();r=unittest.TextTestRunner(stream=stream).run(unittest.TestLoader().loadTestsFromNames(modules));need(r.wasSuccessful() and r.testsRun==106,'Falló Python: '+stream.getvalue())
    dest=PROJECT/'verificacion';captures=[]
    for name in ('suelo','recogido','muerte','revivido','reentrada'):
        source=PROJECT/'build/telefono'/('npc-ciclo-'+name+'.png');need(source.read_bytes().startswith(b'\x89PNG\r\n\x1a\n'),'Captura ausente.')
        need(source.stat().st_mtime>=datetime.fromisoformat(live['started_utc']).timestamp(),'Captura anterior a la prueba final.')
        target=dest/('hito-20-'+name+'.png');shutil.copyfile(source,target);captures.append(dict(file=target.name,sha256=sha(target)))
    names=['plataformas/android/'+n for n in ('GameResources.cpp','WorldActionsUi.inc','BattleUi.inc','NpcUi.inc','InventoryUi.inc','AndroidManifest.xml')]
    names+=['compartido/'+n for n in ('include/m2/net/GameClient.h','include/m2/net/WorldActions.h','src/GameClient.cpp','src/WorldActionsClient.inc','src/InventoryClient.inc','GameClient.cmake','tests/game_client_test.cpp','tests/world_actions_test.cpp')]
    names+=['herramientas/'+n+'.py' for n in ('build','world_actions_live_smoke','world_actions_native_smoke','verificar_hito20','entregar_hito20','combo_live_smoke','combo_native_smoke','verificar_recursos_combo',*modules)]
    names+=['HITO-20.md','README.md','ESTADO.md']
    report=dict(version='0.20.0',status='verified-life-and-loot',created_utc=datetime.now(timezone.utc).isoformat(),apk_sha256=digest,apk_bytes=apk.stat().st_size,shared_contracts=35,python_checks=106,
                pc_compiled=True,pc_deployed=False,android_abis=built['abis_compiled'],resources=resources,native=native,combo_native=combos,physical_life_loot=t,physical_combo=combo,
                cleanup_complete=True,captures=captures,source_sha256={n:sha(PROJECT/n) for n in names},
                limits=['Here restart only; town/automatic warp not ported','Ground rewards listed by proximity, no 3D ground item meshes','DEL plus inventory/Yang receipt is correlated, not a unique server ACK; simultaneous rewards of same type may be ambiguous','Foreign owner reservations are rejected; party redistribution not ported','Physical test: male warrior, initial map, ordinary dogs/wolves','Separate PC/Android frontends over shared components; skills and full gameplay remain pending'])
    (dest/'hito-20.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    for name,source in (('world',PROJECT/'build/resultado-world-live-android.json'),('core-tests',PROJECT/'build/logs/core-tests.log')):shutil.copyfile(source,dest/('hito-20-'+name+'.txt'))
    print(json.dumps(dict(success=True,apk_sha256=digest,contracts=35,python_checks=106,physical_pickup=True,physical_revival=True,reentry=t['reentry_verified'])))
if __name__=='__main__':main()
