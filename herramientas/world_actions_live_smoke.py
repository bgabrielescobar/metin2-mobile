"""Real pickup and death/restart on disposable, ordinary QA players only.

Uses original-art UI, natural enemy drops and /restart_here. No GM commands,
spawn changes, item grants or stat edits. Existing world ownership/recovery
and protocol deletion remove both fixtures and their server caches.
"""
import json,sys,time,subprocess
import combo_live_smoke as combo
world=combo.world;inv=combo.inv;battle=combo.battle

FLAGS=('pickup_pending','loot_open','loot_approaching','death_modal','revival_pending','combat_dead','combat_stunned')
COUNTS=('ground_items','ground_added','ground_removed','ground_ownership_updates','ground_dropped','ground_models_loaded','ground_visible','ground_draws',
        'ground_culled','ground_budget_culls','ground_load_failures','ground_gpu_bytes','ground_catalog_models','ground_catalog_items','actor_attack_approaches','actors_replaced','actors_synced',
        'pickup_queued','pickup_sent','pickup_rewards_observed','pickup_timeouts','pickup_invalidated','revival_queued','revival_sent','revival_close_commands','revival_confirmed','revival_timeouts','own_death_packets','death_phases')

def actions(raw):
    out={}
    for k in FLAGS:
        if type(raw.get(k)) is not bool:raise world.SmokeError('WORLD_ACTION_FLAG_INVALID')
        out[k]=raw[k]
    for k in COUNTS:
        if type(raw.get(k)) is not int or not 0<=raw[k]<=0xffffffff:raise world.SmokeError('WORLD_ACTION_COUNTER_INVALID')
        out[k]=raw[k]
    if out['ground_items']>2048:raise world.SmokeError('WORLD_ACTION_GROUND_BOUND_INVALID')
    return out

COMBAT_DIAGNOSTICS=('target_selected','target_server_confirmed','target_kind','target_hp_known','target_hp_percent',
                    'combat_active','combat_approaching','combat_starts','combat_cancels','combat_attacks_queued','combat_attacks_sent',
                    'combat_target_damage_packets','combat_own_damage_packets','combat_enemy_deaths','walking',
                    'movement_packets_sent','stop_packets_sent','local_x','local_y','requested_x','requested_y','predicted_distance')

def combat_observation(raw):
    current=battle.combat(raw)
    out={key:current[key] for key in COMBAT_DIAGNOSTICS}
    step=raw.get('combat_combo_step');buffered=raw.get('combat_combo_buffered')
    if type(step) is not int or not 0<=step<=4 or type(buffered) is not bool:raise world.SmokeError('WORLD_ACTION_COMBO_DIAGNOSTIC_INVALID')
    out.update(combat_combo_step=step,combat_combo_buffered=buffered)
    return out

def total_items(raw):
    return sum(r['count'] for r in inv.safe_inventory(raw)['inventory_items'] if r['window']==1)

def receipt(before,after):
    return (after.get('pickup_rewards_observed',0)>before.get('pickup_rewards_observed',0) and
            after.get('ground_removed',0)>before.get('ground_removed',0) and
            after.get('pickup_sent',0)>before.get('pickup_sent',0) and not after.get('pickup_pending') and
            (after.get('inventory_yang',0)>before.get('inventory_yang',0) or total_items(after)>total_items(before)))

class WorldActionsPhone(combo.ComboPhone):
    @staticmethod
    def encounter_complete(raw,v,mask):
        # A dropped item can be collected even when the final swing has no
        # living target. Never count that encounter as a complete combo.
        return combo.completed(raw,v,mask) or (
            v['combat_attacks_sent']>=2 and v['combat_target_damage_packets']>0 and
            combo.incomplete_reason(raw,v,mask)=='COMBO_FEWER_CONTACTS_WITH_TARGET_DEAD')

    def capture_npc(self,name):
        if name=='combate-reentrada' and hasattr(self,'cycle_test'):
            raw=self.state('world-state.json');a=actions(raw)
            ignored={'ground_items','ground_added','ground_ownership_updates','ground_catalog_models','ground_catalog_items',
                     'ground_models_loaded','ground_visible','ground_draws','ground_culled','ground_budget_culls','ground_gpu_bytes',
                     'actor_attack_approaches','actors_replaced','actors_synced'}
            unexpected={k:a[k] for k in FLAGS+COUNTS if k not in ignored and a[k]}
            inventory_matches=inv.safe_inventory(raw)['inventory_items']==self.cycle_test['final_items']
            if raw.get('inventory_yang',0)!=self.cycle_test['yang_after'] or not inventory_matches or unexpected:
                self.failure_diagnostics={'world_action_reentry':dict(unexpected=unexpected,inventory_matches=inventory_matches,
                                                                      yang=raw.get('inventory_yang',0),expected_yang=self.cycle_test['yang_after'])}
                raise world.SmokeError('WORLD_ACTION_REENTRY_NOT_PERSISTED_OR_CLEARED')
            self.cycle_test['reentry_verified']=True;name='ciclo-reentrada'
        return super().capture_npc(name)

    def wait_actions(self,predicate,code,seconds=15,attack_before=None):
        deadline=time.monotonic()+seconds;last=0
        while time.monotonic()<deadline:
            raw=self.state('world-state.json');a=actions(raw);combat=combat_observation(raw)
            if attack_before is not None:combat['attacks_before']=attack_before
            self.failure_diagnostics={'world_actions':dict(a,combat=combat,hp=raw.get('combat_hp'),yang=raw.get('inventory_yang'),state=raw.get('state'))}
            if raw.get('state')!='world':
                self.failure_diagnostics['world_actions'].update(last_header=raw.get('last_header'),last_length=raw.get('last_length'),code=self.state('game-state.json').get('code'))
                raise world.SmokeError('WORLD_ACTION_WORLD_LOST')
            if predicate(raw):return raw
            if seconds>30 and time.monotonic()-last>20:
                print(json.dumps(dict(waiting=code,hp=raw.get('combat_hp'),ground=a['ground_items'],own_damage=raw.get('combat_own_damage_packets'))),flush=True);last=time.monotonic()
            time.sleep(.15)
        raise world.SmokeError(code)

    def provoke(self):
        geometry=self.state()
        if not geometry.get('target_probe_available') or geometry.get('target_probe_kind')!='enemy':raise world.SmokeError('WORLD_ACTION_NO_NATURAL_ENEMY')
        self.tap_target('world_target_test')
        raw=self.wait_actions(lambda r:r.get('target_selected') and r.get('target_kind')=='enemy' and r.get('target_server_confirmed'),'WORLD_ACTION_ENEMY_SELECTION_FAILED')
        count=raw['combat_attacks_sent'];self.tap('world_attack')
        return self.wait_actions(lambda r:r['combat_attacks_sent']>count and not r.get('combat_active') and not r.get('combat_approaching'),'WORLD_ACTION_PROVOCATION_FAILED',25,attack_before=count)

    def exercise_target(self,initial,fixture,timeout):
        result=super().exercise_target(initial,fixture,timeout)
        if fixture['expected_kind']=='npc':return result
        result.pop('combo_test',None)
        # A completed normal sword chain may kill a wolf. If needed, fight a
        # few more ordinary wolves; never synthesize a ground reward.
        for attempt in range(5):
            raw=self.state('world-state.json')
            if raw.get('ground_items',0)>0:break
            self.provoke();time.sleep(1)
        before=self.wait_actions(lambda r:r['ground_items']>0 and r['ground_visible']>0 and r['ground_draws']>0 and r['ground_models_loaded']>0 and r['ground_load_failures']==0,'WORLD_ACTION_NATURAL_DROP_NOT_DRAWN')
        self.capture_npc('ciclo-suelo')
        self.tap('world_loot');modal=self.wait_actions(lambda r:r['loot_open'],'WORLD_ACTION_LOOT_UI_MISSING')
        geometry=self.state();sw,sh=geometry['surface']
        self.command(['shell','input','tap',str(round(sw*.94)),str(round(sh*.45))])
        unchanged=self.state('world-state.json')
        stable=('movement_packets_sent','stop_packets_sent','local_x','local_y','pickup_queued')
        if not unchanged.get('loot_open') or any(unchanged[k]!=modal[k] for k in stable):raise world.SmokeError('WORLD_ACTION_MODAL_MOVED_PLAYER')
        self.command(['shell','input','keyevent','4']);self.wait_actions(lambda r:not r['loot_open'],'WORLD_ACTION_LOOT_BACK_FAILED')
        self.command(['shell','input','keyevent','54']);self.wait_actions(lambda r:r['loot_open'],'WORLD_ACTION_LOOT_KEY_FAILED');self.capture_npc('ciclo-panel')
        # Other enemies may drop loot while the modal checks run. Rebaseline
        # immediately before pickup so a different ADD cannot hide this DEL.
        before=self.wait_actions(lambda r:r['ground_items']>0 and r['ground_visible']>0 and r['ground_draws']>0 and r['ground_models_loaded']>0 and r['ground_load_failures']==0,'WORLD_ACTION_NATURAL_DROP_NOT_DRAWN')
        self.tap('loot_first')
        picked=self.wait_actions(lambda r:receipt(before,r) and r['ground_visible']<before['ground_visible'] and r['ground_draws']>before['ground_draws'],'WORLD_ACTION_PICKUP_RECEIPT_OR_VISUAL_DEL_MISSING',25)
        self.capture_npc('ciclo-recogido')
        t=dict(natural_drop_received=True,ground_draw_verified=True,ground_visual_delete_verified=True,ui_pickup_verified=True,paired_receipt_verified=True,loot_modal_blocked_movement=True,loot_back_and_key_verified=True,
               pickup_sent=picked['pickup_sent'],rewards_observed=picked['pickup_rewards_observed'],ground_removed=picked['ground_removed'],
               ground_visible_before=before['ground_visible'],ground_visible_after=picked['ground_visible'],ground_models_loaded=picked['ground_models_loaded'],
               yang_before=before['inventory_yang'],yang_after=picked['inventory_yang'],items_before=total_items(before),items_after=total_items(picked),
               pickup_yang_after=picked['inventory_yang'],pickup_items_after=total_items(picked),
               death_packet_verified=False,revival_confirmed=False,reentry_verified=False)
        # Remove only this fresh character's chest armor using normal UI, then
        # let one ordinary enemy finish the fight. No player HP is written.
        self.tap('world_inventory');self.tap('inventory_equipment_armor');self.tap('inventory_action_0')
        self.wait_inventory(lambda r:not r['inventory_action_pending'] and any(i['vnum']==11205 and i['cell']<270 for i in r['inventory_items']),'WORLD_ACTION_UNEQUIP_FAILED')
        self.tap('inventory_close')
        raw=self.state('world-state.json')
        if not raw['combat_dead'] and not raw['combat_stunned'] and raw.get('combat_own_damage_packets',0)==0:self.provoke()
        dead=self.wait_actions(lambda r:r['combat_dead'] and r['combat_hp']==0 and r['death_modal'] and r['own_death_packets']>0 and r['death_phases']>0,'WORLD_ACTION_NATURAL_DEATH_MISSING',150)
        t.update(death_packet_verified=True,death_hp=dead['combat_hp'],own_damage_packets=dead['combat_own_damage_packets'],own_death_packets=dead['own_death_packets'],death_phases=dead['death_phases'])
        self.capture_npc('ciclo-muerte')
        # The server owns the countdown. Exercise a real rejection first and
        # verify it leaves the modal and death intact, then retry after 12 s.
        self.command(['shell','input','keyevent','22']);self.command(['shell','input','keyevent','21']);self.command(['shell','input','keyevent','66']);time.sleep(1)
        early=self.state('world-state.json')
        t['early_request_kept_dead']=early.get('combat_dead') is True and early.get('death_modal') is True and early.get('revival_confirmed')==0 and early.get('revival_sent')==1
        if not t['early_request_kept_dead']:raise world.SmokeError('WORLD_ACTION_PREMATURE_REVIVAL')
        time.sleep(12)
        self.wait_actions(lambda r:not r['revival_pending'],'WORLD_ACTION_RESTART_TIMEOUT_NOT_CLEARED')
        self.tap('revive_here')
        alive=self.wait_actions(lambda r:r['revival_confirmed']>0 and not r['revival_pending'] and not r['combat_dead'] and r['combat_hp']>0 and not r['death_modal'],'WORLD_ACTION_REVIVAL_NOT_CONFIRMED')
        t.update(revival_confirmed=True,revival_sent=alive['revival_sent'],close_commands=alive['revival_close_commands'],revived_hp=alive['combat_hp'],server_position_updates=alive['server_position_updates'])
        self.capture_npc('ciclo-revivido')
        self.tap('world_inventory');ready=self.wait_inventory(lambda r:r['inventory_ready'] and not r['inventory_action_pending'],'WORLD_ACTION_HEAL_INVENTORY')
        self.click_cell(self.item(ready,27051)['cell']);self.tap('inventory_action_0');self.tap('item_confirm')
        ready=self.wait_inventory(lambda r:not r['inventory_action_pending'],'WORLD_ACTION_HEAL_FAILED')
        self.click_cell(self.item(ready,11205)['cell']);self.tap('inventory_action_0')
        self.wait_inventory(lambda r:not r['inventory_action_pending'] and any(i['vnum']==11205 and i['cell']==270 for i in r['inventory_items']),'WORLD_ACTION_REEQUIP_FAILED')
        self.tap('inventory_close');raw=self.state('world-state.json')
        t['items_after']=total_items(raw);t['yang_after']=raw['inventory_yang'];t['final_items']=inv.safe_inventory(raw)['inventory_items'];self.cycle_test=t
        result['life_loot_test']=t;self.failure_diagnostics={};return result

if __name__=='__main__':
    # A different, terrain-audited natural dog spawn avoids selecting enemies
    # across the cliff beside the historical sword-combo fixture. Only the
    # owned, never-selected QA character is placed; no spawn files are edited.
    world.ACTOR_FIXTURES['enemy_dog'].update(x=455100,y=948400)
    combo.TOUCHES=combo.build_touch();world.PhoneWorld=WorldActionsPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    try:raise SystemExit(world.main())
    finally:subprocess.run([str(combo.sdk_directory(None)/'platform-tools/adb.exe'),'shell','rm','-f','/data/local/tmp/m2-combo-touches.jar'],capture_output=True,timeout=20)
