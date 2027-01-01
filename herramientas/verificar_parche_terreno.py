"""Audit the smaller shared-skeleton APK and its numerical/physical regression."""
import argparse,hashlib,io,json,shutil,struct,subprocess,unittest,zipfile
from datetime import datetime,timezone
from pathlib import Path
from skinned_assets import PROJECT,GAME,root,files,sha
from terrain_materials import root as terrain_root,files as terrain_files
from verificar_armaduras_entrega import verify_armor_qa as verify_base_armor_qa
from weapon_assets import root as weapon_root,files as weapon_files
from export_android_assets import verify_npc_qa
def need(ok,why):
    if not ok:raise RuntimeError(why)
def read(name):return json.loads((PROJECT/'build'/name).read_bytes())
def verify_terrain_qa(live,digest,manifest):
    verify_base_armor_qa(live,digest,manifest)
    t=live['results']['android_target_npc'].get('skin_test',{})
    need(t.get('armor_storage')=='shared_skeleton_v1' and t.get('shared_backend_rendered') is True and t.get('shared_backend_reentries')==2 and t.get('armor_reconstructed_clips')==3 and t.get('armor_manifest_sha256')==manifest,'Falta ejecutar el nuevo backend en el teléfono.')
    for name,high in (('armor_bone_bytes',33554432),('armor_mesh_bytes',8388608),('armor_rebuild_us',60000000)):
        need(type(t.get(name)) is int and 1<=t[name]<=high,'Medición de reconstrucción inválida.')
    t=live['results']['android_target_npc'].get('terrain_test',{})
    need(t.get('detailed_terrain_loaded') is True and t.get('terrain_material_layers')==17 and t.get('material_reentries')==2 and t.get('terrain_material_manifest')==sha(terrain_root()/'manifest.json'),'Falta la prueba del nuevo terreno y su reentrada.')
    need(1<=t.get('terrain_anisotropy',0)<=4 and t.get('scene_texture_bytes',0)+t.get('scene_geometry_bytes',0)<=67108864,'Filtrado o presupuesto de terreno incorrecto.')

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--capturas-revisadas',action='store_true');args=p.parse_args()
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk);built=read('resultado-android.json');core=read('resultado-core.json');pc=read('resultado-pc.json');elf=read('resultado-python-artefactos.json');original=read('resultado-actores-recursos.json')
    need(built.get('success') is True and built['apk']['sha256']==digest==original['apk_sha256'] and built['apk']['kind']=='original-detailed-terrain','APK distinto de la compilación/auditoría.')
    need(core.get('success') is True and core.get('tests_passed') is True and '100% tests passed, 0 tests failed out of 30' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan 30 contratos portables.')
    need(pc.get('success') is True and pc.get('pack_adapter_verified') is True and pc.get('deployed') is False,'Falta compilar/verificar el cliente PC.')
    need(all(elf.get(k) is True for k in ('success','all_loads_16k','dependency_closure','apk_bytes_match')) and original.get('success') is True and original['packs_verified']==12,'Falló una auditoría de recursos.')
    m,entries=files(root());manifest=sha(root()/'manifest.json');wm,weapons=weapon_files(weapon_root())
    with zipfile.ZipFile(apk) as z:
        for prefix,data in (('armors',entries),('weapons',weapons)):
            need({n for n in z.namelist() if n.startswith('assets/'+prefix+'/')}=={'assets/'+prefix+'/'+n for _,n in data},'Miembros distintos: '+prefix)
            for path,name in data:need(z.read('assets/'+prefix+'/'+name)==path.read_bytes(),'Bytes del APK distintos: '+name)
        count=0
        for abi,rows in elf['libraries'].items():
            for row in rows:need(hashlib.sha256(z.read('lib/'+abi+'/'+row['name'])).hexdigest()==row['sha256'],'Biblioteca modificada.');count+=1
        need(count==116,'Faltan bibliotecas.')
    for row in m['source_inputs']:need(sha(GAME/row['path'])==row['sha256'],'Fuente de armadura modificada.')
    need(sha(PROJECT/'build/skin-export17/Release/m2_skin_export.exe')==m['converter_sha256'],'Conversor distinto del utilizado.')
    need(sha(GAME/'client-src/extern/library/Granny/granny2_static.lib')==original['player_converter_provenance']['sdk_library_sha256'] and
         sha(GAME/'client-src/extern/include/granny.h')==original['player_converter_provenance']['sdk_header_sha256'],'El SDK original cambió.')
    decoder=PROJECT/'build/windows/compartido/Release/m2_texture_decoder_test.exe';names=list(m['textures'])
    for offset in range(0,len(names),32):
        r=subprocess.run([str(decoder),*names[offset:offset+32]],cwd=root(),capture_output=True,text=True,timeout=30)
        need(r.returncode==0 and 'Texture decoder contracts passed' in r.stdout,'Una textura original no se puede decodificar.')
    checks={}
    for module,expected in (('tests_world_live_smoke',61),('tests_inventory_live_smoke',8),('tests_consumables_live_smoke',6),('test_item_catalog',6),('test_weapon_assets',6),('tests_weapons_live_smoke',4),('test_armor_assets',7),('tests_armors_live_smoke',4),('test_skinned_assets',8),('tests_skin_live_smoke',4),('test_terrain_materials',6),('tests_terrain_live_smoke',4)):
        r=unittest.TextTestRunner(stream=io.StringIO()).run(unittest.defaultTestLoader.loadTestsFromName(module));need(r.wasSuccessful() and r.testsRun==expected,'Fallaron comprobaciones '+module)
        checks[module]=dict(passed=True,tests=r.testsRun,source_sha256=sha(PROJECT/'herramientas'/(module+'.py')))
    captures={};safe_live=None;verified=False;device=read('resultado-android-dispositivo.json');installed=device.get('success') is True and device.get('apk_sha256')==digest
    if args.capturas_revisadas:
        need(installed,'No está probado este APK en el teléfono.');live=read('resultado-world-live-android.json');verify_terrain_qa(live,digest,manifest);verified=True
        for name in ('base','equipada','retirada','caminar','reanudada','final'):
            # The weapon hook captures the same synchronized walk sample first.
            # Its following armor-only screenshot can already show the shop.
            filename='npc-arma-caminar.png' if name=='caminar' else 'npc-armadura-'+name+'.png'
            path=PROJECT/'build/telefono'/filename;data=path.read_bytes();need(data.startswith(b'\x89PNG\r\n\x1a\n') and struct.unpack('>II',data[16:24])==(2340,1080),'Captura de armadura inválida.')
            dest=PROJECT/'verificacion'/('parche-terreno-'+name+'.png');shutil.copyfile(path,dest);captures[name]=dict(file=dest.name,source_capture=filename,sha256=sha(dest),pixels=[2340,1080],visually_reviewed=True)
        keys=('apk_sha256','success','error_code','started_utc','completed_utc','android_used','actor_verification_requested','target_verification_requested','movement_verification_requested','terrain_streaming_verification_requested','credentials_persisted','server_restarted','android_gate_owned','cleanup_results','temporary_accounts_characters_indexes_removed','android_qa_gate_removed','actor_fixture_audit','results')
        safe_live={k:live[k] for k in keys};fields=('fixture_name','fixture_x','fixture_y','removed','protocol_delete_confirmed','create_attempted','fixture_update_attempted','fixture_applied','selection_attempted','inventory_gold_fixture')
        safe_live['qa_accounts']=[{k:a[k] for k in fields} for a in live['qa_accounts']];verify_terrain_qa(safe_live,digest,manifest)
    sources=('plataformas/android/TerrainView.h','plataformas/android/TerrainView.cpp','herramientas/terrain_materials.py','herramientas/terrain_live_smoke.py','herramientas/verificar_parche_terreno.py','compartido/include/m2/model/Skinning.h','compartido/src/Skinning.cpp','compartido/tests/skinning_test.cpp','herramientas/skinned_assets.py','herramientas/skin_converter17/skin_export.cpp','herramientas/skin_converter17/CMakeLists.txt','herramientas/skin_live_smoke.py','herramientas/verificar_animaciones_entrega.py','compartido/ModelRuntime.cmake','compartido/tests/armor_models_test.cpp','plataformas/android/ArmorView.inc','plataformas/android/GameResources.cpp','plataformas/android/CharacterView.h','plataformas/android/CharacterView.cpp','plataformas/android/InventoryUi.inc','plataformas/android/AndroidManifest.xml','herramientas/build.py','herramientas/armor_assets.py','herramientas/armor_converter16/armor_export.cpp','herramientas/armor_converter16/CMakeLists.txt','herramientas/armors_live_smoke.py','herramientas/weapons_live_smoke.py','herramientas/verificar_armaduras_entrega.py','herramientas/android_smoke.py','herramientas/export_android_assets.py','herramientas/export_skin_bundle.py','herramientas/finalizar_animaciones_entrega.py')
    materials,material_entries=terrain_files(terrain_root())
    with zipfile.ZipFile(apk) as package:
        for path,name in material_entries:need(package.read('assets/terrain-materials/'+name)==path.read_bytes(),'Textura de terreno distinta del APK.')
    for row in materials['source_inputs']:need(sha(GAME/row['path'])==row['sha256'],'Fuente de terreno modificada.')
    previous=json.loads((PROJECT/'verificacion/hito-16.json').read_bytes())
    need(m['reference_manifest_sha256']==previous['armors']['manifest_sha256'],'Referencia de armaduras distinta de la versión 0.16.0.')
    records=[]
    for line in (PROJECT/'build/windows/Testing/Temporary/LastTest.log').read_text(encoding='utf-8',errors='replace').splitlines():
        if line.startswith('{"success":true,"meshes":'):
            row=json.loads(line)
            if row.get('reference_compared') is True:records.append(row)
    need(len(records)==1 and records[0]['meshes']==60 and records[0]['reconstructed_clips']==180 and records[0]['shared_clips']==24 and records[0]['max_position_error']<=.002 and records[0]['max_normal_error']<=.00002,'Falta la comparación completa de poses originales.')
    savings=previous['apk_bytes']-apk.stat().st_size
    need(savings>150000000,'No se consiguió la reducción esperada del APK.')
    result=dict(version='0.17.1',version_code=19,created_utc=datetime.now(timezone.utc).isoformat(),status='verified-detailed-terrain' if verified else 'compiled-awaiting-device',apk_sha256=digest,apk_bytes=apk.stat().st_size,
        installed=installed,physical_armor_verified=verified,physical_shared_skeletons_verified=verified,shared_contracts=30,pc_client_compiled=True,pc_deployed=False,android_abis=built['abis_compiled'],python_tests=checks,elf_libraries=116,original_resources=original,
        armors=dict(models=len(m['models']),clips=len(m['models'])*3,appearances=len(m['appearances']),items=len(m['items']),textures=len(m['textures']),textures_portable_decode_verified=True,files=len(entries),manifest_sha256=manifest,unavailable=m['unavailable']),
        terrain_materials=dict(textures=17,maps=3,manifest_sha256=sha(terrain_root()/'manifest.json'),payload_bytes=sum(r['bytes'] for r in materials['files']),blend='Smooth neighboring tile IDs; undefined IDs use minimap fallback; PC multipass splat not yet reproduced'),shared_skeletons=dict(meshes=60,clips=24,files=len(entries),payload_bytes=sum(r['bytes'] for r in m['files']),previous_payload_bytes=m['reference_bytes'],manifest_sha256=manifest,numerical_regression=records[0],previous_apk_bytes=previous['apk_bytes'],apk_saved_bytes=savings,apk_reduction_percent=100*savings/previous['apk_bytes']),source_sha256={name:sha(PROJECT/name) for name in sources},captures=captures,live_qa=safe_live,
        limits=['Only ordinary local body armor and hair0; no costumes, remote equipment, mounts, refine effects or weapon-specific combat','72 race/shape combinations lack original declarations, model or textures; base appearance is used with unsupported diagnostics','General idle/walk/run only; CPU reconstruction at equipment load; same resident baked GPU buffers; no per-frame skinning','No unified desktop/mobile frontend yet; shared core and existing full PC client compiled'])
    (PROJECT/'verificacion/parche-terreno-0.17.1.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(success=True,status=result['status'],contracts=30,python_tests=124,armor_clips=180,apk_bytes=apk.stat().st_size)))
if __name__=='__main__':main()
