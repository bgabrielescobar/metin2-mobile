"""Real per-species combat through normal Android touches on disposable owners.

Uses the ordinary apprentice chest and original server mobs. Only the fresh,
never-selected enemy QA owner receives a cold health reserve, allowing the
nearby groups to retaliate. Tiger QA also starts with strength 120. No spawns,
item grants, GM commands or personal players.
"""
import argparse,json,re,shutil,sys,time
from pathlib import Path
import battle_live_smoke as battle
import expanded_actors_live_smoke as expanded
import skills_live_smoke as skills
world=battle.world
BASE=world.PhoneWorld
QA_HEALTH_RESERVE=60000


class SpeciesAccount(skills.SkillAccount):
    fixture_skill_groups={'npc_vendor':1,'enemy_dog':1}
    family=''

    def metadata(self):
        data=super().metadata();data['qa_combat_vitals_fixture']=getattr(self,'qa_combat_vitals_fixture',False);return data

    def place_actor_fixture(self,name,audit):
        super().place_actor_fixture(name,audit)
        if name=='enemy_dog':self.prepare_combat_vitals()

    def prepare_combat_vitals(self):
        if (not self.fresh_created_in_this_run or self.selection_attempted or not self.fixture_applied or
                self.fixture_name!='enemy_dog' or not self.qa_skill_fixture or self.removed or self.delete_confirmed):
            raise world.SmokeError('SPECIES_VITALS_REQUIRE_COLD_OWNER')
        _,login,stored,social,marker=self.owned_record();pid=world.temporary_id(self.player_id);aid=world.temporary_id(self.account_id)
        initial=world.auth.rows("SELECT random_hp,hp,st FROM player.player WHERE id=%d AND account_id=%d AND name='%s' AND level=5 AND job=0 AND playtime=0;"%(pid,aid,self.character_name))
        if len(initial)!=1 or len(initial[0])!=3 or initial[0][0]!='0' or initial[0][2]!='6' or not re.fullmatch('[0-9]{1,4}',initial[0][1]) or not 0<int(initial[0][1])<=2000:
            raise world.SmokeError('SPECIES_INITIAL_VITALS_UNEXPECTED')
        fixture=world.ACTOR_FIXTURES['enemy_dog'];self.qa_combat_vitals_fixture=True;self.checkpoint()
        changed=world.auth.rows("UPDATE player.player p JOIN account.account a ON a.id=p.account_id JOIN player.player_index pi ON pi.id=a.id "
            "SET p.random_hp=%d,p.hp=%d,p.st=%d WHERE p.id=%d AND p.account_id=%d AND p.name='%s' AND p.level=5 AND p.job=0 "
            "AND p.playtime=0 AND p.random_hp=0 AND p.hp=%d AND p.st=6 AND p.skill_group=1 AND p.skill_point=4 AND p.x=%d AND p.y=%d AND p.map_index=1 "
            "AND a.id=%d AND a.login='%s' AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
            "AND pi.pid1=p.id AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1; SELECT ROW_COUNT();"%
            (QA_HEALTH_RESERVE,QA_HEALTH_RESERVE,120 if self.family=='tiger' else 6,pid,aid,self.character_name,int(initial[0][1]),fixture['x'],fixture['y'],aid,login,stored,social,marker))
        if changed!=[['1']]:raise world.SmokeError('SPECIES_VITALS_CAS_FAILED')
        self.checkpoint()


def samples(raw,key):
    rows=raw.get('actor_combat_samples')
    if not isinstance(rows,list) or len(rows)>16:raise world.SmokeError('SPECIES_SAMPLES_INVALID')
    result=[]
    for row in rows:
        if not isinstance(row,dict):raise world.SmokeError('SPECIES_SAMPLE_INVALID')
        if row.get('key')!=key:continue
        for field in ('selected','moving','walking','dead','stunned'):
            if type(row.get(field)) is not bool:raise world.SmokeError('SPECIES_SAMPLE_FLAG_INVALID')
        for field in ('race','attack_serial','hit_serial','attack_age_ms','move_function','move_argument','duration_ms'):
            if type(row.get(field)) is not int or not 0<=row[field]<=0xffffffff:raise world.SmokeError('SPECIES_SAMPLE_COUNTER_INVALID')
        if row.get('motion') not in ('idle','walk','run','attack','attack2','attack3','damage','dead'):raise world.SmokeError('SPECIES_SAMPLE_MOTION_INVALID')
        result.append({k:row[k] for k in ('race','selected','attack_serial','hit_serial','attack_age_ms','move_function','duration_ms','moving','dead','stunned','motion')})
    return result


class SpeciesPhone(battle.inv.InventoryPhone):
    family=''

    def prepare(self):
        try:return super().prepare()
        except world.SmokeError:
            try:
                raw=self.state();pid=self.command(['shell','pidof',self.package],allow_failure=True).stdout.strip()
                fifo=self.command(['shell','run-as',self.package,'sh','-c','test -p files/qa-auth-input'],allow_failure=True)
                self.failure_diagnostics['qa_startup']=dict(fifo_present=fifo.returncode==0,visible=self.visible(),
                    process_matches=pid.isdigit() and raw.get('process_id')==int(pid),resources_loaded=raw.get('resources_loaded') is True,
                    surface=raw.get('surface'),page=raw.get('page'))
            except Exception:pass
            raise

    def equip_starter(self):
        ready=self.wait_inventory(lambda v:v['inventory_ready'] and not v['inventory_action_pending'],'SPECIES_INVENTORY_NOT_READY')
        self.tap('world_inventory');self.click_cell(self.item(ready,50187)['cell']);self.tap('inventory_action_0')
        self.wait_inventory(lambda v:v['item_confirmation']==4,'SPECIES_CHEST_CONFIRM_MISSING');self.tap('item_confirm')
        opened=self.wait_inventory(lambda v:not v['inventory_action_pending'] and any(r['vnum']==15 for r in v['inventory_items']),'SPECIES_CHEST_NOT_OPENED')
        for vnum in (15,11205):
            self.click_cell(self.item(opened,vnum)['cell']);self.tap('inventory_action_0')
            self.wait_inventory(lambda v:not v['inventory_action_pending'] and any(r['vnum']==vnum and r['cell']>=270 for r in v['inventory_items']),'SPECIES_EQUIP_NOT_RECEIVED')
        self.tap('inventory_close')
        self.wait_inventory(lambda v:not v['inventory_open'] and not v['inventory_action_pending'],'SPECIES_INVENTORY_CLOSE_NOT_CONFIRMED')

    def select_species(self,key,timeout):
        sizes=re.findall(r'(?:Physical|Override) size:\s*(\d+)x(\d+)',self.command(['shell','wm','size']).stdout)
        if not sizes:raise world.SmokeError('SPECIES_DISPLAY_SIZE_UNAVAILABLE')
        small,large=sorted(map(int,sizes[-1]));deadline=time.monotonic()+min(timeout,30);attempts=0
        moves=self.state('world-state.json')['movement_packets_sent']
        while time.monotonic()<deadline:
            self.require_visible()
            raw=self.state('world-state.json')
            self.failure_diagnostics['species_selection']=dict(expected=key,selected=raw.get('target_actor_model'),
                visible_models=sorted({r.get('key','') for r in raw.get('actor_render_samples',[])}),
                inventory_open=raw.get('inventory_open'),own_hp=raw.get('combat_hp'),attempts=attempts)
            if raw['movement_packets_sent']!=moves:raise world.SmokeError('SPECIES_SELECTION_MOVED_PLAYER')
            if raw.get('target_actor_model')==key and raw.get('target_server_confirmed') and raw.get('target_hp_known'):return raw
            candidates=[r for r in raw.get('actor_render_samples',[]) if r.get('key')==key and .08<r.get('screen_x',-1)<.92 and .08<r.get('screen_y',-1)<.80]
            if candidates and attempts<3:
                native=self.state();sw,sh=native['surface'];width,height=(large,small) if sw>sh else (small,large)
                row=candidates[0];x=round(row['screen_x']*sw+max(0,width-sw)/2);y=round(row['screen_y']*sh+max(0,height-sh)/2)
                self.command(['shell','input','touchscreen','-d','0','tap',str(x),str(y)])
                time.sleep(.25)
            else:
                # Normal mobile target cycling also reaches actors omitted
                # from the bounded projected diagnostic sample in crowds.
                self.tap('touch_target')
            attempts+=1
        raise world.SmokeError('SPECIES_VISIBLE_SELECTION_FAILED')

    def exercise_target(self,initial,fixture,timeout):
        if fixture['expected_kind']=='npc':return BASE.exercise_target(self,initial,fixture,timeout)
        key=expanded.CASES[self.family]['enemy'][2]
        try:self.equip_starter()
        except world.SmokeError:
            try:
                failed=self.state('world-state.json');geometry=self.state()
                self.failure_diagnostics['equip_details']={k:failed.get(k) for k in ('combat_hp','combat_max_hp','combat_dead','combat_stunned','inventory_open','inventory_selected','weapon_vnum','armor_vnum')}
                self.failure_diagnostics['equip_details']['items']=[{k:r[k] for k in ('window','cell','vnum','count')} for r in failed.get('inventory_items',[])]
                self.failure_diagnostics['equip_details']['geometry']={k:geometry.get(k) for k in ('surface','origin','scale','inventory_grid','inventory_close')}
                self.capture_npc('species-'+self.family+'-equip-failure')
            except Exception:pass
            raise
        raw=self.select_species(key,timeout);before=battle.combat(raw)
        if before['combat_max_hp']<QA_HEALTH_RESERVE:raise world.SmokeError('SPECIES_VITALS_FIXTURE_NOT_RECEIVED')
        selected=world.safe_target_state(raw)
        selected.update(animation_verified=initial['animation_verified'],actor_test=initial['actor_test'])
        selected['target_test']=dict(expected_kind='enemy',selection_by_touch_verified=True,server_response_verified=True,
            selection_control='projected_actor_or_target_button',
            name_visible_verified=raw['target_name_present'],hp_from_server_verified=True,hp_percent=raw['target_hp_percent'],
            target_requests_sent=raw['target_requests'],target_updates_received=raw['target_updates'],successful_picks=raw['target_pick_successes'],
            player_movement_sent=False,deselection_verified=False,session_cleared_after_back=False)
        start_draws={(r['key'],r['clip']):r['draws'] for r in raw['actor_catalog_draws']}
        trace=[];captured=set();min_hp=before['target_hp_percent'];own_start=before['combat_own_damage_packets']
        self.capture_npc('species-'+self.family+'-before');self.tap('world_attack')
        started=time.monotonic();deadline=started+45;last_attack=started;attack_seen=False;zero_presses=0;zero_before=None
        while time.monotonic()<deadline:
            raw=self.state('world-state.json');current=battle.combat(raw)
            draws={r['clip']:r['draws']-start_draws.get((key,r['clip']),0) for r in raw['actor_catalog_draws'] if r['key']==key}
            observed=samples(raw,key)
            event=dict(elapsed=round(time.monotonic()-started,2),samples=observed,target_model=raw.get('target_actor_model'),
                target_hp=current['target_hp_percent'],own_hp=current['combat_hp'],own_damage=current['combat_own_damage_packets'],
                target_damage=current['combat_target_damage_packets'],deaths=current['combat_enemy_deaths'],attacks_sent=current['combat_attacks_sent'],draws=draws)
            if len(trace)<160:trace.append(event)
            self.failure_diagnostics={'species_combat':dict(family=self.family,key=key,trace=trace)}
            if current['state']!='world':raise world.SmokeError('SPECIES_WORLD_LOST')
            if current['combat_dead']:raise world.SmokeError('SPECIES_ORDINARY_PLAYER_DIED')
            attack_seen=attack_seen or (sum(draws.get(c,0) for c in ('attack','attack2'))>0 and any(r['selected'] and r['attack_serial']>0 for r in observed))
            if raw.get('target_actor_model')==key and current['target_hp_known']:min_hp=min(min_hp,current['target_hp_percent'])
            for phase in ('attack','damage','dead'):
                if phase not in captured and any(r['motion'] in (('attack','attack2') if phase=='attack' else (phase,)) for r in observed):
                    self.capture_npc('species-'+self.family+'-'+phase);captured.add(phase)
            if current['combat_enemy_deaths']>0 and draws.get('dead',0)>0:break
            # Let the first surviving enemy retaliate before sending more normal
            # presses. Never synthesize an enemy attack or alter its health.
            can_continue=attack_seen and current['combat_own_damage_packets']>own_start or time.monotonic()-started>12
            if can_continue and not current['combat_active'] and not current['combat_approaching'] and time.monotonic()-last_attack>1:
                if raw.get('target_actor_model')!=key:raise world.SmokeError('SPECIES_TARGET_LOST_BEFORE_DEATH')
                if current['target_hp_known'] and current['target_hp_percent']==0:
                    zero_presses+=1
                    if zero_before is None:zero_before=current['combat_attacks_sent']
                self.tap('world_attack');last_attack=time.monotonic()
            time.sleep(.04)
        else:raise world.SmokeError('SPECIES_COMBAT_TRANSITIONS_TIMEOUT')
        if not attack_seen or draws.get('damage',0)<=0 or current['combat_own_damage_packets']<=own_start or current['combat_target_damage_packets']<=0:
            raise world.SmokeError('SPECIES_COMBAT_EVIDENCE_INCOMPLETE')
        selected['species_combat_test']=dict(family=self.family,key=key,selected_model_verified=True,cold_health_reserve=QA_HEALTH_RESERVE,
            original_attack_rendered=True,original_damage_rendered=True,original_death_rendered=True,
            incoming_server_damage=True,outgoing_server_damage=True,death_from_server=True,
            initial_target_hp=before['target_hp_percent'],lowest_target_hp=min_hp,attacks_sent=current['combat_attacks_sent'],
            own_damage_packets=current['combat_own_damage_packets']-own_start,target_damage_packets=current['combat_target_damage_packets'],
            selected_enemy_deaths=current['combat_enemy_deaths'],zero_percent_attack_presses=zero_presses,
            attack_transmitted_after_zero_percent=zero_before is not None and current['combat_attacks_sent']>zero_before,
            capture_phases=sorted(captured),cold_strength=120 if self.family=='tiger' else 6,draws=draws,trace=trace)
        self.failure_diagnostics={};return selected

    def clear_target(self,result,timeout):
        if 'species_combat_test' not in result:return BASE.clear_target(self,result,timeout)
        if self.state('world-state.json').get('target_selected'):
            self.tap_target('world_target_close')
            self.wait_game(lambda _:not self.state('world-state.json').get('target_selected'),'SPECIES_CLEAR_FAILED')
        result['target_test']['deselection_verified']=True


def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--family',required=True,choices=expanded.CASES);parser.add_argument('--recover',type=Path)
    args,remaining=parser.parse_known_args();expanded.configure(args.family);SpeciesPhone.family=SpeciesAccount.family=args.family;world.PhoneWorld=SpeciesPhone;world.TemporaryWorldAccount=SpeciesAccount
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*remaining,*(['--recover',str(args.recover)] if args.recover else [])]
    result=world.main();source=args.recover.resolve() if args.recover else world.PROJECT/'build/resultado-world-live-android.json'
    report=json.loads(source.read_bytes());report['species_combat_family']=args.family
    (world.PROJECT/('build/hito42-'+args.family+'.json')).write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    if report.get('success') and not args.recover:
        destination=world.PROJECT/'verificacion/evidencia-hito-42';destination.mkdir(exist_ok=True)
        phases=['before',*report['results']['android_actor_enemy']['species_combat_test']['capture_phases']]
        for phase in phases:
            path=world.PROJECT/'build/telefono'/('npc-species-'+args.family+'-'+phase+'.png');shutil.copyfile(path,destination/path.name)
    return result
if __name__=='__main__':raise SystemExit(main())
