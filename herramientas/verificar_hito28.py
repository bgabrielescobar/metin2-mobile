"""Bind shared/PC/Android builds and physical sky evidence to the delivered APK."""
import argparse,io,json,shutil,unittest
from datetime import datetime,timezone
from skybox_assets import PROJECT,sha
from fog_assets import ROOT as FOG_ROOT
from world_objects_assets import ROOT,files as object_files
from verificar_hito25 import MODULES
def need(v,why):
    if not v:raise RuntimeError(why)
def main():
    p=argparse.ArgumentParser();p.add_argument('--capturas-revisadas',action='store_true');args=p.parse_args()
    read=lambda n:json.loads((PROJECT/'build'/n).read_bytes())
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk)
    built=read('resultado-android.json');pc=read('resultado-pc.json');device=read('resultado-android-dispositivo.json')
    live=read('resultado-world-live-android.json');native=read('resultado-objetos-nativo-android.json');elf=read('resultado-python-artefactos.json')
    need(built['success'] and built['apk']['kind']=='original-world-objects' and digest==built['apk']['sha256']==device['apk_sha256']==live['apk_sha256'],'APK distinto del probado')
    need(set(built['abis_compiled'])=={'arm64-v8a','x86_64'} and pc['success'] and not pc['deployed'] and pc['pack_adapter_verified'],'Falta compilar PC/Android')
    need('100% tests passed, 0 tests failed out of 50' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan los contratos compartidos')
    resources={}
    for name in ('objetos','niebla','cielo','mobs','efectos','giro','habilidades','combo'):
        r=read('resultado-recursos-'+name+'.json');need(r['success'] and r['apk_sha256']==digest,'Recursos sin auditar: '+name);resources[name]=r
    need(resources['cielo']['maps']==3 and resources['cielo']['original_pack_sources']==7 and resources['niebla']['manifest_sha256']==sha(FOG_ROOT/'manifest.json'),'Faltan cielos originales')
    need(resources['niebla']['maps']==3 and resources['niebla']['files']==3 and resources['niebla']['original_pack_sources']==6,'Faltan fuentes originales de niebla')
    need(all(elf.get(k) is True for k in ('success','all_loads_16k','dependency_closure','apk_bytes_match')),'ELF incompletos')
    stream=io.StringIO();tests=unittest.TextTestRunner(stream=stream).run(unittest.TestLoader().loadTestsFromNames(MODULES+['tests_skybox','tests_fog','tests_world_objects']))
    need(tests.wasSuccessful() and tests.testsRun==186,'Falló Python: '+stream.getvalue())
    need(live['success'] and live['temporary_accounts_characters_indexes_removed'] and live['android_qa_gate_removed'] and all(live['cleanup_results']),'Prueba LAN/limpieza incompleta')
    need(device['success'] and device['pause_resume_verified'] and device['interpreter_survives_egl_recreation'],'Falta comprobar reanudación Android')
    need(native['success'] and len(native['contracts'])==13 and native['temporary_executables_removed'] and native['temporary_sky_files_removed'] and native['temporary_fog_files_removed'] and native['app_fog_state_cleared'] and native['app_objects_state_cleared'] and native['temporary_world_object_files_removed'] and native['app_sky_state_cleared'] and not native['uses_lan_server'],'Faltan contratos físicos')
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
    for n in ('cielo-inicial','cielo-horizonte','cielo-giro','cielo-zoom','niebla-npc','niebla-enemy','mobs-ataque','objetos-npc','objetos-enemy'):
        source=PROJECT/'build/telefono'/('npc-'+n+'.png');need(source.read_bytes().startswith(b'\x89PNG\r\n\x1a\n') and source.stat().st_mtime>=datetime.fromisoformat(live['started_utc']).timestamp(),'Captura antigua o ausente')
        dest=PROJECT/'verificacion'/('hito-28-'+n+'.png');shutil.copyfile(source,dest);captures.append(dict(file=dest.name,sha256=sha(dest)))
    for n,path in [('world.json','resultado-world-live-android.json'),('native.json','resultado-objetos-nativo-android.json'),('device.json','resultado-android-dispositivo.json'),('elf.json','resultado-python-artefactos.json'),('core-tests.log','logs/core-tests.log')]:
        dest=PROJECT/'verificacion'/('hito-28-'+n);shutil.copyfile(PROJECT/'build'/path,dest);evidence.append(dict(file=dest.name,sha256=sha(dest)))
    names=set(json.loads((PROJECT/'verificacion/hito-27.json').read_bytes())['source_sha256'])
    names.update(['compartido/'+n for n in ('include/m2/world/SkyEnvironment.h','src/SkyEnvironment.cpp','tests/sky_environment_test.cpp','SkyEnvironment.cmake','src/WorldCamera.cpp','tests/world_camera_test.cpp')])
    names.update(['plataformas/android/SkyView.h','plataformas/android/SkyView.cpp','herramientas/android_qa/CameraGesture.java','herramientas/camera_live_smoke.py','HITO-26.md'])
    names.update('herramientas/'+n+'.py' for n in ('skybox_assets','tests_skybox','verificar_recursos_cielo','skybox_live_smoke','skybox_native_smoke','verificar_hito28','entregar_hito28'))
    names.update(['compartido/'+n for n in ('include/m2/world/FogEnvironment.h','src/FogEnvironment.cpp','tests/fog_environment_test.cpp','FogEnvironment.cmake')])
    names.update(['HITO-27.md','plataformas/android/FogShader.h','plataformas/android/TerrainView.h','plataformas/android/TerrainView.cpp','plataformas/android/WeaponView.inc'])
    names.update('herramientas/'+n+'.py' for n in ('fog_assets','tests_fog','verificar_recursos_niebla','fog_live_smoke','fog_native_smoke'))
    names.update(p.relative_to(PROJECT).as_posix() for p in ROOT.iterdir() if p.is_file())
    names.update(p.relative_to(PROJECT).as_posix() for p in (PROJECT/'dependencias/cielos-android').iterdir() if p.is_file())
    fog_cases={n:live['results'][n]['fog_test'] for n in ('android_target_npc','android_target_enemy')}
    for v in fog_cases.values():
        need(all(v.get(k) is True for k in ('original_parameters_verified','terrain_and_actors_drawn','equipped_weapon_drawn')),'Falta la niebla física')
        f=v['final'];need(f['fog_mode']==1 and abs(f['fog_density']-.000036)<.000000001 and f['fog_manifest_sha256']==resources['niebla']['manifest_sha256'],'Faltan parámetros originales de niebla')
        need(all(f[k]>0 for k in ('fog_terrain_draws','fog_actor_draws','fog_character_draws','fog_weapon_draws')),'Faltan dibujados con niebla')
    resources_objects=resources['objetos']
    need(resources_objects['models']==208 and resources_objects['textures']==129 and resources_objects['placements']==2054 and resources_objects['original_pack_sources']==605 and resources_objects['manifest_sha256']==sha(ROOT/'manifest.json'),'Catálogo de objetos incompleto')
    need(resources_objects['all_sdk_meshes_reexported'] and resources_objects['all_textures_decoded'],'Falta auditar las mallas/texturas originales')
    objects_cases={n:live['results'][n]['world_objects_test'] for n in ('android_target_npc','android_target_enemy')}
    for n,v in objects_cases.items():
        need(all(v.get(k) is True for k in ('original_catalog_verified','shared_textures_verified','gpu_budget_verified','culling_accounted')),'Faltan edificios físicos')
        o=v['final'];expected=resources_objects['map_gpu_bytes']['metin2_map_a1']
        need(o['objects_ready'] and o['objects_manifest_sha256']==resources_objects['manifest_sha256'] and o['objects_models']==119 and o['objects_placements']==601,'Objetos físicos incompletos')
        need(o['objects_texture_bytes']==expected['texture_bytes'] and o['objects_geometry_bytes']==expected['geometry_bytes'],'Memoria GPU distinta del catálogo medido')
        need(o['objects_draws']==o['objects_fog_draws'],'Faltan parámetros de niebla en edificios')
        if n=='android_target_npc':need(v['objects_drawn'] and o['objects_visible']>0 and o['objects_draws']>0 and o['objects_instances']>0,'La captura de ciudad no mostró objetos')
    names.update(['herramientas/snapshot.py','HITO-28.md','plataformas/android/ObjectView.h','plataformas/android/ObjectView.cpp'])
    names.update(['compartido/'+n for n in ('include/m2/world/WorldObjects.h','src/WorldObjects.cpp','tests/world_objects_test.cpp','tests/object_transform_reference.cpp','WorldObjects.cmake')])
    names.update(['herramientas/'+n+'.py' for n in ('world_objects_assets','tests_world_objects','verificar_recursos_objetos','world_objects_live_smoke','world_objects_native_smoke')])
    names.update(['herramientas/object_converter28/object_export.cpp','herramientas/object_converter28/CMakeLists.txt'])
    names.update(p.relative_to(PROJECT).as_posix() for p,n in object_files()[1])
    report=dict(version='0.28.0',status='verified-original-world-objects',created_utc=datetime.now(timezone.utc).isoformat(),apk_sha256=digest,apk_bytes=apk.stat().st_size,
        shared_contracts=50,python_checks=tests.testsRun,pc_compiled=True,pc_deployed=False,android_abis=built['abis_compiled'],resources=resources,physical_test_complete=True,cleanup_complete=True,
        physical_objects=objects_cases,physical_fog=fog_cases,physical_sky=sky,sky_reentry=again,combat_regression=mob,native=native,captures=captures,evidence_files=evidence,source_sha256={n:sha(PROJECT/n) for n in sorted(names)},
        limits=['Static Building references of the three initial cities; trees, water, ambience/effects, original lighting/shadows and other maps remain pending','Detailed object collision, walkable object heights, camera collision/occluder fading and occlusion-aware actor picking remain pending; existing terrain navigation retained','One missing legacy model reference excludes three Chunjo placements; all 208 available source models contain no animation','PC keeps its original renderer over shared resource/placement contracts; full Android gameplay remains in development'])
    (PROJECT/'verificacion/hito-28.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(success=True,status=report['status'],contracts=50,python_checks=tests.testsRun,physical_test_complete=True,apk_sha256=digest)))
if __name__=='__main__':main()
