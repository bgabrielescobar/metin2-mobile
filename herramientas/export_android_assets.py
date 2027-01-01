"""Export the original PCKs from the APK actually verified on the phone.

Extract this small archive alongside fuentes/contenido to rebuild the Android
preview on another PC without regenerating or changing the installed packs.
"""
from datetime import datetime,timezone
import hashlib
import json
from pathlib import Path
import sys
import zipfile
import subprocess
from build import PROJECT,GAME


TERRAIN_MILESTONES=('hito-06','hito-07','hito-08','hito-09','hito-10','hito-11','hito-12','hito-13','hito-14','hito-15','hito-16','hito-17')
MODEL_MILESTONES=('hito-07','hito-08','hito-09','hito-10','hito-11','hito-12','hito-13','hito-14','hito-15','hito-16','hito-17')
ACTOR_FIXTURES={'npc_vendor':('npc',477400,953100),'enemy_dog':('enemy',456200,954700)}


def require(value,message):
    if not value:raise RuntimeError(message)


def verify_actor_qa(report,digest,allow_npc_approach=False):
    """Require both real actor fixtures and their normal cleanup for this APK."""
    require(report.get('apk_sha256')==digest and report.get('error_code') is None and
        all(report.get(field) is True for field in ('success','android_used','actor_verification_requested',
            'temporary_accounts_characters_indexes_removed','android_qa_gate_removed')),
        'Falta la prueba de ambos actores y limpieza del mismo APK.')
    require(all(report.get(field) is False for field in ('credentials_persisted','server_restarted','android_gate_owned',
        'movement_verification_requested','terrain_streaming_verification_requested')),
        'La prueba de actores no conserva el alcance y cierre esperados.')
    accounts=report.get('qa_accounts',[]);cleanup=report.get('cleanup_results',[])
    require(isinstance(accounts,list) and len(accounts)==2 and isinstance(cleanup,list) and len(cleanup)==2 and
        all(value is True for value in cleanup),'Falta la limpieza de las dos cuentas de actores.')
    names=set()
    for account in accounts:
        require(isinstance(account,dict),'Cuenta de actores inválida.')
        name=account.get('fixture_name');fixture=ACTOR_FIXTURES.get(name)
        require(fixture is not None and name not in names and
            (account.get('fixture_x'),account.get('fixture_y'))==fixture[1:] and
            all(account.get(field) is True for field in ('removed','protocol_delete_confirmed','create_attempted',
                'fixture_update_attempted','fixture_applied','selection_attempted')),
            'Falta ubicación propia y borrado por protocolo de una cuenta de actores.')
        names.add(name)
    require(names==set(ACTOR_FIXTURES),'No se comprobaron las dos ubicaciones de actores.')
    audit=report.get('actor_fixture_audit',{})
    expected={name:dict(x=x,y=y,map_index=1,walkable=True,map_name='metin2_map_a1')
              for name,(_,x,y) in ACTOR_FIXTURES.items()}
    require(audit.get('create_does_not_load_player') is True and audit.get('qa_create_does_not_select') is True and
        audit.get('db_source_sha256')==hashlib.sha256((GAME/'server-src/src/db/ClientManagerPlayer.cpp').read_bytes()).hexdigest() and
        audit.get('probe_source_sha256')==hashlib.sha256((PROJECT/'compartido/tests/game_probe.cpp').read_bytes()).hexdigest() and
        audit.get('fixtures')==expected,'La inspección previa de creación y terreno no corresponde a estas ubicaciones/fuentes.')
    results=report.get('results',{})
    for name,(kind,x,y) in ACTOR_FIXTURES.items():
        world=results.get('android_actor_'+kind,{})
        test=world.get('actor_test',{})
        require(world.get('state')=='world' and all(world.get(field) is True for field in
            ('secure','main_character_ready','points_ready','world_entered','terrain_loaded','character_loaded',
             'animation_verified','back_cancels_session')),'Falta entrada, dibujo o regreso de actores: '+kind)
        require(world.get('map_name')=='metin2_map_a1' and world.get('model_race')==0 and
            world.get('actor_models_loaded')==5 and world.get('actor_animations') in (9,17) and world.get('actor_error')=='' and
            type(world.get('actors_announced')) is int and 1<=world['actors_announced']<=4096 and
            type(world.get('actors_visible')) is int and 1<=world['actors_visible']<=min(96,world['actors_announced']) and
            type(world.get('actor_gpu_bytes')) is int and 0<world['actor_gpu_bytes']<=64*1024*1024,
            'Catálogo, visibilidad o presupuesto de actores inválido: '+kind)
        require((test.get('fixture_name'),test.get('expected_kind'),test.get('fixture_x'),test.get('fixture_y'))==(name,kind,x,y) and
            all(test.get(field) is True for field in ('visible_verified','animation_verified','fixture_position_verified',
                'session_cleared_after_back')) and
            (allow_npc_approach and kind=='npc' or all(type(world.get('local_'+axis)) is int and abs(world['local_'+axis]-value)<=3 for axis,value in (('x',x),('y',y)))),
            'Falta MAIN inicial en la ubicación de actores o limpieza de sesión: '+kind)
        # These are presence fixtures placed before the first selection. They do
        # not send player MOVE or claim the separate movement/streaming test.
        require((allow_npc_approach and kind=='npc' or world.get('movement_packets_sent')==0 and world.get('stop_packets_sent')==0 and
            world.get('predicted_distance')==0) and world.get('walking') is False and world.get('movement_motion')=='idle',
            'La prueba de presencia envió movimiento del protagonista: '+kind)
        require(type(test.get('draws_observed')) is int and test['draws_observed']>=10 and
            type(test.get('animation_frame_changes')) is int and test['animation_frame_changes']>=8 and
            type(world.get('npcs_visible' if kind=='npc' else 'enemies_visible')) is int and
            world['npcs_visible' if kind=='npc' else 'enemies_visible']>=1,
            'Falta un actor real visible y animado: '+kind)
    require(results.get('android_world')==results.get('android_actor_npc'),'La escena principal no coincide con la prueba NPC.')


def verify_target_qa(report,digest,allow_npc_approach=False):
    """Require selected captures, real enemy HP, clear and Back for both kinds."""
    verify_actor_qa(report,digest,allow_npc_approach)
    require(report.get('target_verification_requested') is True,'Falta la prueba de selección de objetivos.')
    results=report['results']
    for kind in ('npc','enemy'):
        world=results.get('android_target_'+kind)
        require(isinstance(world,dict) and world==results.get('android_actor_'+kind),
            'La captura de objetivo no coincide con la escena de actores: '+kind)
        require(all(world.get(field) is True for field in ('target_selected','target_server_confirmed',
            'target_name_present','target_bar_visible')) and world.get('target_kind')==kind,
            'Falta selección, nombre o confirmación del servidor: '+kind)
        for field,minimum in (('target_hp_percent',0),('target_requests',1),('target_updates',1),
                              ('target_clears',0),('target_pick_successes',1)):
            limit=100 if field=='target_hp_percent' else 10000000
            require(type(world.get(field)) is int and minimum<=world[field]<=limit,'Contador de objetivo inválido: '+field)
        require(world['target_clears']<=world['target_requests'],'Hay más deselecciones que solicitudes enviadas.')
        enemy=kind=='enemy'
        require(world.get('target_hp_known') is enemy and world.get('target_hp_bar_visible') is enemy and
            (enemy or world['target_hp_percent']==0),'La vida mostrada no corresponde al tipo de objetivo: '+kind)
        test=world.get('target_test',{})
        require(isinstance(test,dict),'Prueba de objetivo inválida: '+kind)
        require(test.get('expected_kind')==kind and all(test.get(field) is True for field in
            ('selection_by_touch_verified','server_response_verified','name_visible_verified',
             'deselection_verified','session_cleared_after_back')) and test.get('player_movement_sent') is False,
            'Falta tocar, confirmar, quitar o limpiar el objetivo: '+kind)
        require(test.get('hp_from_server_verified') is enemy and test.get('npc_hp_hidden_verified') is (not enemy) and
            type(test.get('hp_percent')) is int and test['hp_percent']==world['target_hp_percent'],
            'La vida del objetivo no está respaldada por la prueba del servidor: '+kind)
        for field,total in (('target_requests_sent','target_requests'),('target_updates_received','target_updates'),
                            ('successful_picks','target_pick_successes')):
            require(type(test.get(field)) is int and 1<=test[field]<=world[total],
                'Falta un incremento real de selección: '+field)
        require(type(test.get('clear_requests_sent')) is int and 1<=test['clear_requests_sent']<=10000000,
            'La deselección no envió CG_TARGET cero: '+kind)


def verify_npc_qa(report,digest):
    """Require the approach and fresh server position before relaxing presence checks."""
    world=report.get('results',{}).get('android_target_npc',{});test=world.get('npc_test',{})
    require(all(test.get(k) is True for k in ('approach_verified','walk_animation_observed','click_sent',
        'catalog_from_server_verified','item_details_verified','modal_did_not_move_player','close_sent','server_end_verified',
        'server_position_verified','keyboard_navigation_verified')) and test.get('purchases_requested') is False,'Falta una interacción real con el NPC.')
    require(test.get('confirmation_source')=='fresh_loading_main' and test.get('tolerance_units')==3 and
        (test.get('start_x'),test.get('start_y'))==ACTOR_FIXTURES['npc_vendor'][1:] and
        all(type(test.get(k)) is int for k in ('expected_x','expected_y','observed_x','observed_y')) and
        sum((test['expected_'+a]-test['start_'+a])**2 for a in ('x','y'))>=100**2 and
        all(abs(test['expected_'+a]-test['observed_'+a])<=3 and abs(world.get('local_'+a,0)-test['expected_'+a])<=3 for a in ('x','y')),
        'Falta la posición final del NPC confirmada por MAIN fresco.')
    position=test.get('position_read',{})
    require(all(position.get(k) is True for k in ('success','secure','auth_secure','position_read','main_character_ready','points_ready')) and
        position.get('state')=='loading' and position.get('world_entered') is False and
        all(position.get('observed_'+a)==test['observed_'+a] for a in ('x','y')),'La confirmación MAIN no corresponde al recorrido.')
    require(type(world.get('movement_packets_sent')) is int and world['movement_packets_sent']>=2 and
        type(world.get('stop_packets_sent')) is int and world['stop_packets_sent']>=1 and
        world.get('npc_clicks_sent')==world.get('shop_opens')==world.get('shop_ends')==world.get('shop_closes_sent')==1 and
        all(world.get(k) is False for k in ('npc_approaching','npc_modal','npc_waiting','shop_open','shop_closing')),
        'La tienda no abrió/cerró o el acercamiento sigue pendiente.')
    require(type(test.get('shop_tabs')) is int and 1<=test['shop_tabs']<=3 and
        type(test.get('shop_items')) is int and 1<=test['shop_items']<=120 and
        type(test.get('shop_icons')) is int and 1<=test['shop_icons']<=120 and test.get('shop_atlas_bytes')==2097152 and
        type(test.get('shop_selected_vnum')) is int and 1<=test['shop_selected_vnum']<=0xffffffff and
        type(test.get('shop_selected_price')) is int and 0<=test['shop_selected_price']<=0xffffffff and
        type(test.get('shop_selected_count')) is int and 1<=test['shop_selected_count']<=255,'Catálogo o artículo seleccionado inválido.')
    # Presence was checked before the talk button. Only this independently
    # confirmed NPC route may change the final position/counters; enemies cannot.
    verify_target_qa(report,digest,allow_npc_approach=True)

def verify_inventory_qa(report,digest):
    verify_target_qa(report,digest,allow_npc_approach=True)
    world=report['results']['android_target_npc'];test=world.get('inventory_test',{})
    flags=('purchase_confirmation_verified','purchase_received','equip_received','unequip_received','move_received',
        'original_details_preserved','sale_quote_verified','sale_confirmation_verified','sale_received','expansion_received',
        'sort_received','roundtrip_content_preserved','server_inventory_persistence_verified')
    require(all(test.get(k) is True for k in flags),'Falta un paso de inventario/comercio o su persistencia.')
    require(test.get('initial_yang')==10000 and test.get('buy_price')==500 and test.get('bought_vnum')==14000 and
        type(test.get('sale_payout')) is int and 0<=test['sale_payout']<2000000000 and
        test.get('final_yang')==4500+test['sale_payout']==world.get('inventory_yang') and
        test.get('final_capacity')==110==world.get('inventory_capacity') and test.get('final_rank')==1==world.get('inventory_rank'),
        'Los precios, el Yang y las casillas no corresponden al ciclo real.')
    counts=test.get('sent_by_kind')
    require(isinstance(counts,list) and len(counts)==8 and all(type(n) is int and 0<=n<=10000000 for n in counts) and
        counts[1]>=1 and counts[2:]==[3,1,1,1,1,1] and test.get('completed')==sum(counts) and
        test.get('rejected')==test.get('timeouts')==0,'Faltan operaciones realmente escritas y confirmadas.')
    def contents(rows):
        require(isinstance(rows,list) and len(rows)<=1500,'Lista de objetos inválida.');result={};seen=set()
        for r in rows:
            require(isinstance(r,dict) and set(r)=={'window','cell','vnum','count','sockets','attributes'},'Campos de objeto inválidos.')
            pos=(r['window'],r['cell']);require(pos not in seen,'Posición de objeto repetida.');seen.add(pos)
            require(type(r['window']) is int and type(r['cell']) is int and
                (r['window']==1 and 0<=r['cell']<348 or r['window']==5 and 0<=r['cell']<1152) and
                type(r['vnum']) is int and 1<=r['vnum']<=0xffffffff and type(r['count']) is int and 1<=r['count']<=255 and
                isinstance(r['sockets'],list) and len(r['sockets'])==6 and all(type(v) is int and -0x80000000<=v<=0x7fffffff for v in r['sockets']) and
                isinstance(r['attributes'],list) and len(r['attributes'])==7 and all(isinstance(a,list) and len(a)==2 and
                type(a[0]) is int and 0<=a[0]<=255 and type(a[1]) is int and -32768<=a[1]<=32767 for a in r['attributes']),
                'Pila, posición, piedras o atributos incompletos.')
            key=(r['vnum'],tuple(r['sockets']),tuple(tuple(a) for a in r['attributes']));result[key]=result.get(key,0)+r['count']
        return result
    require(contents(test.get('initial_items'))==contents(test.get('final_items')),'Se perdieron o duplicaron objetos durante el recorrido.')
    persistence=test.get('persistence',{})
    require(test.get('confirmation_source')=='fresh_world_main_and_item_set' and all(persistence.get(k) is True for k in
        ('success','secure','auth_secure','main_character_ready','points_ready','world_entered','inventory_ready')) and
        persistence.get('inventory_yang')==test['final_yang'] and persistence.get('inventory_capacity')==110 and persistence.get('inventory_rank')==1 and
        persistence.get('inventory_items')==test['final_items'],'Falta recibir de nuevo el inventario después de desconectar.')
    require(world.get('inventory_open') is False and world.get('inventory_action_pending') is False and world.get('shop_open') is False and
        world.get('shop_opens')==world.get('shop_ends')==world.get('shop_closes_sent')==3,'No se cerraron las tres sesiones de tienda.')
    accounts=report.get('qa_accounts',[])
    require(all(a.get('inventory_gold_fixture') is (a.get('fixture_name')=='npc_vendor') for a in accounts),'Fondos QA fuera del personaje temporal permitido.')

def expected_packs(milestone):
    names={'ETC.pck','icon.pck','root.pck'}
    if milestone!='hito-02':names.update({'uiscript.pck','locale.pck'})
    if milestone in TERRAIN_MILESTONES:names.update({'OutdoorA1.pck','OutdoorB1.pck','OutdoorC1.pck'})
    if milestone in MODEL_MILESTONES:names.update({'PC.pck','pc2.pck'})
    if milestone in ('hito-10','hito-11','hito-12','hito-13','hito-14','hito-15','hito-16','hito-17'):names.update({'NPC.pck','Monster.pck'})
    return names


def raw_samples(milestone):
    if milestone=='hito-02':return []
    samples=[('root.pck','game.py','client/assets/root/game.py'),
        ('root.pck','uiscriptlocale.py','client/assets/root/uiscriptlocale.py'),
        ('uiscript.pck','uiscript/loginwindow.py','client/assets/uiscript/uiscript/loginwindow.py'),
        ('locale.pck','locale/es/locale_interface.txt','client/assets/locale/locale/es/locale_interface.txt')]
    if milestone in ('hito-04','hito-05',*TERRAIN_MILESTONES):
        samples.append(('root.pck','serverinfo.py','client/assets/root/serverinfo.py'))
    if milestone in ('hito-05',*TERRAIN_MILESTONES):
        samples.append(('uiscript.pck','uiscript/selectcharacterwindow.py','client/assets/uiscript/uiscript/selectcharacterwindow.py'))
    if milestone in TERRAIN_MILESTONES:
        samples.append(('root.pck','atlasinfo.txt','client/assets/root/atlasinfo.txt'))
    for tail in ('intro/login/login.jpg','intrologin.dds','intro/login/login.dds','public.dds'):
        samples.append(('ETC.pck','d:/ymir work/ui/'+tail,'client/assets/ETC/ymir work/ui/'+tail))
    return samples


def main():
    sys.stdout.reconfigure(encoding='utf-8')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    verification=json.loads((PROJECT/'build/resultado-android-dispositivo.json').read_text(encoding='utf-8'))
    digest=hashlib.sha256(apk.read_bytes()).hexdigest()
    if not verification.get('success') or digest!=verification.get('apk_sha256'):
        raise RuntimeError('Verifica este APK en el teléfono antes de exportar sus recursos.')
    built=json.loads((PROJECT/'build/resultado-android.json').read_text(encoding='utf-8'))
    if built.get('apk',{}).get('kind') in ('original-network-actors','original-target-selection','original-npc-interaction','original-inventory-commerce','original-consumables','original-equipped-weapons','original-equipped-armors','original-shared-skeletons'):
        require(built.get('success') is True and built.get('target')=='android' and built['apk'].get('sha256')==digest,
            'La compilación de actores no corresponde al APK verificado.')
        world=json.loads((PROJECT/'build/resultado-world-live-android.json').read_text(encoding='utf-8'))
        if built['apk']['kind']=='original-shared-skeletons':
            from verificar_animaciones_entrega import verify_skin_qa
            verify_skin_qa(world,digest,built['apk']['armors']['manifest_sha256']);milestone='hito-17'
        elif built['apk']['kind']=='original-equipped-armors':
            from verificar_armaduras_entrega import verify_armor_qa
            verify_armor_qa(world,digest,built['apk']['armors']['manifest_sha256']);milestone='hito-16'
        elif built['apk']['kind']=='original-equipped-weapons':
            from verificar_armas_entrega import verify_weapon_qa
            verify_weapon_qa(world,digest,built['apk']['weapons']['manifest_sha256']);milestone='hito-15'
        elif built['apk']['kind']=='original-consumables':
            from verificar_consumibles_entrega import verify_consumables_qa
            verify_consumables_qa(world,digest);milestone='hito-14'
        elif built['apk']['kind']=='original-inventory-commerce':
            verify_inventory_qa(world,digest);milestone='hito-13'
        elif built['apk']['kind']=='original-npc-interaction':
            verify_npc_qa(world,digest);milestone='hito-12'
        elif built['apk']['kind']=='original-target-selection':
            verify_target_qa(world,digest);milestone='hito-11'
        else:
            verify_actor_qa(world,digest);milestone='hito-10'
    elif built.get('apk',{}).get('kind') in ('original-touch-movement','original-streamed-terrain'):
        world=json.loads((PROJECT/'build/resultado-world-live-android.json').read_text(encoding='utf-8'))
        character=world.get('results',{}).get('android_world',{})
        movement=character.get('movement_test',{})
        if (not world.get('success') or world.get('apk_sha256')!=digest
                or not world.get('temporary_accounts_characters_indexes_removed') or not world.get('android_qa_gate_removed')
                or not character.get('character_loaded') or not character.get('animation_verified')
                or not all(movement.get(field) is True for field in ('prediction_verified','transport_verified',
                    'walk_animation_observed','idle_after_arrival','server_position_verified'))
                or movement.get('confirmation_source')!='fresh_loading_main'):
            raise RuntimeError('Falta la prueba del movimiento, MAIN fresco y limpieza del mismo APK.')
        if built['apk']['kind']=='original-streamed-terrain':
            streaming=character.get('streaming_test',{})
            if not all(streaming.get(field) is True for field in ('boundary_crossed','same_session','cpu_gpu_window_verified','gpu_cache_reused')):
                raise RuntimeError('Falta la prueba de cruce de celda y caché GPU del mismo APK.')
            milestone='hito-09'
        else:milestone='hito-08'
    elif built.get('apk',{}).get('kind')=='original-animated-characters':
        world=json.loads((PROJECT/'build/resultado-world-live-android.json').read_text(encoding='utf-8'))
        character=world.get('results',{}).get('android_world',{})
        if (not world.get('success') or world.get('apk_sha256')!=digest
                or not world.get('temporary_accounts_characters_indexes_removed') or not world.get('android_qa_gate_removed')
                or not character.get('character_loaded') or not character.get('animation_verified')):
            raise RuntimeError('Falta la prueba del personaje animado y limpieza del mismo APK.')
        milestone='hito-07'
    elif verification.get('original_terrain_packs_verified'):
        world=json.loads((PROJECT/'build/resultado-world-live-android.json').read_text(encoding='utf-8'))
        if (not world.get('success') or world.get('apk_sha256')!=digest
                or not world.get('temporary_accounts_characters_indexes_removed')
                or not world.get('android_qa_gate_removed')):
            raise RuntimeError('Falta la prueba de entrada al mundo y limpieza del mismo APK.')
        milestone='hito-06'
    elif verification.get('character_select_layout_verified'):
        game=json.loads((PROJECT/'build/resultado-game-live-android.json').read_text(encoding='utf-8'))
        if (not game.get('success') or game.get('apk_sha256')!=digest
                or not game.get('temporary_accounts_and_empty_indexes_removed')
                or not game.get('android_qa_gate_removed')):
            raise RuntimeError('Falta la prueba del canal de juego y limpieza del mismo APK.')
        milestone='hito-05'
    elif verification.get('native_ime_verified'):
        auth=json.loads((PROJECT/'build/resultado-auth-live-android.json').read_text(encoding='utf-8'))
        if (not auth.get('success') or auth.get('apk_sha256')!=digest
                or not auth.get('temporary_accounts_removed') or not auth.get('android_qa_gate_removed')):
            raise RuntimeError('Falta la prueba de autenticación y limpieza del mismo APK.')
        milestone='hito-04'
    else:
        milestone='hito-03' if verification.get('python_runtime_verified') else 'hito-02'
    destination=PROJECT/'entregas'/milestone;destination.mkdir(parents=True,exist_ok=True)
    archive_path=destination/('metin2-recursos-android-'+digest[:12]+'.zip')
    temporary=archive_path.with_suffix('.zip.tmp')
    with zipfile.ZipFile(apk) as source:
        manifest=json.loads(source.read('assets/portable-assets.json'))
        pack_names=expected_packs(milestone)
        if manifest.get('format')!=1 or len(manifest['packs'])!=len(pack_names) or {item['name'] for item in manifest['packs']}!=pack_names:
            raise RuntimeError('La selección de recursos del APK no es la esperada.')
        with zipfile.ZipFile(temporary,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=1) as output:
            checks=[]
            captured={}
            for item in manifest['packs']:
                payload=source.read('assets/packs/'+item['name'])
                if len(payload)!=item['bytes'] or hashlib.sha256(payload).hexdigest()!=item['sha256']:
                    raise RuntimeError('Recurso del APK modificado: '+item['name'])
                relative='client/pack/'+item['name']
                output.writestr(relative,payload)
                captured[item['name']]=payload
                checks.append(item['sha256']+'  '+relative)
            if milestone!='hito-02':
                fixture=PROJECT/'build/export-fixtures';fixture.mkdir(parents=True,exist_ok=True)
                for name,payload in captured.items():(fixture/name).write_bytes(payload)
                probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
                samples=raw_samples(milestone)
                for pack,entry,relative in samples:
                    result=subprocess.run([str(probe),str(fixture/pack),entry],capture_output=True,text=True,timeout=30)
                    if result.returncode:raise RuntimeError('No se verificó la muestra '+entry)
                    sample_expected=json.loads(result.stdout);payload=(GAME/relative).read_bytes();sha=hashlib.sha256(payload).hexdigest()
                    if sha!=sample_expected['resource_sha256']:raise RuntimeError('La muestra actual difiere del APK: '+relative)
                    output.writestr(relative,payload);checks.append(sha+'  '+relative)
            require(len(checks)==len(pack_names)+len(raw_samples(milestone)),'Cantidad de recursos exportados inválida.')
            if milestone in ('hito-10','hito-11','hito-12','hito-13','hito-14','hito-15','hito-16','hito-17'):require(len(pack_names)==12 and len(checks)==23,'La entrega de actores debe contener doce PCK y once muestras.')
            output.writestr('SHA256SUMS-android.txt','\n'.join(checks)+'\n')
    with zipfile.ZipFile(temporary) as check:
        if check.testzip():raise RuntimeError('El ZIP de recursos no pasó la comprobación CRC.')
    temporary.replace(archive_path)
    result=dict(created_utc=datetime.now(timezone.utc).isoformat(),apk_sha256=digest,
        archive=archive_path.name,sha256=hashlib.sha256(archive_path.read_bytes()).hexdigest(),packs=manifest['packs'],
        files=len(checks),original_packs=len(manifest['packs']),raw_samples=len(raw_samples(milestone)))
    (destination/'recursos-android.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
    print('OK '+str(archive_path.relative_to(PROJECT)))


if __name__=='__main__':
    try:main()
    except (OSError,ValueError,RuntimeError,zipfile.BadZipFile) as error:
        print('ERROR: '+str(error),file=sys.stderr);raise SystemExit(1)
