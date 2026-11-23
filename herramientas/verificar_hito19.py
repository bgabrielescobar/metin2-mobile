"""Freeze exact sword-combo APK, native contracts and physical link evidence."""
import argparse,io,json,shutil,unittest
from datetime import datetime,timezone
from combo_assets import PROJECT,sha
def need(ok,why):
    if not ok:raise RuntimeError(why)
def main():
    p=argparse.ArgumentParser();p.add_argument('--capturas-revisadas',action='store_true');args=p.parse_args();need(args.capturas_revisadas,'Revisa las cuatro capturas.')
    read=lambda n:json.loads((PROJECT/'build'/n).read_bytes())
    built=read('resultado-android.json');device=read('resultado-android-dispositivo.json');live=read('resultado-world-live-android.json');native=read('resultado-combo-nativo-android.json')
    resources=read('resultado-recursos-combo.json');elf=read('resultado-python-artefactos.json');pc=read('resultado-pc.json');apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk)
    need(built['success'] and built['apk']['kind']=='original-sword-combo' and built['apk']['sha256']==device['apk_sha256']==live['apk_sha256']==resources['apk_sha256']==digest,'APK distinto entre compilación y pruebas.')
    need(device['success'] and device['device_run_verified'] and device['original_buttons_verified'] and device['native_ime_verified'] and device['pause_resume_verified'],'Falta la regresión general del teléfono.')
    need(live['success'] and live['cleanup_results']==[True,True] and live['temporary_accounts_characters_indexes_removed'] and live['android_qa_gate_removed'],'Prueba o limpieza incompleta.')
    t=live['results']['android_target_enemy']['combo_test']
    need(t['linked_input_verified'] and t['weapon_body_synchronized'] and t['reentry_verified'] and t['attacks_sent']>=2 and t['motions_sent']==t['attacks_sent'] and t['target_damage_packets']>=2,'Faltan dos impactos reales encadenados.')
    need(t['render_mask']&3==3 and t['sync_mask']&3==3 and t['accepted_buffered_inputs']>=1 and t['target_invalidated'],'Falta dibujo/sincronización o cancelación del resto.')
    need(native['success'] and native['temporary_executables_removed'] and native['app_combo_state_cleared'] and native['uses_lan_server'] is False and len(native['contracts'])==2,'Contrato Android incompleto.')
    for row in native['contracts']:need(sha(PROJECT/('build/android-'+native['abi'])/'compartido'/row['name'])==row['sha256'],'El contrato ejecutado cambió.')
    need(resources['success'] and resources['original_pack_sources']==24 and resources['numerical']['armor_clips']==80 and resources['numerical']['eight_clip_sets']==16,'Recursos o presupuestos incompletos.')
    need(all(elf.get(k) is True for k in ('success','all_loads_16k','dependency_closure','apk_bytes_match')),'Auditoría ELF incompleta.')
    need(pc['success'] and pc['deployed'] is False and pc['pack_adapter_verified'],'Falta compilar PC.')
    need('100% tests passed, 0 tests failed out of 34' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan 34 contratos.')
    modules=['tests_combo_assets','tests_combo_live_smoke','tests_battle_live_smoke','tests_world_live_smoke','tests_inventory_live_smoke','tests_consumables_live_smoke','test_terrain_materials','tests_terrain_live_smoke']
    stream=io.StringIO();r=unittest.TextTestRunner(stream=stream).run(unittest.TestLoader().loadTestsFromNames(modules));need(r.wasSuccessful() and r.testsRun==98,'Falló Python: '+stream.getvalue())
    dest=PROJECT/'verificacion';captures=[]
    for title,name in (('antes','antes'),('accion','golpe-1'),('despues','despues'),('reentrada','reentrada')):
        source=PROJECT/'build/telefono'/('npc-combo-'+name+'.png');need(source.read_bytes().startswith(b'\x89PNG\r\n\x1a\n'),'Captura ausente.')
        need(source.stat().st_mtime>=datetime.fromisoformat(live['started_utc']).timestamp(),'Captura anterior a la prueba final.')
        target=dest/('hito-19-'+title+'.png');shutil.copyfile(source,target);captures.append(dict(file=target.name,sha256=sha(target)))
    names=['plataformas/android/'+n for n in ('GameResources.cpp','BattleUi.inc','ArmorView.inc','AndroidManifest.xml')]
    names+=['compartido/'+n for n in ('include/m2/net/GameClient.h','src/GameClient.cpp','include/m2/input/SwordCombo.h','GameClient.cmake','tests/game_client_test.cpp','tests/combo_client_test.cpp','tests/sword_combo_test.cpp','tests/battle_models_test.cpp')]
    names+=['herramientas/'+n+'.py' for n in ('build','combo_assets','combo_live_smoke','combo_native_smoke','verificar_recursos_combo','world_live_smoke','verificar_hito19',*modules)]
    names+=['herramientas/android_qa/ComboTouch.java']
    report=dict(version='0.19.0',status='verified-sword-combo',created_utc=datetime.now(timezone.utc).isoformat(),apk_sha256=digest,apk_bytes=apk.stat().st_size,shared_contracts=34,python_checks=98,
                pc_compiled=True,pc_deployed=False,android_abis=built['abis_compiled'],resources=resources,native=native,physical_combo=t,physical_npc=live['results']['android_target_npc']['npc_test'],
                cleanup_complete=True,captures=captures,source_sha256={n:sha(PROJECT/n) for n in names},
                limits=['Warrior sword basic four-hit sequence; one selected target','Two linked swings observed against LAN enemies; all four exercised by native encrypted peer','No GC_DEAD confirmed by final live test','No unified frontend, skills, other weapons, PvP, area damage or resurrection'])
    (dest/'hito-19.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    for name,source in (('world',PROJECT/'build/resultado-world-live-android.json'),('core-tests',PROJECT/'build/logs/core-tests.log')):shutil.copyfile(source,dest/('hito-19-'+name+'.txt'))
    print(json.dumps(dict(success=True,apk_sha256=digest,contracts=34,python_checks=98,physical_swings=t['original_clips_rendered'])))
if __name__=='__main__':main()
