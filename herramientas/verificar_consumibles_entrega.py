"""Audit Android 0.14.0, requiring exact-APK live evidence before certification."""
import argparse,hashlib,io,json,shutil,struct,sys,unittest,zipfile
from datetime import datetime,timezone
from pathlib import Path
from export_android_assets import verify_npc_qa
from consumables_live_smoke import expected_rewards,quantities
from item_catalog import validate
PROJECT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(value,message):
    if not value:raise RuntimeError(message)
def read(name):return json.loads((PROJECT/'build'/name).read_bytes())

def verify_consumables_qa(report,digest):
    verify_npc_qa(report,digest)
    t=report['results']['android_target_npc'].get('consumables_test',{})
    need(all(t.get(k) is True for k in ('cancel_without_consumption','chest_consumed','all_rewards_received','red_potion_consumed',
        'blue_potion_consumed','movement_potion_consumed','movement_point_received','level_guard_verified','full_recovery_guard_verified',
        'modal_did_not_move_player','yang_unchanged','server_inventory_persistence_verified')),'Falta un paso de consumibles.')
    for key in ('initial_items','final_items'):
        rows=t.get(key);seen=set()
        need(isinstance(rows,list) and 1<=len(rows)<=90,'Lista de objetos inválida.')
        for row in rows:
            need(isinstance(row,dict) and set(row)=={'window','cell','vnum','count','sockets','attributes'},'Campos de objeto inválidos.')
            need(type(row['window']) is int and row['window']==1 and type(row['cell']) is int and 0<=row['cell']<90 and row['cell'] not in seen and
                type(row['vnum']) is int and 1<=row['vnum']<=0xffffffff and type(row['count']) is int and 1<=row['count']<=200 and
                isinstance(row['sockets'],list) and len(row['sockets'])==6 and all(type(v) is int and v==0 for v in row['sockets']) and
                isinstance(row['attributes'],list) and len(row['attributes'])==7 and all(isinstance(a,list) and len(a)==2 and all(type(v) is int and v==0 for v in a) for a in row['attributes']),
                'Posición, cantidad o detalles de recompensa inválidos.')
            seen.add(row['cell'])
    expected=expected_rewards();expected.update({27051:19,27052:9,27054:4})
    need(quantities({'inventory_items':t['initial_items']})=={50187:1} and quantities({'inventory_items':t['final_items']})==expected,'Recompensas/consumos distintos de los esperados.')
    need(all(type(t.get(k)) is int for k in ('hp_before','sp_before','final_hp','final_max_hp','final_sp','final_max_sp','move_speed_before','move_speed_after')) and
        0<t['hp_before']<t['final_hp']==t['final_max_hp'] and 0<t['sp_before']<t['final_sp']==t['final_max_sp'] and
        t['move_speed_after']==t['move_speed_before']+10 and t.get('final_yang')==10000 and t.get('final_capacity')==90 and t.get('final_rank')==0,
        'Faltan recuperación/velocidad reales o cambió el Yang.')
    counts=t.get('sent_by_kind')
    need(isinstance(counts,list) and len(counts)==9 and all(type(v) is int and 0<=v<=10000000 for v in counts) and
        counts[0]==0 and counts[1]>=1 and counts[2:8]==[0]*6 and counts[8]==4 and t.get('completed')==sum(counts) and t.get('rejected')==t.get('timeouts')==0,
        'Operaciones pendientes, duplicadas o sin confirmar.')
    p=t.get('persistence',{})
    need(t.get('confirmation_source')=='fresh_world_main_and_item_set' and all(p.get(k) is True for k in ('success','secure','auth_secure','main_character_ready','points_ready','world_entered','inventory_ready')) and
        p.get('inventory_items')==t['final_items'] and p.get('inventory_yang')==10000 and p.get('inventory_capacity')==90 and p.get('inventory_rank')==0,
        'Falta persistencia en una nueva sesión.')
    need(all(a.get('consumables_vitals_fixture') is (a.get('fixture_name')=='npc_vendor') and a.get('inventory_gold_fixture') is (a.get('fixture_name')=='npc_vendor') for a in report['qa_accounts']),
        'Preparación de recursos fuera del personaje temporal permitido.')

def main():
    sys.stdout.reconfigure(encoding='utf-8');parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--capturas-revisadas',action='store_true');args=parser.parse_args()
    built=read('resultado-android.json');core=read('resultado-core.json');elf=read('resultado-python-artefactos.json');actors=read('resultado-actores-recursos.json')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk)
    need(built.get('success') is True and built['apk']['kind']=='original-consumables' and digest==built['apk']['sha256']==actors['apk_sha256'],'APK distinto de la compilación/auditoría.')
    need(core.get('success') is True and core.get('tests_passed') is True and '100% tests passed, 0 tests failed out of 24' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan los 24 contratos del núcleo.')
    need(all(elf.get(k) is True for k in ('success','all_loads_16k','dependency_closure','apk_bytes_match')),'Falló la auditoría ELF.')
    with zipfile.ZipFile(apk) as package:
        count=0
        for abi,rows in elf['libraries'].items():
            for row in rows:
                need(hashlib.sha256(package.read('lib/'+abi+'/'+row['name'])).hexdigest()==row['sha256'],'ELF distinto del auditado.');count+=1
        need(count==116,'Faltan bibliotecas en el APK.')
        payload=package.read('assets/item-labels-es.json');catalog=validate(json.loads(payload))
        need(payload==(PROJECT/'datos/item-labels-es.json').read_bytes(),'Catálogo distinto del compilado.')
    need(actors.get('success') is True and actors['packs_verified']==12 and actors['animation_clips_verified']==24 and actors['actor_clips_verified']==9,'Modelos/paquetes incompletos.')
    checks={}
    for module,expected in (('tests_world_live_smoke',61),('tests_inventory_live_smoke',8),('tests_consumables_live_smoke',6),('test_item_catalog',6)):
        suite=unittest.defaultTestLoader.loadTestsFromName(module);r=unittest.TextTestRunner(stream=io.StringIO()).run(suite)
        need(r.wasSuccessful() and r.testsRun==expected,'Fallaron las guardas '+module);checks[module]=dict(passed=True,tests=r.testsRun,source_sha256=sha(PROJECT/'herramientas'/(module+'.py')))
    live=read('resultado-world-live-android.json');device=read('resultado-android-dispositivo.json')
    installed=device.get('success') is True and device.get('apk_sha256')==digest
    physical=installed and live.get('success') is True and live.get('apk_sha256')==digest
    if args.capturas_revisadas:need(physical,'Falta la prueba real de consumibles y de arranque de este APK.')
    captures={};verified=False;safe_live=None;output=PROJECT/'verificacion';output.mkdir(exist_ok=True)
    if physical and args.capturas_revisadas:
        verify_consumables_qa(live,digest);verified=True
        for name in ('cofre-confirmar','pociones','movimiento','nivel','recuperado'):
            source=PROJECT/'build/telefono'/('npc-inventario-'+name+'.png');data=source.read_bytes()
            need(data.startswith(b'\x89PNG\r\n\x1a\n') and struct.unpack('>II',data[16:24])==(2340,1080),'Captura inválida.')
            dest=output/('hito-14-'+name+'.png');shutil.copyfile(source,dest);captures[name]=dict(file=dest.name,sha256=sha(dest),pixels=[2340,1080],visually_reviewed=True)
        fields=('apk_sha256','success','error_code','started_utc','completed_utc','android_used','actor_verification_requested','target_verification_requested',
            'movement_verification_requested','terrain_streaming_verification_requested','credentials_persisted','server_restarted','android_gate_owned',
            'cleanup_results','temporary_accounts_characters_indexes_removed','android_qa_gate_removed','actor_fixture_audit','results')
        safe_live={k:live[k] for k in fields}
        account_fields=('fixture_name','fixture_x','fixture_y','removed','protocol_delete_confirmed','create_attempted','fixture_update_attempted','fixture_applied','selection_attempted','inventory_gold_fixture','consumables_vitals_fixture')
        safe_live['qa_accounts']=[{k:a[k] for k in account_fields} for a in live['qa_accounts']];verify_consumables_qa(safe_live,digest)
    sources=['compartido/include/m2/net/Inventory.h','compartido/src/InventoryClient.inc','compartido/include/m2/net/GameClient.h','compartido/src/GameClient.cpp',
        'compartido/tests/game_client_test.cpp','plataformas/android/GameResources.cpp','plataformas/android/InventoryUi.inc','plataformas/android/NpcUi.inc',
        'plataformas/android/AndroidManifest.xml','herramientas/item_catalog.py','datos/item-labels-es.json','herramientas/consumables_live_smoke.py',
        'herramientas/tests_consumables_live_smoke.py','herramientas/inventory_live_smoke.py','herramientas/test_item_catalog.py','herramientas/export_android_assets.py','herramientas/verificar_consumibles_entrega.py']
    result=dict(version='0.14.0',status='verified-real-consumables' if verified else 'compiled-installed-awaiting-device-consumables-test' if installed else 'compiled-awaiting-device-test',
        recorded_utc=datetime.now(timezone.utc).isoformat(),apk_sha256=digest,apk_bytes=apk.stat().st_size,android_build=built,
        core_tests_passed=24,helper_guards=checks,elf_audit=elf,original_resources=actors,item_metadata=dict(format=catalog['format'],count=len(catalog['items']),sha256=hashlib.sha256(payload).hexdigest()),
        installed=installed,physical_consumables_verified=verified,device=device if verified else None,android_world=safe_live,captures=captures,
        source_sha256={p:sha(PROJECT/p) for p in sources},limitations=[
            'Consumables offered: gift boxes, HP/SP potions (normal, instant and continuous), and ability-up items. Server validates final conditions.',
            'Item effects are real server points; original particle/sound effects, timed-effect HUD and equipped 3D appearance remain pending.',
            'No use-to-item, teleport, quest-item or skill-book UI in this phase. No automatic retry or fabricated success without a received consumption.',
            'Physical fixture covers first apprentice chest, ordinary red/blue potions and small movement potion on level-one warrior, not every consumable.',
            'Other remaining work: combat, split stacks, bulk sale, warehouse, map objects/materials and custom mobile systems.'])
    (output/'hito-14.json').write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print('PASS consumibles 0.14.0: 24 contratos, 81 guardas Python, 116 ELF; '+('prueba real y persistencia verificadas.' if verified else 'prueba física pendiente.'))
if __name__=='__main__':main()
