"""Control the normal tower through the visible Android controls only."""
import time
import world_live_smoke as world

def play(phone,room,report,folder):
    rec=report['rooms'][room]=dict(targets=[],keys=[],drops=[],searches=0)
    deadline=time.monotonic()+{4:910,5:1210,7:3000,8:3000}.get(room,1800)
    last=0
    previous=None
    while time.monotonic()<deadline:
        time.sleep(.18)
        p=phone.state()
        s=phone.state('world-state.json')
        if s.get('combat_dead'):
            phone.revive()
            continue
        if not s.get('world_entered') or not s.get('terrain_loaded'):continue
        if room==9 and s.get('map_name')=='metin2_map_milgyo' and 1093 in rec['targets']:
            rec['returned']=True
            phone.capture('tower-return')
            return
        if s.get('map_name')!='metin2_map_deviltower1':continue
        current=p.get('tower_room')
        if room<9 and current==room+1:
            rec['arrival']=[s['local_x'],s['local_y']]
            phone.capture('tower-floor-'+str(current))
            return
        if current!=room:continue
        if s.get('npc_dialogue_visible'):
            if not s.get('npc_dialogue_choices'):
                phone.command(['shell','input','keyevent','KEYCODE_ENTER'])
            continue
        if s.get('walking'):continue
        if not p.get('field_open'):
            if s.get('combat_active'):continue
            if s.get('combat_hp',0)<.7*s.get('combat_max_hp',0) and p.get('quick_hp_ready'):
                phone.tap('quick_hp')
            if s.get('target_server_confirmed') and s.get('target_kind')=='enemy' and s.get('target_hp_known'):
                race=s.get('target_actor_race')
                if race and race not in rec['targets']:
                    rec['targets'].append(race)
                    print('Target',room,race,flush=True)
                hp=s.get('target_hp_percent')
                last=last+1 if previous==(race,hp) else 0
                previous=(race,hp)
                if last<8:
                    try:
                        phone.tap('touch_attack')
                    except world.SmokeError as exc:
                        if not phone.state('world-state.json').get('combat_dead'):raise
                        phone.revive()
                    continue
                last=0
                if p.get('world_target_close'):phone.tap('world_target_close')
            phone.press(80)
            continue
        if p.get('field_tab')!=4:
            phone.press(130)
            continue
        race=p.get('tower_race')
        if p.get('field_140') and p.get('tower_drop') in (50084,30300,30302,30304):
            rec['drops'].append(p['tower_drop'])
            phone.press(140)
        elif room in (5,8) and p.get('field_133'):
            focus=p['tower_focus']
            phone.press(133)
            check=phone.state()
            if check.get('field_133') and check.get('tower_focus')==focus:
                phone.press(133)
                if not phone.state().get('field_open') and focus not in rec['keys']:
                    rec['keys'].append(focus)
        elif room==7 and p.get('field_136'):
            phone.press(136)
            if phone.state().get('field_136'):phone.press(136)
        elif room==6 and race in (20074,20075,20076) and p.get('field_132'):
            rec['smith']=race
            phone.capture('tower-smith')
            phone.ascend_smith(rec)
            return
        elif p.get('field_134') and p.get('tower_distance',0)<1450:
            phone.press(134)
        elif p.get('field_131') and (p.get('field_134') or race not in (20073,20366)):
            phone.press(131)
        elif p.get('field_137'):
            rec['searches']+=1
            phone.press(137)
        else:phone.press(130)
    raise world.SmokeError('TIMEOUT_FLOOR_'+str(room))
