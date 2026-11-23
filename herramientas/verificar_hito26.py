"""Bind shared/PC/Android builds and physical sky evidence to the delivered APK."""
import argparse,io,json,shutil,unittest
from datetime import datetime,timezone
from skybox_assets import PROJECT,ROOT,sha
from verificar_hito25 import MODULES
def need(v,why):
    if not v:raise RuntimeError(why)
def main():
    p=argparse.ArgumentParser();p.add_argument('--capturas-revisadas',action='store_true');args=p.parse_args()
    read=lambda n:json.loads((PROJECT/'build'/n).read_bytes())
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk)
    built=read('resultado-android.json');pc=read('resultado-pc.json');device=read('resultado-android-dispositivo.json')
    live=read('resultado-world-live-android.json');native=read('resultado-cielo-nativo-android.json');elf=read('resultado-python-artefactos.json')
    need(built['success'] and built['apk']['kind']=='original-skybox' and digest==built['apk']['sha256']==device['apk_sha256']==live['apk_sha256'],'APK distinto del probado')
    need(set(built['abis_compiled'])=={'arm64-v8a','x86_64'} and pc['success'] and not pc['deployed'] and pc['pack_adapter_verified'],'Falta compilar PC/Android')
    need('100% tests passed, 0 tests failed out of 45' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan los contratos compartidos')
    resources={}
    for name in ('cielo','mobs','efectos','giro','habilidades','combo'):
        r=read('resultado-recursos-'+name+'.json');need(r['success'] and r['apk_sha256']==digest,'Recursos sin auditar: '+name);resources[name]=r
    need(resources['cielo']['maps']==3 and resources['cielo']['original_pack_sources']==7 and resources['cielo']['manifest_sha256']==sha(ROOT/'manifest.json'),'Faltan cielos originales')
    need(all(elf.get(k) is True for k in ('success','all_loads_16k','dependency_closure','apk_bytes_match')),'ELF incompletos')
    stream=io.StringIO();tests=unittest.TextTestRunner(stream=stream).run(unittest.TestLoader().loadTestsFromNames(MODULES+['tests_skybox']))
    need(tests.wasSuccessful() and tests.testsRun==165,'Falló Python: '+stream.getvalue())
    need(live['success'] and live['temporary_accounts_characters_indexes_removed'] and live['android_qa_gate_removed'] and all(live['cleanup_results']),'Prueba LAN/limpieza incompleta')
    need(device['success'] and device['pause_resume_verified'] and device['interpreter_survives_egl_recreation'],'Falta comprobar reanudación Android')
    need(native['success'] and len(native['contracts'])==10 and native['temporary_executables_removed'] and native['temporary_sky_files_removed'] and native['app_sky_state_cleared'] and not native['uses_lan_server'],'Faltan contratos físicos')
    for r in native['contracts']:need(sha(PROJECT/('build/android-'+native['abi'])/'compartido'/r['name'])==r['sha256'],'Contrato nativo modificado')
    need(datetime.fromisoformat(native['completed_utc'])>=datetime.fromisoformat(live['completed_utc']),'Contratos anteriores a la prueba LAN')
    sky=live['results']['android_target_npc']['sky_test'];again=live['results']['android_target_enemy']['sky_reentry']
    for k in ('real_touchscreen_events','horizon_exposed','orbit_verified','zoom_verified','no_character_movement','cloud_motion_verified'):need(sky.get(k) is True,'Falta comprobar cielo: '+k)
    for r in (sky['initial'],sky['final'],again):need(r['sky_ready'] and r['sky_manifest_sha256']==resources['cielo']['manifest_sha256'] and r['sky_vertices']==138 and r['sky_draws']==r['cloud_draws']>0,'Cielo físico incompleto')
    need(sky['horizon_camera']['camera_pitch']==5 and sky['zoom_camera']['camera_distance']<sky['orbit_camera']['camera_distance'],'Faltan gestos físicos')
    mob=live['results']['android_target_enemy']['mob_combat_test']
    for k in ('real_mob_attack_received','original_mob_attack_drawn','real_incoming_damage','original_death_pose_drawn'):need(mob.get(k) is True,'Regresión de combate incompleta')
    need(args.capturas_revisadas,'Revisa las cuatro capturas del cielo y la captura del combate')
    captures=[];evidence=[]
    for n in ('cielo-inicial','cielo-horizonte','cielo-giro','cielo-zoom','mobs-ataque'):
        source=PROJECT/'build/telefono'/('npc-'+n+'.png');need(source.read_bytes().startswith(b'\x89PNG\r\n\x1a\n') and source.stat().st_mtime>=datetime.fromisoformat(live['started_utc']).timestamp(),'Captura antigua o ausente')
        dest=PROJECT/'verificacion'/('hito-26-'+n+'.png');shutil.copyfile(source,dest);captures.append(dict(file=dest.name,sha256=sha(dest)))
    for n,path in [('world.json','resultado-world-live-android.json'),('native.json','resultado-cielo-nativo-android.json'),('device.json','resultado-android-dispositivo.json'),('elf.json','resultado-python-artefactos.json'),('core-tests.log','logs/core-tests.log')]:
        dest=PROJECT/'verificacion'/('hito-26-'+n);shutil.copyfile(PROJECT/'build'/path,dest);evidence.append(dict(file=dest.name,sha256=sha(dest)))
    names=set(json.loads((PROJECT/'verificacion/hito-25.json').read_bytes())['source_sha256'])
    names.update(['compartido/'+n for n in ('include/m2/world/SkyEnvironment.h','src/SkyEnvironment.cpp','tests/sky_environment_test.cpp','SkyEnvironment.cmake','src/WorldCamera.cpp','tests/world_camera_test.cpp')])
    names.update(['plataformas/android/SkyView.h','plataformas/android/SkyView.cpp','herramientas/android_qa/CameraGesture.java','herramientas/camera_live_smoke.py','HITO-26.md'])
    names.update('herramientas/'+n+'.py' for n in ('skybox_assets','tests_skybox','verificar_recursos_cielo','skybox_live_smoke','skybox_native_smoke','verificar_hito26','entregar_hito26'))
    names.update(p.relative_to(PROJECT).as_posix() for p in ROOT.iterdir() if p.is_file())
    report=dict(version='0.26.0',status='verified-original-skybox',created_utc=datetime.now(timezone.utc).isoformat(),apk_sha256=digest,apk_bytes=apk.stat().st_size,
        shared_contracts=45,python_checks=tests.testsRun,pc_compiled=True,pc_deployed=False,android_abis=built['abis_compiled'],resources=resources,physical_test_complete=True,cleanup_complete=True,
        physical_sky=sky,sky_reentry=again,combat_regression=mob,native=native,captures=captures,evidence_files=evidence,source_sha256={n:sha(PROJECT/n) for n in sorted(names)},
        limits=['Three initial city skies; other environments, sun lens flare, fog and day/night transitions remain pending','Sky/cloud geometry and colors are original; projection adapts to current mobile aspect/FOV and background depth','PC retains its original EterLib frontend; portable sky resource/geometry contracts compile on PC and Android','Full Android gameplay remains in development'])
    (PROJECT/'verificacion/hito-26.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(success=True,status=report['status'],contracts=45,python_checks=tests.testsRun,physical_test_complete=True,apk_sha256=digest)))
if __name__=='__main__':main()
