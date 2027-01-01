"""Real original palbang circular skill, ordinary owned disposable warriors only."""
import json,subprocess,sys,time
import skills_live_smoke as skills
from build import PROJECT,GAME
world=skills.world;inv=skills.inv;npc=skills.npc

class SpinAccount(skills.SkillAccount):
    fixture_skill_groups={'npc_vendor':1,'enemy_dog':1}

def snapshot(raw):
    flags=('offensive_active','offensive_approaching','offensive_mana_observed','offensive_window_closed')
    counts=('offensive_casts_queued','offensive_casts_sent','offensive_motions_sent','offensive_hits_queued','offensive_hits_sent','offensive_latest_victims','offensive_last_damage_flags','offensive_damage_events','offensive_positive_damage_events','offensive_cancellations','offensive_draws','offensive_synced_draws','offensive_approaches','offensive_level','offensive_cooldown_ms')
    if any(type(raw.get(k)) is not bool for k in flags) or any(type(raw.get(k)) is not int or not 0<=raw[k]<=10000000 for k in counts):raise world.SmokeError('OFFENSIVE_DIAGNOSTICS_INVALID')
    return {k:raw[k] for k in flags+counts}

class SpinPhone(skills.SkillsPhone):
    def wait_offensive(self,predicate,code,seconds=18):
        end=time.monotonic()+seconds
        while time.monotonic()<end:
            raw=self.state('world-state.json');s=snapshot(raw)
            self.failure_diagnostics={'offensive':s,'mana':raw.get('mana'),'combat_hp':raw.get('combat_hp'),'target_hp_percent':raw.get('target_hp_percent'),'movement_motion':raw.get('movement_motion')}
            if raw.get('state')!='world':raise world.SmokeError('OFFENSIVE_WORLD_LOST')
            if predicate(raw):return raw
            time.sleep(.08)
        raise world.SmokeError(code)
    def exercise_target(self,initial,fixture,timeout):
        if fixture['expected_kind']=='npc':return super().exercise_target(initial,fixture,timeout)
        # A moving monster's tiny projected hitbox can move between the ADB
        # geometry read and touch. Exercise the player's fixed target button,
        # then require the real server response without claiming a ray pick.
        if initial.get('animation_verified') is not True or not isinstance(initial.get('actor_test'),dict):raise world.SmokeError('OFFENSIVE_ACTOR_EVIDENCE_MISSING')
        before_target=self.state('world-state.json');baseline=world.safe_target_state(before_target)
        self.target_session_unchanged(baseline,initial)
        if baseline['target_selected']:raise world.SmokeError('OFFENSIVE_TARGET_NOT_CLEAR')
        self.tap('touch_target')
        raw=self.wait_offensive(lambda r:r.get('touch_target_clicks',0)>before_target.get('touch_target_clicks',0) and
            r['target_selected'] and r['target_kind']=='enemy' and r['target_server_confirmed'] and r['target_name_present'] and
            r['target_hp_known'] and r['target_bar_visible'] and r['target_hp_bar_visible'] and
            r['target_requests']>baseline['target_requests'] and r['target_updates']>baseline['target_updates'],
            'OFFENSIVE_TARGET_SELECTOR_NOT_CONFIRMED',seconds=min(timeout,15))
        selected=world.safe_target_state(raw);self.target_session_unchanged(selected,baseline)
        selected.update(animation_verified=initial['animation_verified'],actor_test=initial['actor_test'],target_test=dict(
            expected_kind='enemy',selection_by_touch_verified=True,selection_control='touch_target',server_response_verified=True,
            name_visible_verified=True,hp_from_server_verified=True,hp_percent=selected['target_hp_percent'],npc_hp_hidden_verified=False,
            target_requests_sent=selected['target_requests']-baseline['target_requests'],target_updates_received=selected['target_updates']-baseline['target_updates'],
            successful_picks=selected['target_pick_successes']-baseline['target_pick_successes'],player_movement_sent=False,
            deselection_verified=False,session_cleared_after_back=False))
        ready=self.wait_inventory(lambda r:r['inventory_ready'] and not r['inventory_action_pending'],'OFFENSIVE_BAG_NOT_READY')
        self.tap('world_inventory');self.click_cell(self.item(ready,50187)['cell']);self.tap('inventory_action_0');self.wait_inventory(lambda r:r['item_confirmation']==4,'OFFENSIVE_CHEST_CONFIRM');self.tap('item_confirm')
        opened=self.wait_inventory(lambda r:not r['inventory_action_pending'] and any(i['vnum']==15 for i in r['inventory_items']),'OFFENSIVE_CHEST_OPEN')
        for vnum in (15,11205):
            self.click_cell(self.item(opened,vnum)['cell']);self.tap('inventory_action_0')
            self.wait_inventory(lambda r:not r['inventory_action_pending'] and any(i['vnum']==vnum and i['cell']>=270 for i in r['inventory_items']),'OFFENSIVE_EQUIP_NOT_RECEIVED')
        self.tap('inventory_close');before=self.wait_offensive(lambda r:r['skills_ready'] and r['combat_ready'],'OFFENSIVE_NOT_READY')
        if before['offensive_level'] or before['skill_points']!=4:raise world.SmokeError('OFFENSIVE_FIXTURE_NOT_FRESH')
        self.tap('skills_button');self.wait_offensive(lambda r:r['skills_open'],'OFFENSIVE_MENU_OPEN');self.capture_npc('giro-menu')
        self.tap('skill_train2');trained=self.wait_offensive(lambda r:r['offensive_level']==1 and r['skill_train_confirmed']==1 and not r['skill_pending'],'OFFENSIVE_TRAIN_NOT_CONFIRMED')
        if trained['skill_points']!=3:raise world.SmokeError('OFFENSIVE_POINT_DEBIT')
        self.capture_npc('giro-aprendido');self.tap('skills_close')
        attempted=[];captured=False;success=None
        for attempt in range(3):
            before=self.wait_offensive(lambda r:not r['offensive_active'] and not r['offensive_cooldown_ms'],'OFFENSIVE_COOLDOWN_NOT_FINISHED',seconds=18)
            self.cast_touch(2)
            started=self.wait_offensive(lambda r:r['offensive_casts_sent']==attempt+1 and r['offensive_draws']>before['offensive_draws'] and r['offensive_synced_draws']>before['offensive_synced_draws'],'OFFENSIVE_CAST_NOT_OBSERVED')
            if not captured:self.capture_npc('giro-animacion');captured=True
            ended=self.wait_offensive(lambda r:not r['offensive_active'] and r['skill_cast_ms']==0,'OFFENSIVE_CAST_NOT_FINISHED')
            if ended['combat_attacks_sent'] or ended['combat_combo_motions_sent']:raise world.SmokeError('OFFENSIVE_UNEXPECTED_BASIC_ATTACK')
            attempted.append(snapshot(ended))
            if ended['offensive_positive_damage_events']>before['offensive_positive_damage_events'] and ended['offensive_hits_sent']>before['offensive_hits_sent']:
                success=ended;break
        if success is None:raise world.SmokeError('OFFENSIVE_REAL_DAMAGE_NOT_OBSERVED')
        if not success['offensive_mana_observed'] or success['offensive_latest_victims']>12 or not success['offensive_synced_draws']:raise world.SmokeError('OFFENSIVE_AUTHORITY_OR_LIMIT')
        self.capture_npc('giro-impacto');self.tap('skill_touch2');time.sleep(.3);repeat=self.state('world-state.json')
        if repeat['offensive_casts_sent']!=success['offensive_casts_sent']:raise world.SmokeError('OFFENSIVE_COOLDOWN_SPAM')
        self.capture_npc('giro-final');result=world.safe_target_state(repeat)
        result.update({k:selected[k] for k in ('animation_verified','actor_test','target_test')})
        result['offensive_test']=dict(ordinary_training_verified=True,training_points_remaining=3,original_motion_observed=True,weapon_body_synchronized=True,real_server_damage_observed=True,
            no_basic_attacks=True,cooldown_repeat_blocked=True,attempts=attempted,final=snapshot(repeat),server_persistence_verified=False)
        self.failure_diagnostics={'offensive_completed':result['offensive_test']};return result
    def clear_target(self,result,timeout):
        if 'offensive_test' not in result:return super().clear_target(result,timeout)
        # A killed actor already removed its target HUD. A stale close-button
        # coordinate would be a ground click and start an unrelated route.
        if self.state('world-state.json').get('target_selected'):
            self.tap_target('world_target_close');end=time.monotonic()+min(timeout,10)
            while time.monotonic()<end:
                if not self.state('world-state.json').get('target_selected'):break
                time.sleep(.1)
            else:raise world.SmokeError('OFFENSIVE_CLEAR_TARGET_FAILED')
        result['target_test']['deselection_verified']=True
        result['target_test']['clear_requests_sent']=self.state('world-state.json').get('target_clears',0)
    def enter_world(self,account,timeout):
        result=super().enter_world(account,timeout)
        if 'offensive_test' not in result:return result
        parser=world.argparse.ArgumentParser();parser.add_argument('--host');parser.add_argument('--auth-port',type=int,default=11000);parser.add_argument('--game-port',type=int,default=11011)
        args,_=parser.parse_known_args();host=args.host or json.loads((GAME/'network.json').read_text(encoding='utf-8'))['host'];probe=PROJECT/'build/windows/compartido/Release/m2_game_probe.exe'
        r=subprocess.run([str(probe),'--skills-read',host,str(args.auth_port),str(args.game_port),'0'],input=account.login+'\n'+account.password+'\n',capture_output=True,text=True,timeout=timeout,cwd=GAME)
        try:data=json.loads(r.stdout)
        except ValueError:raise world.SmokeError('OFFENSIVE_REENTRY_NOT_JSON') from None
        if r.returncode or not all(data.get(k) is True for k in ('success','secure','auth_secure','world_entered','skills_ready')) or data.get('offensive_level')!=1 or data.get('skill_points')!=3:raise world.SmokeError('OFFENSIVE_REENTRY_NOT_CONFIRMED')
        result['offensive_test'].update(server_persistence_verified=True,reentry_level=data['offensive_level'],reentry_points=data['skill_points']);return result

def verify_rules():
    skills.verify_public_rules();saved=json.loads((PROJECT/'dependencias/giros-android/reglas-publicas.json').read_text(encoding='utf-8'))
    actual=world.auth.rows("SELECT dwVnum,bMaxLevel,bLevelLimit,szSPCostPoly,szCooldownPoly,setFlag,iMaxHit,dwTargetRange,dwSplashRange,szPointPoly FROM player.skill_proto WHERE dwVnum=2;")
    if actual!=saved['skill']:raise world.SmokeError('OFFENSIVE_PUBLIC_RULES_CHANGED')
if __name__=='__main__':
    if '--recover' not in sys.argv:verify_rules()
    world.ACTOR_FIXTURES['enemy_dog'].update(x=455100,y=948400);world.TemporaryWorldAccount=SpinAccount;world.PhoneWorld=SpinPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
