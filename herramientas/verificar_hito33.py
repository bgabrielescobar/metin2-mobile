"""Bind shared/PC/Android builds and physical sky evidence to the delivered APK."""
import argparse,io,json,shutil,unittest
from datetime import datetime,timezone
from skybox_assets import PROJECT,sha
from fog_assets import ROOT as FOG_ROOT
from world_objects_assets import ROOT,files as object_files
from verificar_hito25 import MODULES
from tree_assets import files as tree_files
from water_assets import files as water_files
from terrain_shadow_assets import files as shadow_files
from dynamic_shadow_assets import files as dynamic_files
from collision_assets import ROOT as COLLISION_ROOT,files as collision_files
def need(v,why):
    if not v:raise RuntimeError(why)
def main():
    p=argparse.ArgumentParser();p.add_argument('--capturas-revisadas',action='store_true');args=p.parse_args()
    read=lambda n:json.loads((PROJECT/'build'/n).read_bytes())
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk)
    built=read('resultado-android.json');pc=read('resultado-pc.json');device=read('resultado-android-dispositivo.json')
    live=read('resultado-world-live-android.json');native=read('resultado-sombras-dinamicas-nativo-android.json');elf=read('resultado-python-artefactos.json')
    need(built['success'] and built['apk']['kind']=='original-dynamic-shadows' and digest==built['apk']['sha256']==device['apk_sha256']==live['apk_sha256'],'APK distinto del probado')
    need(set(built['abis_compiled'])=={'arm64-v8a','x86_64'} and pc['success'] and not pc['deployed'] and pc['pack_adapter_verified'],'Falta compilar PC/Android')
    need('100% tests passed, 0 tests failed out of 64' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan los contratos compartidos')
    resources={}
    for name in ('sombras-dinamicas','sombras','agua','arboles','colisiones','objetos','niebla','cielo','mobs','efectos','giro','habilidades','combo'):
        r=read('resultado-recursos-'+name+'.json');need(r['success'] and r['apk_sha256']==digest,'Recursos sin auditar: '+name);resources[name]=r
    need(resources['cielo']['maps']==3 and resources['cielo']['original_pack_sources']==7 and resources['niebla']['manifest_sha256']==sha(FOG_ROOT/'manifest.json'),'Faltan cielos originales')
    need(resources['niebla']['maps']==3 and resources['niebla']['files']==3 and resources['niebla']['original_pack_sources']==6,'Faltan fuentes originales de niebla')
    need(all(elf.get(k) is True for k in ('success','all_loads_16k','dependency_closure','apk_bytes_match')),'ELF incompletos')
    stream=io.StringIO();tests=unittest.TextTestRunner(stream=stream).run(unittest.TestLoader().loadTestsFromNames(MODULES+['tests_skybox','tests_fog','tests_world_objects','tests_collision','tests_trees','tests_water','tests_terrain_shadow','tests_dynamic_shadow']))
    need(tests.wasSuccessful() and tests.testsRun==246,'Falló Python: '+stream.getvalue())
    need(live['success'] and live['temporary_accounts_characters_indexes_removed'] and live['android_qa_gate_removed'] and all(live['cleanup_results']),'Prueba LAN/limpieza incompleta')
    lifecycle=read('resultado-actividad-recreada.json');need(lifecycle['success'] and lifecycle['apk_sha256']==digest and lifecycle['recreations']==3 and lifecycle['same_process'],'Falta verificar la recreación de actividad')
    need(device['success'] and device['pause_resume_verified'] and device['interpreter_survives_egl_recreation'],'Falta comprobar reanudación Android')
    need(native['success'] and len(native['contracts'])==18 and native['temporary_executables_removed'] and native['temporary_sky_files_removed'] and native['temporary_fog_files_removed'] and native['app_fog_state_cleared'] and native['app_objects_state_cleared'] and native['temporary_world_object_files_removed'] and native['app_sky_state_cleared'] and not native['uses_lan_server'],'Faltan contratos físicos')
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
    for n in ('cielo-inicial','cielo-horizonte','cielo-giro','cielo-zoom','niebla-npc','niebla-enemy','mobs-ataque','objetos-npc','objetos-enemy','colision-camara','arboles-horizonte','arboles-zoom','arboles-enemy','agua-orilla','agua-animada','sombras-ciudad','sombras-enemigos','sombras-orilla','sombra-dinamica-ciudad','sombra-dinamica-combate','sombra-dinamica-orilla'):
        source=PROJECT/'build/telefono'/('npc-'+n+'.png');need(source.read_bytes().startswith(b'\x89PNG\r\n\x1a\n') and source.stat().st_mtime>=datetime.fromisoformat(live['started_utc']).timestamp(),'Captura antigua o ausente')
        dest=PROJECT/'verificacion'/('hito-33-'+n+'.png');shutil.copyfile(source,dest);captures.append(dict(file=dest.name,sha256=sha(dest)))
    for n,path in [('world.json','resultado-world-live-android.json'),('native.json','resultado-sombras-dinamicas-nativo-android.json'),('device.json','resultado-android-dispositivo.json'),('elf.json','resultado-python-artefactos.json'),('core-tests.log','logs/core-tests.log'),('activity.json','resultado-actividad-recreada.json')]:
        dest=PROJECT/'verificacion'/('hito-33-'+n);shutil.copyfile(PROJECT/'build'/path,dest);evidence.append(dict(file=dest.name,sha256=sha(dest)))
    names=set(json.loads((PROJECT/'verificacion/hito-27.json').read_bytes())['source_sha256'])
    names.update(['compartido/'+n for n in ('include/m2/world/SkyEnvironment.h','src/SkyEnvironment.cpp','tests/sky_environment_test.cpp','SkyEnvironment.cmake','src/WorldCamera.cpp','tests/world_camera_test.cpp')])
    names.update(['plataformas/android/SkyView.h','plataformas/android/SkyView.cpp','herramientas/android_qa/CameraGesture.java','herramientas/camera_live_smoke.py','HITO-26.md'])
    names.update('herramientas/'+n+'.py' for n in ('skybox_assets','tests_skybox','verificar_recursos_cielo','skybox_live_smoke','skybox_native_smoke','verificar_hito33','entregar_hito33'))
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
    names.update(['herramientas/snapshot.py','HITO-33.md','plataformas/android/ObjectView.h','plataformas/android/ObjectView.cpp'])
    names.update(['compartido/'+n for n in ('include/m2/world/WorldObjects.h','src/WorldObjects.cpp','tests/world_objects_test.cpp','tests/object_transform_reference.cpp','WorldObjects.cmake')])
    names.update(['herramientas/'+n+'.py' for n in ('world_objects_assets','tests_world_objects','verificar_recursos_objetos','world_objects_live_smoke','world_objects_native_smoke')])
    names.update(['herramientas/object_converter28/object_export.cpp','herramientas/object_converter28/CMakeLists.txt'])
    names.update(p.relative_to(PROJECT).as_posix() for p,n in object_files()[1])
    names.update(['compartido/'+n for n in ('WorldCollision.cmake','include/m2/world/WorldCollision.h','src/WorldCollision.cpp','tests/world_collision_test.cpp','tests/collision_transform_reference.cpp','include/m2/world/TerrainScene.h','src/TerrainScene.cpp','tests/terrain_scene_test.cpp','tests/asset_probe.cpp')])
    names.update('herramientas/'+n+'.py' for n in ('collision_assets','tests_collision','verificar_recursos_colisiones','collision_live_smoke','collision_native_smoke'))
    names.update(p.relative_to(PROJECT).as_posix() for p,n in collision_files()[1])
    need(native.get('app_collision_state_cleared') and native.get('temporary_collision_files_removed'),'Colisiones sin limpiar')
    collision_cases={n:live['results'][n]['world_collision_test'] for n in ('android_target_npc','android_target_enemy')}
    case=collision_cases['android_target_npc']
    for k in ('real_touchscreen_events','camera_obstruction_verified','camera_recovery_verified','no_character_movement','requested_zoom_preserved'):need(case.get(k) is True,'Falta colisión física: '+k)
    for case in collision_cases.values():need(case['original_catalog_verified'] and case['initial']['collision_manifest_sha256']==resources['colisiones']['manifest_sha256'] and case['initial']['collision_shapes']==1334,'Catálogo físico de colisión incompleto')
    names.update(['plataformas/android/Bootstrap.cpp','plataformas/android/PythonRuntime.cpp','plataformas/android/java/dev/metin2local/portable/GameActivity.java','herramientas/activity_recreate_smoke.py'])
    names.add('dependencias/referencias-28/GrpObjectInstance.cpp')
    names.update('compartido/'+n for n in ('include/m2/world/TreeGeometry.h','src/TreeGeometry.cpp','tests/tree_geometry_test.cpp','TreeGeometry.cmake'))
    names.update(['HITO-33.md','plataformas/android/TreeView.h','plataformas/android/TreeView.cpp','herramientas/tree_converter30/tree_export.cpp','herramientas/tree_converter30/CMakeLists.txt'])
    names.update('herramientas/'+n+'.py' for n in ('tree_assets','tests_trees','verificar_recursos_arboles','trees_live_smoke','trees_native_smoke'))
    names.update(p.relative_to(PROJECT).as_posix() for p,n in tree_files()[1])
    forest=resources['arboles'];need(forest['models']==16 and forest['placements']==981 and forest['original_pack_sources']==101 and forest['sdk_reference_values']==30720 and forest['sdk_maximum_leaf_error']<.002 and forest['all_sdk_trees_reexported'],'Faltan recursos originales de árboles')
    need(native.get('app_trees_state_cleared') and native.get('temporary_tree_files_removed'),'Árboles sin limpiar')
    tree_cases={n:live['results'][n]['world_trees_test'] for n in ('android_target_npc','android_target_enemy')}
    for case in tree_cases.values():
        need(all(case.get(k) is True for k in ('original_catalog_verified','original_tree_collisions_loaded','culling_accounted','gpu_budget_verified')),'Catálogo físico de árboles incompleto')
        t=case['initial'];expected=forest['map_gpu_bytes']['metin2_map_a1'];need(t['trees_manifest_sha256']==forest['manifest_sha256'] and t['trees_placements']==368 and t['trees_models']==14 and t['trees_collision_shapes']==804,'Árboles físicos diferentes del catálogo')
        for k in ('geometry_bytes','texture_bytes','leaf_table_bytes'):need(t['trees_'+k]==expected[k],'Memoria física de árbol diferente del recurso')
    for k in ('real_touchscreen_events','forest_drawn','camera_leaf_update_verified','zoom_verified','no_character_movement','leaf_and_shadow_draws'):need(tree_cases['android_target_npc'].get(k) is True,'Falta prueba de bosque: '+k)
    water=resources['agua'];need(water['files']==151 and water['cells']==60 and water['frames']==30 and water['original_pack_sources']==153 and water['all_cell_geometry_verified'] and water['all_textures_decoded'],'Faltan recursos originales de agua')
    need(native.get('app_water_state_cleared') and native.get('temporary_water_files_removed'),'Agua sin limpiar')
    need(live.get('water_verification_requested') and len(live['qa_accounts'])==3 and len(live['cleanup_results'])==3,'Falta la prueba propia de orilla')
    water_cases={n:live['results'][n]['world_water_test'] for n in ('android_target_npc','android_target_enemy','android_water')}
    for v in water_cases.values():
        need(all(v.get(k) is True for k in ('original_catalog_verified','gpu_budget_verified','stream_window_verified')),'Falta verificar agua física')
        w=v['initial'];need(w['water_ready'] and w['water_manifest_sha256']==water['manifest_sha256'] and w['water_texture_bytes']==10485720,'Agua física distinta del catálogo')
    bank=water_cases['android_water']
    for k in ('real_touchscreen_events','shore_drawn','full_texture_loop_verified','vertical_wave_verified','zoom_verified','water_visible_after_zoom','no_character_movement'):need(bank.get(k) is True,'Falta prueba junto al río: '+k)
    need(bank['animated']['water_frame_mask']==(1<<30)-1 and bank['animated']['water_wave_transitions']>=2 and bank['visible']['water_visible']>0 and bank['visible']['water_near_draws']>0,'No se observó la animación completa')
    need(live['results']['android_water']['actor_test']['session_cleared_after_back'],'Orilla sin desconectar')
    names.update('compartido/'+n for n in ('WaterGeometry.cmake','include/m2/world/WaterGeometry.h','src/WaterGeometry.cpp','tests/water_geometry_test.cpp','tests/water_reference.cpp'))
    names.update(['plataformas/android/WaterView.h','plataformas/android/WaterView.cpp','plataformas/android/WaterResources.inc','plataformas/android/CMakeLists.txt','plataformas/android/AndroidManifest.xml','README.md','ESTADO.md'])
    names.update('herramientas/'+n+'.py' for n in ('water_assets','tests_water','verificar_recursos_agua','water_live_smoke','water_native_smoke','verificar_hito33','entregar_hito33'))
    names.update(p.relative_to(PROJECT).as_posix() for p,n in water_files()[1])
    shadows=resources['sombras'];need(shadows['files']==64 and shadows['maps']==3 and shadows['cells']==60 and shadows['original_pack_sources']==66 and shadows['all_textures_decoded'] and shadows['original_background_lighting_verified'],'Faltan sombras originales')
    need(native.get('app_terrain_shadow_state_cleared') and native.get('temporary_terrain_shadow_files_removed'),'Sombras sin limpiar')
    shadow_cases={n:live['results'][n]['terrain_shadow_test'] for n in ('android_target_npc','android_target_enemy','android_water')}
    for v in shadow_cases.values():
        need(all(v.get(k) is True for k in ('original_catalog_verified','gpu_budget_verified','stream_window_verified','drawn')),'Falta comprobar sombras físicas')
        s=v['state'];need(s['terrain_shadow_ready'] and s['terrain_shadow_manifest']==shadows['manifest_sha256'] and s['terrain_shadow_cells'] in (6,9) and s['terrain_shadow_bytes']==s['terrain_shadow_cells']*262144 and s['terrain_shadow_draws']>0,'Sombras físicas distintas del catálogo')
    names.update('compartido/'+n for n in ('TerrainShadow.cmake','include/m2/world/TerrainShadow.h','src/TerrainShadow.cpp','tests/terrain_shadow_test.cpp','tests/terrain_shadow_reference.cpp'))
    names.add('plataformas/android/TerrainShadowResources.inc')
    names.add('herramientas/android_smoke.py')
    names.update('herramientas/'+n+'.py' for n in ('terrain_shadow_assets','tests_terrain_shadow','terrain_shadow_live_smoke','terrain_shadow_native_smoke','verificar_recursos_sombras','verificar_hito33','entregar_hito33'))
    names.update(p.relative_to(PROJECT).as_posix() for p,n in shadow_files()[1])
    dynamic=resources['sombras-dinamicas'];need(dynamic['files']==2 and dynamic['size']==512 and dynamic['gpu_bytes']==1048576 and dynamic['native_reference_values']==1125 and dynamic['original_configuration_verified'],'Falta la configuración dinámica original')
    need(native.get('app_dynamic_shadow_state_cleared') and native.get('temporary_dynamic_shadow_files_removed'),'Sombras dinámicas sin limpiar')
    dynamic_cases={n:live['results'][n]['dynamic_shadow_test'] for n in ('android_target_npc','android_target_enemy','android_water')}
    for n,v in dynamic_cases.items():
        need(all(v.get(k) is True for k in ('original_projection_verified','real_mesh_silhouette_verified','gpu_readback_verified','animated_mask_verified','pose_synchronization_verified','gpu_budget_verified')),'Falta verificar la silueta dinámica')
        s=v['state'];need(s['dynamic_shadow_ready'] and s['dynamic_shadow_manifest']==dynamic['manifest_sha256'] and s['dynamic_shadow_gpu_bytes']==1048576 and s['dynamic_shadow_errors']==0 and s['dynamic_shadow_white_border'] and s['dynamic_shadow_dark_pixels']>=10 and s['dynamic_shadow_mask_changes']>=1,'Textura física de sombra incompleta')
        if n=='android_target_npc':need(s['dynamic_shadow_npc_draws']>0 and s['dynamic_shadow_weapon_draws']>0,'Falta sombra del NPC o arma')
        if n=='android_target_enemy':need(s['dynamic_shadow_enemy_draws']>0,'Falta la sombra de enemigos reales')
    names.update('compartido/'+n for n in ('DynamicShadow.cmake','include/m2/world/DynamicShadow.h','src/DynamicShadow.cpp','tests/dynamic_shadow_test.cpp','tests/dynamic_shadow_reference.cpp'))
    names.update('plataformas/android/'+n for n in ('DynamicShadowView.h','DynamicShadowView.cpp','DynamicShadowResources.inc','CharacterView.h','CharacterView.cpp','ActorView.h','ActorView.cpp'))
    names.update('herramientas/'+n+'.py' for n in ('dynamic_shadow_assets','tests_dynamic_shadow','dynamic_shadow_live_smoke','dynamic_shadow_native_smoke','verificar_recursos_sombras_dinamicas','verificar_hito33','entregar_hito33'))
    names.update(p.relative_to(PROJECT).as_posix() for p,n in dynamic_files()[1])
    report=dict(version='0.33.0',status='verified-original-dynamic-shadows',created_utc=datetime.now(timezone.utc).isoformat(),apk_sha256=digest,apk_bytes=apk.stat().st_size,
        shared_contracts=64,python_checks=tests.testsRun,pc_compiled=True,pc_deployed=False,android_abis=built['abis_compiled'],resources=resources,physical_test_complete=True,cleanup_complete=True,
        physical_dynamic_shadows=dynamic_cases,physical_terrain_shadows=shadow_cases,physical_water=water_cases,physical_trees=tree_cases,activity_recreation=lifecycle,physical_collisions=collision_cases,physical_objects=objects_cases,physical_fog=fog_cases,physical_sky=sky,sky_reentry=again,combat_regression=mob,native=native,captures=captures,evidence_files=evidence,source_sha256={n:sha(PROJECT/n) for n in sorted(names)},
        limits=['Static buildings and original LOD0 trees of three initial cities; distant tree LOD/full-tree billboards, temporal leaf rocking, dynamic shadows on buildings, actor shade tint, ambience/effects, full lighting and other maps remain pending','Occluder fading, occlusion-aware actor picking, collision with dynamic actors and mounts/other races remain pending; warrior sphere and camera use original dimensions','One missing legacy model reference excludes three Chunjo placements; all 208 available source models contain no animation','PC keeps its original renderer over shared resource/placement contracts; full Android gameplay remains in development'])
    (PROJECT/'verificacion/hito-33.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(success=True,status=report['status'],contracts=64,python_checks=tests.testsRun,physical_test_complete=True,apk_sha256=digest)))
if __name__=='__main__':main()
