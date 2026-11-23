"""Audit the current APK and record inventory evidence without inventing device QA."""
import argparse,hashlib,io,json,shutil,struct,sys,unittest,zipfile
from datetime import datetime,timezone
from pathlib import Path
from export_android_assets import verify_inventory_qa
from item_catalog import validate
PROJECT=Path(__file__).resolve().parents[1]
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def read(name):return json.loads((PROJECT/'build'/name).read_bytes())
def need(value,message):
    if not value:raise RuntimeError(message)
def main():
    sys.stdout.reconfigure(encoding='utf-8');parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--capturas-revisadas',action='store_true');args=parser.parse_args()
    built=read('resultado-android.json');core=read('resultado-core.json');elf=read('resultado-python-artefactos.json');actors=read('resultado-actores-recursos.json')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk)
    need(built.get('success') is True and built['apk']['kind']=='original-inventory-commerce' and digest==built['apk']['sha256']==actors['apk_sha256'],'APK distinto de la compilación/auditoría.')
    need(core.get('success') is True and core.get('tests_passed') is True and '100% tests passed, 0 tests failed out of 24' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan los 24 contratos del núcleo.')
    need(all(elf.get(k) is True for k in ('success','all_loads_16k','dependency_closure','apk_bytes_match')),'Falló la auditoría ELF.')
    with zipfile.ZipFile(apk) as package:
        count=0
        for abi,rows in elf['libraries'].items():
            for row in rows:
                need(hashlib.sha256(package.read('lib/'+abi+'/'+row['name'])).hexdigest()==row['sha256'],'ELF distinto del auditado.');count+=1
        need(count==116,'Faltan bibliotecas en el APK.')
        payload=package.read('assets/item-labels-es.json');catalog=validate(json.loads(payload))
        need(payload==(PROJECT/'datos/item-labels-es.json').read_bytes(),'Catálogo de nombres/equipo distinto.')
    need(actors.get('success') is True and actors['packs_verified']==12 and actors['animation_clips_verified']==24 and actors['actor_clips_verified']==9,'Modelos/paquetes incompletos.')
    checks={}
    for module,expected in (('tests_world_live_smoke',61),('tests_inventory_live_smoke',8),('test_item_catalog',4)):
        suite=unittest.defaultTestLoader.loadTestsFromName(module);r=unittest.TextTestRunner(stream=io.StringIO()).run(suite)
        need(r.wasSuccessful() and r.testsRun==expected,'Fallaron las guardas '+module);checks[module]=dict(passed=True,tests=r.testsRun,source_sha256=sha(PROJECT/'herramientas'/(module+'.py')))
    install_path=PROJECT/'build/resultado-android-instalacion.json';install=json.loads(install_path.read_bytes()) if install_path.exists() else {}
    installed=install.get('installed') is True and install.get('apk_sha256')==digest
    live_path=PROJECT/'build/resultado-world-live-android.json';live=json.loads(live_path.read_bytes()) if live_path.exists() else {}
    device_path=PROJECT/'build/resultado-android-dispositivo.json';device=json.loads(device_path.read_bytes()) if device_path.exists() else {}
    if device.get('success') is True and device.get('apk_sha256')==digest:
        installed=True
        if install.get('apk_sha256')!=digest:install=dict(installed=True,version='0.13.0',apk_sha256=digest,source='android_smoke_exact_apk')
    physical=live.get('success') is True and live.get('apk_sha256')==digest and device.get('success') is True and device.get('apk_sha256')==digest
    if args.capturas_revisadas:need(physical,'Falta la prueba real del inventario y del arranque de este APK en el teléfono.')
    captures={};verified=False;safe_live=None
    output=PROJECT/'verificacion';output.mkdir(exist_ok=True)
    if physical and args.capturas_revisadas:
        verify_inventory_qa(live,digest);verified=True
        for name in ('compra','mochila','equipado','venta','final'):
            source=PROJECT/'build/telefono'/('npc-inventario-'+name+'.png');data=source.read_bytes()
            need(data.startswith(b'\x89PNG\r\n\x1a\n') and struct.unpack('>II',data[16:24])==(2340,1080),'Captura inválida.')
            dest=output/('hito-13-'+name+'.png');shutil.copyfile(source,dest);captures[name]=dict(file=dest.name,sha256=sha(dest),pixels=[2340,1080],visually_reviewed=True)
        fields=('apk_sha256','success','error_code','started_utc','completed_utc','android_used','actor_verification_requested','target_verification_requested',
            'movement_verification_requested','terrain_streaming_verification_requested','credentials_persisted','server_restarted','android_gate_owned',
            'cleanup_results','temporary_accounts_characters_indexes_removed','android_qa_gate_removed','actor_fixture_audit','results')
        safe_live={k:live[k] for k in fields};account_fields=('fixture_name','fixture_x','fixture_y','removed','protocol_delete_confirmed','create_attempted','fixture_update_attempted','fixture_applied','selection_attempted','inventory_gold_fixture')
        safe_live['qa_accounts']=[{k:a[k] for k in account_fields} for a in live['qa_accounts']];verify_inventory_qa(safe_live,digest)
    sources=['compartido/include/m2/net/Inventory.h','compartido/src/Inventory.cpp','compartido/src/InventoryClient.inc','compartido/Inventory.cmake',
        'compartido/include/m2/net/GameClient.h','compartido/src/GameClient.cpp','compartido/tests/inventory_test.cpp','compartido/tests/game_client_test.cpp',
        'compartido/tests/game_probe.cpp','plataformas/android/GameResources.cpp','plataformas/android/InventoryUi.inc','plataformas/android/NpcUi.inc',
        'plataformas/android/AndroidManifest.xml','herramientas/item_catalog.py','datos/item-labels-es.json','herramientas/inventory_live_smoke.py',
        'herramientas/tests_inventory_live_smoke.py','herramientas/export_android_assets.py','herramientas/verificar_inventario_entrega.py']
    result=dict(version='0.13.0',status='verified-real-inventory-and-commerce' if verified else 'compiled-installed-awaiting-device-inventory-test' if installed else 'compiled-awaiting-device-test',
        recorded_utc=datetime.now(timezone.utc).isoformat(),apk_sha256=digest,apk_bytes=apk.stat().st_size,android_build=built,
        core_tests_passed=24,helper_guards=checks,elf_audit=elf,original_resources=actors,item_metadata=dict(format=catalog['format'],count=len(catalog['items']),sha256=hashlib.sha256(payload).hexdigest()),
        installed=installed,installation=install if installed else None,physical_inventory_verified=verified,device=device if verified else None,
        android_world=safe_live,captures=captures,source_sha256={p:sha(PROJECT/p) for p in sources},
        limitations=['Equipment slots/stats are real; equipped 3D appearance remains pending.',
            'No consumable activation, split stacks, drag/drop, bulk sale or remote warehouse UI in this phase.',
            'Sale from cells 256-269 is blocked because the existing server batch-sale code narrows the cell to BYTE; move the item into the first five pages first.',
            'Physical UI/trade/persistence must not be considered tested unless physical_inventory_verified is true.'])
    (output/'hito-13.json').write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print('PASS inventario 0.13.0: 24 contratos, 73 guardas Python, 116 ELF; '+('prueba real y persistencia verificadas.' if verified else 'prueba física pendiente.'))
if __name__=='__main__':main()
