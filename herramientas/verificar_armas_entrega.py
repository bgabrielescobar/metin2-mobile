"""Certify original equipped-weapon data and exact-APK device evidence."""
import argparse,hashlib,io,json,shutil,struct,sys,unittest,zipfile
from datetime import datetime,timezone
from pathlib import Path
from export_android_assets import verify_npc_qa
from weapon_assets import PROJECT,files,root
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def need(v,why):
    if not v:raise RuntimeError(why)
def read(name):return json.loads((PROJECT/'build'/name).read_bytes())
def verify_weapon_qa(report,digest,manifest):
    verify_npc_qa(report,digest);t=report['results']['android_target_npc'].get('weapon_test',{})
    need(all(t.get(k) is True for k in ('equip_received','original_mesh_rendered','unequip_removed','reequip_rendered','resume_rendered','background_disconnect_verified','normal_phone_relogin_verified','walk_synchronized','pinch_did_not_move_player','server_inventory_persistence_verified')),'Falta un paso físico de arma equipada.')
    need(t.get('equipped_vnum')==15 and t.get('slot')==274 and t.get('manifest_sha256')==manifest and type(t.get('vertices')) is int and t['vertices']>0 and
        type(t.get('gpu_bytes')) is int and 0<t['gpu_bytes']<=64*1024*1024,'No corresponde el modelo original del APK.')
    counts=t.get('sent_by_kind')
    need(isinstance(counts,list) and len(counts)==9 and all(type(n) is int and 0<=n<=1000000 for n in counts) and counts[0]==0 and counts[1]>=1 and counts[2:]==[3,0,0,0,0,0,1] and
        t.get('completed')==sum(counts) and t.get('rejected')==t.get('timeouts')==0,'Operaciones repetidas, rechazadas o sin confirmar.')
    rows=t.get('final_items');need(isinstance(rows,list) and len(rows)==7,'Inventario final de aprendiz incompleto.')
    seen=set();quantities={}
    for r in rows:
        need(isinstance(r,dict) and set(r)=={'window','cell','vnum','count','sockets','attributes'} and type(r['window']) is int and r['window']==1 and type(r['cell']) is int and
            (0<=r['cell']<90 or r['cell']==274) and r['cell'] not in seen and type(r['vnum']) is int and type(r['count']) is int and 1<=r['count']<=200 and
            isinstance(r['sockets'],list) and len(r['sockets'])==6 and all(type(n) is int and n==0 for n in r['sockets']) and
            isinstance(r['attributes'],list) and len(r['attributes'])==7 and all(isinstance(a,list) and len(a)==2 and all(type(n) is int and n==0 for n in a) for a in r['attributes']),
            'Piedras, atributos, cantidad o casilla final inválidos.')
        seen.add(r['cell']);quantities[r['vnum']]=quantities.get(r['vnum'],0)+r['count']
    need(quantities=={50188:1,27051:20,27052:10,27053:5,27054:5,15:1,11205:1} and any(r['cell']==274 and r['vnum']==15 for r in rows) and
        t.get('final_yang')==10000 and t.get('final_capacity')==90 and t.get('final_rank')==0 and t.get('confirmation_source')=='fresh_world_main_and_item_set','No coincide el inventario confirmado en una nueva sesión.')
    need(all(a.get('inventory_gold_fixture') is (a.get('fixture_name')=='npc_vendor') for a in report['qa_accounts']),'Fondos fuera del personaje temporal permitido.')
def main():
    sys.stdout.reconfigure(encoding='utf-8');p=argparse.ArgumentParser(description=__doc__);p.add_argument('--capturas-revisadas',action='store_true');args=p.parse_args()
    built=read('resultado-android.json');core=read('resultado-core.json');elf=read('resultado-python-artefactos.json');original=read('resultado-actores-recursos.json')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk);base=root();weapons,entries=files(base);manifest=sha(base/'manifest.json')
    need(built.get('success') is True and built['apk']['kind']=='original-equipped-weapons' and built['apk']['sha256']==digest==original['apk_sha256'],'APK distinto de la auditoría.')
    need(core.get('success') is True and core.get('tests_passed') is True and '100% tests passed, 0 tests failed out of 26' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan los 26 contratos.')
    need(all(elf.get(k) is True for k in ('success','all_loads_16k','dependency_closure','apk_bytes_match')) and original.get('success') is True and original['packs_verified']==12 and original['animation_clips_verified']==24 and original['actor_clips_verified']==9,'Falló una auditoría de recursos.')
    with zipfile.ZipFile(apk) as z:
        need({n for n in z.namelist() if n.startswith('assets/weapons/')}=={'assets/weapons/'+name for _,name in entries},'Dependencia de armas distinta.')
        for path,name in entries:need(z.read('assets/weapons/'+name)==path.read_bytes(),'Bytes de arma/textura distintos del APK.')
        count=0
        for abi,rows in elf['libraries'].items():
            for row in rows:need(hashlib.sha256(z.read('lib/'+abi+'/'+row['name'])).hexdigest()==row['sha256'],'ELF modificado.');count+=1
        need(count==116,'Faltan bibliotecas.')
    for r in weapons['source_inputs']:need(sha(PROJECT.parent/r['path'])==r['sha256'],'Fuente original/conversor de armas cambiado.')
    converter=PROJECT/'build/weapon-export15/Release/m2_weapon_export.exe'
    sdk_library=PROJECT.parent/'client-src/extern/library/Granny/granny2_static.lib';sdk_header=PROJECT.parent/'client-src/extern/include/granny.h'
    need(sha(converter)==weapons['converter_sha256'] and sha(sdk_library)==original['player_converter_provenance']['sdk_library_sha256'] and
        sha(sdk_header)==original['player_converter_provenance']['sdk_header_sha256'],'Conversor/SDK distinto del utilizado en la exportación.')
    checks={}
    for module,expected in (('tests_world_live_smoke',61),('tests_inventory_live_smoke',8),('tests_consumables_live_smoke',6),('test_item_catalog',6),('test_weapon_assets',6),('tests_weapons_live_smoke',4)):
        r=unittest.TextTestRunner(stream=io.StringIO()).run(unittest.defaultTestLoader.loadTestsFromName(module));need(r.wasSuccessful() and r.testsRun==expected,'Fallaron comprobaciones '+module)
        checks[module]=dict(passed=True,tests=r.testsRun,source_sha256=sha(PROJECT/'herramientas'/(module+'.py')))
    live=read('resultado-world-live-android.json');device=read('resultado-android-dispositivo.json');installed=device.get('success') is True and device.get('apk_sha256')==digest
    physical=installed and live.get('success') is True and live.get('apk_sha256')==digest;captures={};safe_live=None;verified=False;output=PROJECT/'verificacion';output.mkdir(exist_ok=True)
    if args.capturas_revisadas:
        need(physical,'Falta la prueba física de este APK.');verify_weapon_qa(live,digest,manifest);verified=True
        for name in ('equipada','retirada','reanudada','caminar','final'):
            path=PROJECT/'build/telefono'/('npc-arma-'+name+'.png');data=path.read_bytes();need(data.startswith(b'\x89PNG\r\n\x1a\n') and struct.unpack('>II',data[16:24])==(2340,1080),'Captura inválida.')
            dest=output/('hito-15-arma-'+name+'.png');shutil.copyfile(path,dest);captures[name]=dict(file=dest.name,sha256=sha(dest),pixels=[2340,1080],visually_reviewed=True)
        keys=('apk_sha256','success','error_code','started_utc','completed_utc','android_used','actor_verification_requested','target_verification_requested','movement_verification_requested',
            'terrain_streaming_verification_requested','credentials_persisted','server_restarted','android_gate_owned','cleanup_results','temporary_accounts_characters_indexes_removed','android_qa_gate_removed','actor_fixture_audit','results')
        safe_live={k:live[k] for k in keys};fields=('fixture_name','fixture_x','fixture_y','removed','protocol_delete_confirmed','create_attempted','fixture_update_attempted','fixture_applied','selection_attempted','inventory_gold_fixture')
        safe_live['qa_accounts']=[{k:a[k] for k in fields} for a in live['qa_accounts']];verify_weapon_qa(safe_live,digest,manifest)
    sources=['compartido/include/m2/model/AttachmentPose.h','compartido/src/AttachmentPose.cpp','compartido/tests/attachment_pose_test.cpp','compartido/ModelRuntime.cmake',
        'plataformas/android/CharacterView.h','plataformas/android/CharacterView.cpp','plataformas/android/GameResources.cpp','plataformas/android/WeaponView.inc','plataformas/android/InventoryUi.inc',
        'plataformas/android/AndroidManifest.xml','herramientas/build.py','herramientas/weapon_assets.py','herramientas/weapon_converter15/weapon_export.cpp','herramientas/weapon_converter15/CMakeLists.txt',
        'herramientas/weapons_live_smoke.py','herramientas/test_weapon_assets.py','herramientas/tests_weapons_live_smoke.py','herramientas/export_android_assets.py','herramientas/export_weapon_bundle.py','herramientas/verificar_armas_entrega.py']
    proof=dict(version='0.15.0',status='verified-real-equipped-weapons' if verified else 'compiled-installed-awaiting-device-weapon-test' if installed else 'compiled-awaiting-device-test',recorded_utc=datetime.now(timezone.utc).isoformat(),
        apk_sha256=digest,apk_bytes=apk.stat().st_size,android_build=built,core_tests_passed=26,helper_guards=checks,elf_audit=elf,original_resources=original,
        weapons=dict(manifest_sha256=manifest,models=len(weapons['models']),items=len(weapons['items']),tracks=24,textures=len(weapons['textures']),files=len(entries),unavailable=weapons['unavailable'],
            converter_sha256=sha(converter),sdk_library_sha256=sha(sdk_library),sdk_header_sha256=sha(sdk_header)),
        installed=installed,physical_weapon_verified=verified,device=device if verified else None,android_world=safe_live,captures=captures,source_sha256={s:sha(PROJECT/s) for s in sources},
        limitations=['Physical validation covers one male warrior and starter sword +5, not all 131 meshes/eight races. All exported tracks/meshes pass the portable decoder.',
            'Only local player weapon appearance is implemented. Body armour, hair/costumes, remote-player equipment, mounted weapons, refinement effects and combat remain pending.',
            'Uses existing general idle/walk/run body clips. Weapon-specific stances and attack animations remain pending.',
            'Android backgrounding intentionally cancels the game session; the resume test reauthenticates normally and verifies the received equipped item/model.',
            'Seven weapon source models are absent in the original local assets; these retain gameplay stats without a substituted model.',
            'The exact historical body/actor converter is certified against the immutable H14 source archive if its local PE binary was rebuilt; original SDK/source and exported data hashes remain checked.'])
    (output/'hito-15.json').write_text(json.dumps(proof,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print('PASS armas 0.15.0: 26 contratos, 91 comprobaciones Python, 131 mallas/24 trayectorias; '+('prueba física y persistencia verificadas.' if verified else 'prueba física pendiente.'))
if __name__=='__main__':main()
