"""Publish bounded, reviewed evidence for Android 0.12.0; no device/DB writes."""
import argparse,copy,hashlib,io,json,re,shutil,struct,sys,unittest,zipfile
from datetime import datetime,timezone
from pathlib import Path
from export_android_assets import verify_npc_qa
from item_catalog import validate
PROJECT=Path(__file__).resolve().parents[1]
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def read(name):return json.loads((PROJECT/'build'/name).read_bytes())
def need(value,message):
    if not value:raise RuntimeError(message)

def guard_regressions(report,digest):
    verify_npc_qa(report,digest);rejected=0
    changes=[('approach_verified',False),('catalog_from_server_verified',False),('item_details_verified',False),
        ('modal_did_not_move_player',False),('close_sent',False),('server_end_verified',False),('server_position_verified',False),
        ('keyboard_navigation_verified',False),('purchases_requested',True),('confirmation_source','sql'),('observed_x',1),('shop_tabs',4),('shop_items',121),
        ('shop_icons',121),('shop_atlas_bytes',4194304),('shop_selected_price',0x100000000),('shop_selected_count',0)]
    for field,value in changes:
        bad=copy.deepcopy(report);npc=bad['results']['android_target_npc'];npc['npc_test'][field]=value
        for key in ('android_actor_npc','android_world'):bad['results'][key]=copy.deepcopy(npc)
        try:verify_npc_qa(bad,digest)
        except RuntimeError:rejected+=1
        else:raise RuntimeError('La guarda de entrega aceptó evidencia inválida: '+field)
    for field in ('temporary_accounts_characters_indexes_removed','android_qa_gate_removed','success'):
        bad=copy.deepcopy(report);bad[field]=False
        try:verify_npc_qa(bad,digest)
        except RuntimeError:rejected+=1
        else:raise RuntimeError('La guarda de entrega omitió limpieza/resultado.')
    return dict(positive_cases=1,invalid_evidence_rejected=rejected)

def main():
    sys.stdout.reconfigure(encoding='utf-8')
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--capturas-revisadas',action='store_true');args=parser.parse_args()
    need(args.capturas_revisadas,'Revisa primero las capturas del catálogo, artículo y cierre.')
    built=read('resultado-android.json');device=read('resultado-android-dispositivo.json');core=read('resultado-core.json')
    elf=read('resultado-python-artefactos.json');actors=read('resultado-actores-recursos.json');world=read('resultado-world-live-android.json');qa=read('resultado-world-qa-guards.json')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk)
    need(built.get('success') is True and built['apk']['kind']=='original-npc-interaction' and
        digest==built['apk']['sha256']==device['apk_sha256']==actors['apk_sha256']==world['apk_sha256'] and device.get('success') is True,'APK distinto del instalado/probado/auditado.')
    need(core.get('success') is True and core.get('tests_passed') is True and
        '100% tests passed, 0 tests failed out of 23' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan los 23 contratos del núcleo.')
    need(all(elf.get(k) is True for k in ('success','all_loads_16k','dependency_closure','apk_bytes_match')),'Falló el cierre/alineación de las bibliotecas.')
    with zipfile.ZipFile(apk) as package:
        libraries=0
        for abi,rows in elf['libraries'].items():
            for row in rows:
                need(hashlib.sha256(package.read('lib/'+abi+'/'+row['name'])).hexdigest()==row['sha256'],'ELF distinto del auditado.');libraries+=1
        need(libraries==116,'Faltan bibliotecas en ambas arquitecturas.')
        payload=package.read('assets/item-labels-es.json');catalog=validate(json.loads(payload))
        need(payload==(PROJECT/'datos/item-labels-es.json').read_bytes(),'Catálogo empaquetado distinto.')
    need(actors.get('success') is True and actors['packs_verified']==12 and actors['animation_clips_verified']==24 and
        actors['actor_clips_verified']==9,'Falta auditar los modelos y paquetes del mismo APK.')
    need(qa.get('success') is True and qa['tests_run']==61 and qa['helper_sha256']==sha(PROJECT/'herramientas/world_live_smoke.py'),'Guardas QA incompletas.')
    regression=guard_regressions(world,digest)
    npc=world['results']['android_target_npc'];test=npc['npc_test']
    need(test['item_labels_sha256']==hashlib.sha256(payload).hexdigest() and test['item_labels_count']==len(catalog['items']),'El catálogo activo no corresponde al APK.')
    suite=unittest.defaultTestLoader.loadTestsFromName('test_item_catalog');result=unittest.TextTestRunner(stream=io.StringIO()).run(suite)
    need(result.wasSuccessful() and result.testsRun==4,'Fallaron las guardas de metadatos de objetos.')
    output=PROJECT/'verificacion';output.mkdir(exist_ok=True);captures={}
    for name in ('catalogo','articulo','cerrada'):
        source=PROJECT/'build/telefono'/('npc-'+name+'.png');data=source.read_bytes()
        need(data.startswith(b'\x89PNG\r\n\x1a\n') and struct.unpack('>II',data[16:24])==(2340,1080),'Captura de NPC inválida.')
        destination=output/('hito-12-'+name+'.png');shutil.copyfile(source,destination)
        captures[name]=dict(file=destination.name,sha256=sha(destination),pixels=[2340,1080],visually_reviewed=True)
    # Keep ownership/cleanup facts, never identities, credentials, host addresses
    # or recovery markers. Results already pass the helper's strict field lists.
    fields=('apk_sha256','success','error_code','started_utc','completed_utc','android_used','actor_verification_requested',
        'target_verification_requested','movement_verification_requested','terrain_streaming_verification_requested',
        'credentials_persisted','server_restarted','android_gate_owned','cleanup_results',
        'temporary_accounts_characters_indexes_removed','android_qa_gate_removed','actor_fixture_audit','results')
    live={key:world[key] for key in fields}
    account_fields=('fixture_name','fixture_x','fixture_y','removed','protocol_delete_confirmed','create_attempted',
        'fixture_update_attempted','fixture_applied','selection_attempted')
    live['qa_accounts']=[{key:account[key] for key in account_fields} for account in world['qa_accounts']]
    verify_npc_qa(live,digest)
    sources=['compartido/NpcInteraction.cmake','compartido/CMakeLists.txt','compartido/GameClient.cmake',
        'compartido/include/m2/net/NpcInteraction.h','compartido/src/NpcInteraction.cpp','compartido/include/m2/net/GameClient.h',
        'compartido/src/GameClient.cpp','compartido/tests/npc_interaction_test.cpp','compartido/tests/game_client_test.cpp',
        'plataformas/android/GameResources.cpp','plataformas/android/NpcUi.inc','plataformas/android/AndroidManifest.xml',
        'herramientas/build.py','herramientas/item_catalog.py','datos/item-labels-es.json','herramientas/test_item_catalog.py',
        'herramientas/npc_live_smoke.py','herramientas/export_android_assets.py','herramientas/verificar_npc_entrega.py']
    result=dict(version='0.12.0',status='verified-real-npc-approach-and-read-only-catalog',verified_utc=datetime.now(timezone.utc).isoformat(),
        apk_sha256=digest,apk_bytes=apk.stat().st_size,android_build=built,device=device,core_tests_passed=23,
        catalog_tests_passed=4,qa_guards=qa,export_guards=regression,elf_audit=elf,original_resources=actors,
        android_world=live,captures=captures,source_sha256={p:sha(PROJECT/p) for p in sources},
        prototype_sha256={p:sha(PROJECT.parent/p) for p in ('port-android/prototipo/src/d3d9lite.h','port-android/prototipo/src/d3d9lite.cpp',
            'port-android/prototipo/host-test/mock/GLES3/gl3.h','port-android/prototipo/host-test/mock_gl.cpp',
            'port-android/prototipo/host-test/mock_gl.h','port-android/prototipo/host-test/test_d3d9lite.cpp')},
        dialogue_physical_test=False,dialogue_parser_and_encrypted_peer_test=True,
        limitations=['Catalog only; no purchases/sales or real inventory yet.',
            'NPC dialogue options/NEXT tested with encrypted reference peer, not physically with a quest NPC.',
            'Unsupported INPUT/SELECT_ITEM/CONFIRM_WAIT/cinema conversations exit safely instead of fabricating responses.',
            'One icon unavailable in the current packs for this vendor; its real name/count/price remain selectable.',
            'One ARM64 phone physically tested; x86_64 compiled and audited.',
            'Terrain materials remain provisional; buildings, full combat and equipped appearance remain pending.'])
    (output/'hito-12.json').write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print('PASS hito 12: NPC real, catálogo, precio, cierre/MAIN fresco y limpieza; 23 contratos, 116 ELF.')
if __name__=='__main__':main()
