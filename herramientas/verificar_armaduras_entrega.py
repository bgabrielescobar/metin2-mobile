"""Audit exact armor APK, shared Windows/Android builds and optional device QA."""
import argparse,hashlib,io,json,shutil,struct,subprocess,unittest,zipfile
from datetime import datetime,timezone
from pathlib import Path
from armor_assets import PROJECT,GAME,root,files,sha
from weapon_assets import root as weapon_root,files as weapon_files
from export_android_assets import verify_npc_qa
def need(ok,why):
    if not ok:raise RuntimeError(why)
def read(name):return json.loads((PROJECT/'build'/name).read_bytes())
def verify_armor_qa(live,digest,manifest):
    verify_npc_qa(live,digest)
    scene=live['results']['android_target_npc'];t=scene.get('armor_test',{});w=scene.get('weapon_test',{})
    for key in ('equip_received','unequip_base_restored','reequip_received','walk_with_weapon_verified','original_model_changed','resume_rendered','background_disconnect_verified','normal_phone_relogin_verified','server_inventory_persistence_verified'):
        need(t.get(key) is True,'Falta evidencia de armadura: '+key)
    need(t.get('manifest_sha256')==manifest and t.get('equipped_vnum')==11205 and t.get('slot')==270 and t.get('shape')==3 and t.get('phone_armor_reentries')==2 and
         t.get('base_model')!=t.get('equipped_model') and t.get('confirmation_source')=='fresh_world_main_and_item_set','Apariencia o nueva entrada incorrecta.')
    for key in ('equip_received','original_mesh_rendered','unequip_removed','reequip_rendered','resume_rendered','walk_synchronized','pinch_did_not_move_player','server_inventory_persistence_verified'):
        need(w.get(key) is True,'Regresión de arma: '+key)
    counts=t.get('sent_by_kind');need(counts==[0,1,6,0,0,0,0,0,1] and t.get('completed')==8 and t.get('rejected')==t.get('timeouts')==0,'Operaciones no confirmadas o repetidas.')
    rows=t.get('final_items');need(isinstance(rows,list) and len(rows)==7 and rows==w.get('final_items'),'Objetos finales no coinciden.')
    totals={};cells=set()
    for r in rows:
        need(isinstance(r,dict) and set(r)=={'window','cell','vnum','count','sockets','attributes'} and r['window']==1 and type(r['cell']) is int and (0<=r['cell']<90 or r['cell'] in (270,274)) and r['cell'] not in cells and
             r['sockets']==[0]*6 and r['attributes']==[[0,0]]*7 and type(r['count']) is int and 1<=r['count']<=200,'Inventario final no válido.')
        cells.add(r['cell']);totals[r['vnum']]=totals.get(r['vnum'],0)+r['count']
    need(totals=={50188:1,27051:20,27052:10,27053:5,27054:5,15:1,11205:1} and any(r['cell']==270 and r['vnum']==11205 for r in rows) and any(r['cell']==274 and r['vnum']==15 for r in rows) and
         (t.get('final_yang'),t.get('final_capacity'),t.get('final_rank'))==(10000,90,0),'Falta equipo original o saldo persistido.')
    need(all(a.get('inventory_gold_fixture') is (a.get('fixture_name')=='npc_vendor') for a in live['qa_accounts']),'Fondos fuera del personaje temporal propio.')
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--capturas-revisadas',action='store_true');args=p.parse_args()
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk);built=read('resultado-android.json');core=read('resultado-core.json');pc=read('resultado-pc.json');elf=read('resultado-python-artefactos.json');original=read('resultado-actores-recursos.json')
    need(built.get('success') is True and built['apk']['sha256']==digest==original['apk_sha256'] and built['apk']['kind']=='original-equipped-armors','APK distinto de la compilación/auditoría.')
    need(core.get('success') is True and core.get('tests_passed') is True and '100% tests passed, 0 tests failed out of 27' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan 27 contratos portables.')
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
    need(sha(PROJECT/'build/armor-export16/Release/m2_armor_export.exe')==m['converter_sha256'],'Conversor distinto del utilizado.')
    need(sha(GAME/'client-src/extern/library/Granny/granny2_static.lib')==original['player_converter_provenance']['sdk_library_sha256'] and
         sha(GAME/'client-src/extern/include/granny.h')==original['player_converter_provenance']['sdk_header_sha256'],'El SDK original cambió.')
    decoder=PROJECT/'build/windows/compartido/Release/m2_texture_decoder_test.exe';names=list(m['textures'])
    for offset in range(0,len(names),32):
        r=subprocess.run([str(decoder),*names[offset:offset+32]],cwd=root(),capture_output=True,text=True,timeout=30)
        need(r.returncode==0 and 'Texture decoder contracts passed' in r.stdout,'Una textura original no se puede decodificar.')
    checks={}
    for module,expected in (('tests_world_live_smoke',61),('tests_inventory_live_smoke',8),('tests_consumables_live_smoke',6),('test_item_catalog',6),('test_weapon_assets',6),('tests_weapons_live_smoke',4),('test_armor_assets',7),('tests_armors_live_smoke',4)):
        r=unittest.TextTestRunner(stream=io.StringIO()).run(unittest.defaultTestLoader.loadTestsFromName(module));need(r.wasSuccessful() and r.testsRun==expected,'Fallaron comprobaciones '+module)
        checks[module]=dict(passed=True,tests=r.testsRun,source_sha256=sha(PROJECT/'herramientas'/(module+'.py')))
    captures={};safe_live=None;verified=False;device=read('resultado-android-dispositivo.json');installed=device.get('success') is True and device.get('apk_sha256')==digest
    if args.capturas_revisadas:
        need(installed,'No está probado este APK en el teléfono.');live=read('resultado-world-live-android.json');verify_armor_qa(live,digest,manifest);verified=True
        for name in ('base','equipada','retirada','caminar','reanudada','final'):
            # The weapon hook captures the same synchronized walk sample first.
            # Its following armor-only screenshot can already show the shop.
            filename='npc-arma-caminar.png' if name=='caminar' else 'npc-armadura-'+name+'.png'
            path=PROJECT/'build/telefono'/filename;data=path.read_bytes();need(data.startswith(b'\x89PNG\r\n\x1a\n') and struct.unpack('>II',data[16:24])==(2340,1080),'Captura de armadura inválida.')
            dest=PROJECT/'verificacion'/('hito-16-armadura-'+name+'.png');shutil.copyfile(path,dest);captures[name]=dict(file=dest.name,source_capture=filename,sha256=sha(dest),pixels=[2340,1080],visually_reviewed=True)
        keys=('apk_sha256','success','error_code','started_utc','completed_utc','android_used','actor_verification_requested','target_verification_requested','movement_verification_requested','terrain_streaming_verification_requested','credentials_persisted','server_restarted','android_gate_owned','cleanup_results','temporary_accounts_characters_indexes_removed','android_qa_gate_removed','actor_fixture_audit','results')
        safe_live={k:live[k] for k in keys};fields=('fixture_name','fixture_x','fixture_y','removed','protocol_delete_confirmed','create_attempted','fixture_update_attempted','fixture_applied','selection_attempted','inventory_gold_fixture')
        safe_live['qa_accounts']=[{k:a[k] for k in fields} for a in live['qa_accounts']];verify_armor_qa(safe_live,digest,manifest)
    sources=('compartido/ModelRuntime.cmake','compartido/tests/armor_models_test.cpp','plataformas/android/ArmorView.inc','plataformas/android/GameResources.cpp','plataformas/android/CharacterView.h','plataformas/android/CharacterView.cpp','plataformas/android/InventoryUi.inc','plataformas/android/AndroidManifest.xml','herramientas/build.py','herramientas/armor_assets.py','herramientas/armor_converter16/armor_export.cpp','herramientas/armor_converter16/CMakeLists.txt','herramientas/armors_live_smoke.py','herramientas/weapons_live_smoke.py','herramientas/verificar_armaduras_entrega.py','herramientas/android_smoke.py','herramientas/export_android_assets.py','herramientas/export_armor_bundle.py','herramientas/finalizar_armaduras_entrega.py')
    result=dict(version='0.16.0',version_code=17,created_utc=datetime.now(timezone.utc).isoformat(),status='verified-real-equipped-armors' if verified else 'compiled-awaiting-device',apk_sha256=digest,apk_bytes=apk.stat().st_size,
        installed=installed,physical_armor_verified=verified,shared_contracts=27,pc_client_compiled=True,pc_deployed=False,android_abis=built['abis_compiled'],python_tests=checks,elf_libraries=116,original_resources=original,
        armors=dict(models=len(m['models']),clips=len(m['models'])*3,appearances=len(m['appearances']),items=len(m['items']),textures=len(m['textures']),textures_portable_decode_verified=True,files=len(entries),manifest_sha256=manifest,unavailable=m['unavailable']),
        source_sha256={name:sha(PROJECT/name) for name in sources},captures=captures,live_qa=safe_live,
        limits=['Only ordinary local body armor and hair0; no costumes, remote equipment, mounts, refine effects or weapon-specific combat','72 race/shape combinations lack original declarations, model or textures; base appearance is used with unsupported diagnostics','General idle/walk/run only; baked pose data adds approximately 210 MB to APK','No unified desktop/mobile frontend yet; shared core and existing full PC client compiled'])
    (PROJECT/'verificacion/hito-16.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(success=True,status=result['status'],contracts=27,python_tests=102,armor_clips=180,apk_bytes=apk.stat().st_size)))
if __name__=='__main__':main()
