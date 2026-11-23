"""Real NPC approach/catalog test, using two owned disposable world fixtures.

No buy/sell packets, existing characters, GM commands or persistent NPC changes.
The existing world helper owns accounts, crash recovery and protocol deletion.
"""
import json,math,re,subprocess,sys,time
import world_live_smoke as world

FLAGS=('npc_approaching','npc_modal','npc_dialogue_visible','npc_dialogue_unsupported','npc_waiting','shop_open','shop_closing')
COUNTS=('npc_clicks_queued','npc_clicks_sent','npc_answers_sent','npc_script_packets','npc_dialogue_choices',
    'npc_dialogue_text_bytes','shop_tabs','shop_items','shop_packets','shop_opens','shop_ends','shop_closes_sent',
    'shop_item_selections','shop_selected_vnum','shop_selected_price','shop_selected_count','shop_icons',
    'shop_missing_icons','shop_atlas_bytes','item_labels_count')
def safe_npc_state(value):
    result=world.safe_target_state(value)
    for key in FLAGS:
        if type(value.get(key)) is not bool:raise world.SmokeError('ANDROID_NPC_FLAG_INVALID')
        result[key]=value[key]
    for key in COUNTS:
        if type(value.get(key)) is not int or not 0<=value[key]<=0xffffffff:raise world.SmokeError('ANDROID_NPC_COUNTER_INVALID')
        result[key]=value[key]
    digest=value.get('item_labels_sha256')
    if not isinstance(digest,str) or not re.fullmatch('[a-f0-9]{64}',digest):raise world.SmokeError('ANDROID_ITEM_LABELS_INVALID')
    result['item_labels_sha256']=digest
    if result['shop_tabs']>3 or result['shop_items']>120 or result['shop_icons']>120 or result['shop_atlas_bytes'] not in (0,2097152):raise world.SmokeError('ANDROID_SHOP_LIMIT_INVALID')
    return result

class NpcPhone(world.PhoneWorld):
    def command(self,arguments,payload=None,allow_failure=False,timeout=20):
        # Samsung may have multiple displays; inject into the tested physical one.
        if len(arguments)==5 and list(arguments[:3])==['shell','input','tap']:
            arguments=['shell','input','touchscreen','-d','0','tap',*arguments[3:]]
        return super().command(arguments,payload,allow_failure,timeout)

    def capture_npc(self,name):
        self.require_visible()
        data=subprocess.run([str(self.adb),'-s',self.serial,'exec-out','screencap','-p'],capture_output=True,timeout=20,check=True).stdout
        if not data.startswith(b'\x89PNG\r\n\x1a\n'):raise world.SmokeError('ANDROID_NPC_CAPTURE_INVALID')
        (world.PROJECT/'build/telefono'/('npc-'+name+'.png')).write_bytes(data)

    @staticmethod
    def stationary(value,before):
        if value['state']!='world' or not value['world_entered']:raise world.SmokeError('ANDROID_NPC_SESSION_LOST')
        if value['walking'] or value['movement_motion']!='idle':raise world.SmokeError('ANDROID_NPC_MODAL_MOVED_PLAYER')
        if any(value[k]!=before[k] for k in ('movement_packets_sent','stop_packets_sent','predicted_distance')) or any(abs(value['local_'+a]-before['local_'+a])>3 for a in ('x','y')):
            raise world.SmokeError('ANDROID_NPC_MODAL_CHANGED_POSITION')

    def exercise_target(self,initial,fixture,timeout):
        selected=super().exercise_target(initial,fixture,timeout)
        if fixture['expected_kind']!='npc':return selected
        self.use_walk_mode()
        self.capture_npc('seleccion');geometry=self.state()
        self.tap('world_npc_talk');deadline=time.monotonic()+min(timeout,25);walk_seen=False;attempts=1;last_touch=time.monotonic()
        while time.monotonic()<deadline:
            value=safe_npc_state(self.state('world-state.json'))
            self.failure_diagnostics={'npc':{k:value[k] for k in FLAGS+COUNTS+('target_selected','target_kind','walking','movement_packets_sent','stop_packets_sent')},
                'touch':{k:geometry.get(k) for k in ('surface','origin','scale','world_npc_talk','world_target_close','taps')}}
            if value['state']!='world':raise world.SmokeError('ANDROID_NPC_SESSION_LOST')
            if value['walking'] and value['movement_motion']=='walk':walk_seen=True
            if value['shop_open'] and value['shop_items']>0 and value['shop_icons']>0 and not value['walking']:break
            if value['npc_dialogue_visible']:raise world.SmokeError('ANDROID_NPC_EXPECTED_CATALOG_GOT_DIALOGUE')
            if (attempts<3 and time.monotonic()-last_touch>2 and value['target_selected'] and value['target_kind']=='npc' and
                    not value['npc_approaching'] and not value['npc_modal'] and not value['npc_clicks_queued'] and
                    value['movement_packets_sent']==selected['movement_packets_sent']):
                self.tap('world_npc_talk');attempts+=1;last_touch=time.monotonic()
            time.sleep(.15)
        else:raise world.SmokeError('ANDROID_NPC_CATALOG_TIMEOUT')
        if value['npc_clicks_sent']!=1 or value['shop_opens']!=1 or value['shop_atlas_bytes']!=2097152:raise world.SmokeError('ANDROID_NPC_SERVER_REPLY_NOT_VERIFIED')
        if value['movement_packets_sent']<2 or value['stop_packets_sent']<1 or not walk_seen:raise world.SmokeError('ANDROID_NPC_APPROACH_NOT_VERIFIED')
        arrived=value;self.capture_npc('catalogo');self.tap('world_shop_first_item');deadline=time.monotonic()+5
        while time.monotonic()<deadline:
            value=safe_npc_state(self.state('world-state.json'));self.stationary(value,arrived)
            if value['shop_item_selections']==1 and value['shop_selected_vnum']>0 and value['shop_selected_count']>0:break
            time.sleep(.1)
        else:raise world.SmokeError('ANDROID_SHOP_ITEM_SELECTION_TIMEOUT')
        self.capture_npc('articulo')
        detail={k:value[k] for k in ('shop_tabs','shop_items','shop_icons','shop_missing_icons','shop_atlas_bytes',
            'shop_selected_vnum','shop_selected_price','shop_selected_count','item_labels_count','item_labels_sha256')}
        self.command(['shell','input','keyevent','22']);deadline=time.monotonic()+5
        while time.monotonic()<deadline:
            value=safe_npc_state(self.state('world-state.json'));self.stationary(value,arrived)
            if value['shop_item_selections']>=2 and value['shop_selected_vnum']!=detail['shop_selected_vnum']:break
            time.sleep(.1)
        else:raise world.SmokeError('ANDROID_SHOP_KEYBOARD_NEXT_FAILED')
        self.command(['shell','input','keyevent','21']);deadline=time.monotonic()+5
        while time.monotonic()<deadline:
            value=safe_npc_state(self.state('world-state.json'));self.stationary(value,arrived)
            if value['shop_item_selections']>=3 and value['shop_selected_vnum']==detail['shop_selected_vnum']:break
            time.sleep(.1)
        else:raise world.SmokeError('ANDROID_SHOP_KEYBOARD_PREVIOUS_FAILED')
        # Close through the normal original-art X, then wait for the real END.
        self.tap('world_npc_close');deadline=time.monotonic()+8
        while time.monotonic()<deadline:
            value=safe_npc_state(self.state('world-state.json'));self.stationary(value,arrived)
            if not value['shop_open'] and not value['shop_closing'] and value['shop_closes_sent']==1 and value['shop_ends']==1:break
            time.sleep(.1)
        else:raise world.SmokeError('ANDROID_SHOP_END_NOT_CONFIRMED')
        self.capture_npc('cerrada');self.failure_diagnostics={}
        value.update(animation_verified=selected['animation_verified'],actor_test=selected['actor_test'],target_test=selected['target_test'])
        value['npc_test']=dict(approach_verified=True,walk_animation_observed=walk_seen,click_sent=True,catalog_from_server_verified=True,
            item_details_verified=True,modal_did_not_move_player=True,close_sent=True,server_end_verified=True,
            purchases_requested=False,keyboard_navigation_verified=True,talk_touch_attempts=attempts,start_x=selected['local_x'],start_y=selected['local_y'],
            expected_x=value['local_x'],expected_y=value['local_y'],server_position_verified=False,**detail)
        return value

    def clear_target(self,selected,timeout):
        if 'npc_test' not in selected:return super().clear_target(selected,timeout)
        self.tap_target('world_target_close');deadline=time.monotonic()+min(timeout,10)
        while time.monotonic()<deadline:
            value=safe_npc_state(self.state('world-state.json'));self.stationary(value,selected)
            if not value['target_selected'] and value['target_clears']>selected['target_clears']:
                selected['target_test'].update(deselection_verified=True,clear_requests_sent=value['target_clears']-selected['target_clears'])
                return
            time.sleep(.1)
        raise world.SmokeError('ANDROID_NPC_TARGET_CLOSE_FAILED')

    def enter_world(self,account,timeout):
        result=super().enter_world(account,timeout)
        if 'npc_test' in result:
            parser=world.argparse.ArgumentParser();parser.add_argument('--host');parser.add_argument('--auth-port',type=int,default=11000)
            parser.add_argument('--game-port',type=int,default=11011);parser.add_argument('--probe',type=world.Path,default=world.PROJECT/'build/windows/compartido/Release/m2_game_probe.exe')
            args,_=parser.parse_known_args();host=args.host or json.loads((world.GAME/'network.json').read_text(encoding='utf-8'))['host']
            n=result['npc_test'];n.update(world.confirm_movement_position(args.probe,host,args.auth_port,args.game_port,account,timeout,
                (n['start_x'],n['start_y']),(n['expected_x'],n['expected_y'])))
            (world.PROJECT/'build/telefono/world-state-npc.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
        return result

if __name__=='__main__':
    world.PhoneWorld=NpcPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
