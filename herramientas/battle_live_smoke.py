"""One real sword strike through Android UI, using owned ordinary QA players.

Chest rewards and equipment use normal UI only. No enemy spawning, stat edits,
GM accounts or personal characters. The established helper owns recovery and
normal protocol deletion of both temporary fixtures and their DB caches.
"""
import json,sys,time
import inventory_live_smoke as inv
world=inv.world;npc=inv.npc
BASE_WORLD_PHONE=world.PhoneWorld

def combat(raw):
    out=world.safe_target_state(raw)
    for key in ('combat_ready','combat_active','combat_approaching','combat_dead','combat_stunned','combat_death_pose'):
        if type(raw.get(key)) is not bool:raise world.SmokeError('BATTLE_FLAG_INVALID')
        out[key]=raw[key]
    for key in ('combat_starts','combat_cancels','combat_attack_draws','combat_attacks_queued','combat_attacks_sent',
                'combat_damage_packets','combat_target_damage_packets','combat_own_damage_packets','combat_enemy_deaths','combat_hp','combat_max_hp'):
        if type(raw.get(key)) is not int or not 0<=raw[key]<=2147483647:raise world.SmokeError('BATTLE_COUNTER_INVALID')
        out[key]=raw[key]
    if raw.get('combat_error')!='':raise world.SmokeError('BATTLE_RESOURCE_ERROR')
    return out

class BattlePhone(inv.InventoryPhone):
    def select_nearby_enemy(self,selected,timeout):
        # The actor picked before opening the chest may have wandered away.
        # Clear that selection, then use the normal nearest-enemy control.
        BASE_WORLD_PHONE.clear_target(self,selected,timeout)
        cleared=combat(self.state('world-state.json'))
        self.tap('touch_target')
        deadline=time.monotonic()+min(timeout,15)
        while time.monotonic()<deadline:
            current=combat(self.state('world-state.json'))
            self.target_session_unchanged(current,cleared)
            if (current['target_requests']>cleared['target_requests'] and
                    current['target_updates']>cleared['target_updates'] and
                    current['target_kind']=='enemy' and current['target_server_confirmed'] and
                    current['target_hp_known'] and current['target_hp_percent']>0 and current['combat_ready']):
                return current
            time.sleep(.1)
        raise world.SmokeError('BATTLE_NEARBY_ENEMY_NOT_CONFIRMED')


    def exercise_target(self,initial,fixture,timeout):
        if fixture['expected_kind']=='npc':return npc.NpcPhone.exercise_target(self,initial,fixture,timeout)
        selected=BASE_WORLD_PHONE.exercise_target(self,initial,fixture,timeout)
        ready=self.wait_inventory(lambda v:v['inventory_ready'] and not v['inventory_action_pending'],'BATTLE_INVENTORY_NOT_READY')
        self.tap('world_inventory')
        self.wait_inventory(lambda v:v['inventory_open'],'BATTLE_INVENTORY_NOT_OPEN')
        self.click_cell(self.item(ready,50187)['cell']);self.tap('inventory_action_0')
        self.wait_inventory(lambda v:v['item_confirmation']==4,'BATTLE_CHEST_CONFIRM_MISSING');self.tap('item_confirm')
        opened=self.wait_inventory(lambda v:not v['inventory_action_pending'] and any(r['vnum']==15 for r in v['inventory_items']),'BATTLE_CHEST_NOT_OPENED')
        for vnum in (15,11205):
            self.click_cell(self.item(opened,vnum)['cell']);self.tap('inventory_action_0')
            self.wait_inventory(lambda v:not v['inventory_action_pending'] and any(r['vnum']==vnum and r['cell']>=270 for r in v['inventory_items']),'BATTLE_EQUIP_NOT_RECEIVED')
        self.tap('inventory_close');deadline=time.monotonic()+10
        while time.monotonic()<deadline:
            raw=self.state('world-state.json');before=combat(raw)
            if before['combat_ready'] and not raw.get('inventory_open'):break
            time.sleep(.1)
        else:raise world.SmokeError('BATTLE_NOT_READY')
        before=self.select_nearby_enemy(selected,timeout)
        if before['combat_attacks_sent'] or before['combat_damage_packets'] or before['combat_starts']:raise world.SmokeError('BATTLE_NOT_FRESH')
        self.capture_npc('combate-antes')
        self.tap('touch_attack')
        started=time.monotonic();deadline=started+15;captured=False
        samples=[];last_sample=None
        while time.monotonic()<deadline:
            raw=self.state('world-state.json');current=combat(raw)
            self.failure_diagnostics={'combat':{k:v for k,v in current.items() if k.startswith('combat_') or k in ('state','target_selected','target_hp_percent','walking','movement_motion')}}
            # ADB observations are not GPU frame timings. Only record changing
            # counters and elapsed host time, never raw account or actor data.
            sample={key:raw[key] for key in ('combat_active','combat_approaching','combat_starts',
                    'combat_attack_draws','combat_attacks_queued','combat_attacks_sent','combat_target_damage_packets',
                    'animation_frame','weapon_frame','character_draws','touch_attack_clicks')
                    if type(raw.get(key)) in (bool,int)}
            if sample!=last_sample and len(samples)<100:
                samples.append(dict(elapsed_ms=round((time.monotonic()-started)*1000),**sample))
                last_sample=sample
            self.failure_diagnostics['attack_samples']=samples
            if current['state']!='world':raise world.SmokeError('BATTLE_WORLD_LOST')
            if current['combat_active'] and current['combat_attack_draws']>0 and raw.get('animation_frame',0)>0 and raw.get('weapon_frame')==raw.get('animation_frame') and not captured:
                self.capture_npc('combate-golpe');captured=True
            enemy_changed=current['combat_enemy_deaths']>0 or (current['target_hp_known'] and current['target_hp_percent']<before['target_hp_percent'])
            if current['combat_attacks_sent']==1 and current['combat_target_damage_packets']>=1 and enemy_changed and not current['combat_active']:break
            if current['combat_dead']:raise world.SmokeError('BATTLE_QA_PLAYER_DIED')
            time.sleep(.03)
        else:raise world.SmokeError('BATTLE_REAL_DAMAGE_NOT_OBSERVED')
        if not captured or current['combat_starts']!=1 or current['combat_attacks_queued']!=1:raise world.SmokeError('BATTLE_ANIMATION_OR_SINGLE_HIT_MISSING')
        self.capture_npc('combate-despues')
        result=world.safe_target_state(raw);result.update(animation_verified=selected['animation_verified'],actor_test=selected['actor_test'],target_test=selected['target_test'])
        result['combat_test']=dict(nearby_enemy_confirmed_after_equipping=True,single_press_single_attack=True,original_sword_animation_rendered=True,weapon_body_frames_synchronized=True,
            real_target_damage_received=True,hp_change_from_server=True,initial_target_hp=before['target_hp_percent'],final_target_hp=current['target_hp_percent'] if current['target_hp_known'] else None,
            selected_enemy_deaths=current['combat_enemy_deaths'],attacks_sent=current['combat_attacks_sent'],target_damage_packets=current['combat_target_damage_packets'],
            own_damage_packets=current['combat_own_damage_packets'],attack_draws=current['combat_attack_draws'],player_hp=current['combat_hp'],
            equipped_items=[15,11205],reentry_verified=False,attack_samples=samples)
        self.failure_diagnostics={};return result

    def clear_target(self,result,timeout):
        if 'combat_test' not in result:return super().clear_target(result,timeout)
        if self.state('world-state.json').get('target_selected'):
            self.tap_target('world_target_close');deadline=time.monotonic()+10
            while time.monotonic()<deadline:
                raw=self.state('world-state.json')
                if not raw.get('target_selected'):break
                time.sleep(.1)
            else:raise world.SmokeError('BATTLE_CLEAR_TARGET_FAILED')
        result['target_test']['deselection_verified']=True
        result['target_test']['clear_requests_sent']=self.state('world-state.json').get('target_clears',0)

    def enter_world(self,account,timeout):
        result=npc.NpcPhone.enter_world(self,account,timeout)
        if 'combat_test' not in result:return result
        cleared=self.state('world-state.json')
        if any(cleared.get(k)!=0 for k in ('combat_attacks_sent','combat_damage_packets','combat_starts','combat_target_damage_packets')) or cleared.get('combat_active') or cleared.get('combat_approaching'):
            raise world.SmokeError('BATTLE_SESSION_NOT_ERASED')
        roster=self.roster(account,timeout)
        if not roster.get('success'):raise world.SmokeError('BATTLE_REENTRY_ROSTER_FAILED')
        self.tap('select_start');deadline=time.monotonic()+timeout
        while time.monotonic()<deadline:
            raw=self.state('world-state.json')
            if raw.get('world_entered') and raw.get('combat_ready') and raw.get('inventory_ready'):
                if raw.get('weapon_vnum')!=15 or raw.get('armor_vnum')!=11205 or raw.get('combat_attacks_sent') or raw.get('combat_active') or raw.get('combat_approaching'):raise world.SmokeError('BATTLE_REENTRY_STATE_INVALID')
                result['combat_test']['reentry_verified']=True;break
            time.sleep(.1)
        else:raise world.SmokeError('BATTLE_REENTRY_TIMEOUT')
        self.capture_npc('combate-reentrada');self.leave_world()
        self.wait_game(lambda v:v.get('state')=='cancelled' and v.get('page')==2,'BATTLE_REENTRY_BACK_FAILED')
        (world.PROJECT/'build/telefono/world-state-enemy.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
        return result

if __name__=='__main__':
    world.PhoneWorld=BattlePhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
