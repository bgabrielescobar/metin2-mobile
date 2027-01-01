"""Real linked sword hits against ordinary enemies, on owned QA characters."""
import json,math,re,sys,time,subprocess,zipfile
import battle_live_smoke as battle
from build import PROJECT,run,sdk_directory,executable
world=battle.world;inv=battle.inv;npc=battle.npc

def completed(raw,v,mask):
    ended=not raw.get('combat_active') and (mask==15 or not v['target_selected'] or v['combat_enemy_deaths']>0)
    # Counters span the session. Two separate 1-2 chains must not certify
    # one 1-2-3-4 combo, even if the last enemy died.
    attacks=v['combat_attacks_sent']
    return (ended and 2<=attacks<=4 and mask==(1<<attacks)-1 and
            raw.get('combat_combo_motions_sent')==attacks and v['combat_target_damage_packets']>=1)

def incomplete_reason(raw,v,mask):
    if not v['combat_target_damage_packets']:
        return 'COMBO_LINKED_DAMAGE_NOT_OBSERVED'
    sent=v['combat_attacks_sent']
    if (not raw.get('combat_active') and mask==15 and raw.get('combat_combo_motions_sent')==4
            and v['combat_enemy_deaths'] and not v['target_selected'] and 0<sent<4
            and raw.get('combat_attacks_queued')==sent==raw.get('combat_selected_contacts')
            and raw.get('combat_other_contacts')==0):
        return 'COMBO_FEWER_CONTACTS_WITH_TARGET_DEAD'
    return 'COMBO_CHAIN_INCOMPLETE'

def record_touch_sample(samples,raw,elapsed_ms):
    # Host observation time, not the time the Android input event was dispatched.
    keys=('touch_attack_clicks','combat_combo_step','combat_combo_inputs',
          'combat_combo_buffered','combat_starts','combat_attacks_sent','combat_target_damage_packets',
          'combat_combo_motions_sent','combat_attacks_queued','combat_enemy_deaths',
          'combat_selected_contacts','combat_other_contacts','combat_approach_starts','combat_hp','combat_dead',
          'target_selected','target_server_confirmed','combat_active','touch_attack_held')
    row={k:raw[k] for k in keys if type(raw.get(k)) in (int,bool)}
    if not row or len(samples)>=100:return
    if samples and all(samples[-1].get(k)==row.get(k) for k in keys):return
    samples.append(dict(elapsed_ms=elapsed_ms,**row))

def build_touch():
    sys.stdout.reconfigure(encoding='utf-8');sys.stderr.reconfigure(encoding='utf-8')
    sdk=sdk_directory(None);folder=PROJECT/'build/combo-qa';classes=folder/'classes';classes.mkdir(parents=True,exist_ok=True);platform=sdk/'platforms/android-34/android.jar'
    run([executable('javac'),'--release','8','-cp',platform,'-d',classes,PROJECT/'herramientas/android_qa/ComboTouch.java'],folder/'javac.log')
    compiled=folder/'classes.jar'
    with zipfile.ZipFile(compiled,'w') as z:
        for p in classes.rglob('*.class'):z.write(p,p.relative_to(classes).as_posix())
    dex=folder/'dex';dex.mkdir(exist_ok=True)
    run([executable('java'),'-Xmx256m','-cp',sdk/'build-tools/36.1.0/lib/d8.jar','com.android.tools.r8.D8','--lib',platform,'--min-api','26','--output',dex,compiled],folder/'dex.log')
    output=folder/'touches.jar'
    with zipfile.ZipFile(output,'w') as z:z.write(dex/'classes.dex','classes.dex')
    return output

def observed_hold(samples):
    return any(row.get('touch_attack_held') and row.get('combat_combo_step',0)>=2 for row in samples)

def input_verified(raw,samples,touch_result,hold):
    if not hold:return raw['combat_combo_inputs']>=1
    return (touch_result.get('held') is True and touch_result.get('touches')==1 and
            raw['combat_combo_inputs']==0 and raw.get('touch_attack_held') is False and
            observed_hold(samples))

class ComboPhone(battle.BattlePhone):
    encounter_complete=staticmethod(completed)
    hold=False
    species=None
    def close(self):
        try:
            return super().close()
        finally:
            self.close_combo_touch()

    def tap(self,control):
        # Animations and despawns can hide a control between the state read
        # and hit testing. Only retry a tap that never sent input.
        if control not in ('world_target_close','select_start','world_back','world_menu_exit','world_settings'):
            return super().tap(control)
        deadline=time.monotonic()+2
        while True:
            try:return super().tap(control)
            except world.SmokeError as exc:
                if str(exc)!='ANDROID_CONTROL_INVALID':raise
                raw=self.state('world-state.json')
                if control=='world_target_close' and raw.get('target_selected') is False:return
                if time.monotonic()>=deadline:
                    self.failure_diagnostics={'control':control,'page':self.state().get('page'),
                        'dead':raw.get('combat_dead'),'target_selected':raw.get('target_selected')}
                    raise
                time.sleep(.12)

    def close_combo_touch(self):
        p=getattr(self,'injector',None)
        if p is not None:
            try:p.communicate(timeout=20)
            except subprocess.TimeoutExpired:p.kill();p.communicate(timeout=5)
        if getattr(self,'touch_device',None):
            adb,serial=self.touch_device
            subprocess.run([adb,'-s',serial,'shell','rm','-f','/data/local/tmp/m2-combo-touches.jar'],capture_output=True,timeout=20,check=True)
            self.touch_device=None

    def capture_npc(self,name):
        return super().capture_npc(name.replace('combate-','combo-'))
    def attack_point(self,geometry):
        x,y,w,h=geometry['world_attack'];sw,sh=geometry['surface']
        if any(type(v) not in (int,float) or not math.isfinite(v) for v in (x,y,w,h,sw,sh)) or min(w,h,sw,sh)<=0 or x<0 or y<0 or x+w>sw+1 or y+h>sh+1:raise world.SmokeError('COMBO_TOUCH_INVALID')
        return round(x+w/2),round(y+h/2)
    def start_combo_touch(self,x,y):
        self.touch_device=(str(self.adb),self.serial)
        upload=['push',str(TOUCHES),'/data/local/tmp/m2-combo-touches.jar']
        # Only the identical file transfer can be repeated. No tap has run yet.
        try:self.command(upload)
        except subprocess.TimeoutExpired:self.command(upload,timeout=40)
        return subprocess.Popen([str(self.adb),'-s',self.serial,'shell','CLASSPATH=/data/local/tmp/m2-combo-touches.jar','app_process','/system/bin','ComboTouch',str(x),str(y)]+(['hold'] if self.hold else []),stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
    def exercise_target(self,initial,fixture,timeout):
        if fixture['expected_kind']=='npc':return npc.NpcPhone.exercise_target(self,initial,fixture,timeout)
        if not self.species:
            selected=battle.BASE_WORLD_PHONE.exercise_target(self,initial,fixture,timeout)
        ready=self.wait_inventory(lambda v:v['inventory_ready'] and not v['inventory_action_pending'],'COMBO_INVENTORY_NOT_READY')
        self.tap('world_inventory')
        self.wait_inventory(lambda v:v['inventory_open'],'COMBO_INVENTORY_NOT_OPEN')
        self.click_cell(self.item(ready,50187)['cell']);self.tap('inventory_action_0')
        self.wait_inventory(lambda v:v['item_confirmation']==4,'COMBO_CHEST_CONFIRM_MISSING');self.tap('item_confirm')
        opened=self.wait_inventory(lambda v:not v['inventory_action_pending'] and any(r['vnum']==15 for r in v['inventory_items']),'COMBO_CHEST_NOT_OPENED')
        for vnum in (15,11205):
            self.click_cell(self.item(opened,vnum)['cell']);self.tap('inventory_action_0')
            self.wait_inventory(lambda v:not v['inventory_action_pending'] and any(r['vnum']==vnum and r['cell']>=270 for r in v['inventory_items']),'COMBO_EQUIP_MISSING')
        self.tap('inventory_close');deadline=time.monotonic()+10
        while time.monotonic()<deadline:
            raw=self.state('world-state.json')
            if raw.get('combat_ready') and not raw.get('inventory_open'):break
            time.sleep(.1)
        else:raise world.SmokeError('COMBO_NOT_READY')
        if self.species:
            from species_combat_live_smoke import SpeciesPhone
            raw=SpeciesPhone.select_species(self,self.species,timeout)
            before=battle.combat(raw)
            if not (before['combat_ready'] and before['target_hp_percent']>0 and before['target_kind']=='enemy'):
                raise world.SmokeError('COMBO_SPECIES_NOT_READY')
            selected=dict(animation_verified=initial['animation_verified'],actor_test=initial['actor_test'],
                target_test=dict(expected_kind='enemy',selection_by_touch_verified=True,server_response_verified=True,
                    selection_control='projected_actor_or_target_button',model=self.species,
                    name_visible_verified=raw['target_name_present'],hp_from_server_verified=True,hp_percent=raw['target_hp_percent'],
                    target_requests_sent=raw['target_requests'],target_updates_received=raw['target_updates'],
                    successful_picks=raw['target_pick_successes'],player_movement_sent=False,
                    deselection_verified=False,session_cleared_after_back=False))
        else:
            before=self.select_nearby_enemy(selected,timeout)
        if before['combat_attacks_sent'] or before['combat_damage_packets'] or before['combat_starts']:
            raise world.SmokeError('COMBO_NOT_FRESH')
        if not self.species:
            self.capture_npc('combo-antes')
        x,y=self.attack_point(self.state())
        injector=self.start_combo_touch(x,y)
        self.injector=injector
        started=time.monotonic();deadline=started+18;samples=[];captured=set();approach_retries=0
        while time.monotonic()<deadline:
            raw=self.state('world-state.json');v=battle.combat(raw)
            step=raw.get('combat_combo_step');mask=raw.get('combat_combo_stage_mask')
            if type(step) is not int or not 0<=step<=4 or type(mask) is not int or not 0<=mask<=15:raise world.SmokeError('COMBO_STAGE_INVALID')
            self.failure_diagnostics={'combo':{k:raw[k] for k in raw if k.startswith('combat_') and type(raw[k]) in (int,bool)}}
            record_touch_sample(samples,raw,round((time.monotonic()-started)*1000))
            self.failure_diagnostics['touch_samples']=samples
            self.failure_diagnostics['combo'].update({k:raw.get(k) for k in ('target_selected','target_server_confirmed','walking','movement_packets_sent','movement_message')})
            if injector.poll() is not None and injector.returncode:
                out,err=injector.communicate(timeout=5)
                self.failure_diagnostics['combo']['touch_exit']=injector.returncode
                self.failure_diagnostics['combo']['touch_not_ready']='Not ready' in err
                raise world.SmokeError('COMBO_TOUCH_PROCESS_FAILED')
            if v['state']!='world' or v['combat_dead']:raise world.SmokeError('COMBO_WORLD_LOST')
            # A naturally walking enemy may leave the completed route before
            # the first swing. Follow the game's explicit retry instruction,
            # only while no attack/motion has started; never mask a lost hit.
            if (injector.poll()==0 and approach_retries<2 and not v['combat_starts'] and not v['combat_attacks_queued'] and
                    not v['combat_approaching'] and not v['walking'] and raw.get('movement_message')=='El enemigo se ha movido; pulsa Atacar otra vez'):
                injector.communicate(timeout=5);injector=self.start_combo_touch(x,y);self.injector=injector
                approach_retries+=1;deadline=time.monotonic()+18
            frame=raw.get('animation_frame',0)
            # A synchronous screenshot can block ADB through the whole link
            # window. Keep sampling until the required held input is recorded.
            # A group of boars can kill the starter during a blocking ADB
            # screenshot. Observe all frames via the masks and capture at end.
            if (not self.species and step and step not in captured and frame>=1 and raw.get('weapon_frame')==frame
                    and (not self.hold or observed_hold(samples))):
                self.capture_npc('combo-golpe-'+str(step));captured.add(step)
            if self.encounter_complete(raw,v,mask) and not (self.hold and raw.get('touch_attack_held')):break
            time.sleep(.025)
        else:raise world.SmokeError(incomplete_reason(raw,v,mask))
        self.capture_npc('combo-despues')
        out,err=injector.communicate(timeout=20)
        if injector.returncode:raise world.SmokeError('COMBO_TOUCH_PROCESS_FAILED')
        touch_result=json.loads(out.strip())
        if raw.get('combat_combo_render_mask',0)&3!=3 or raw.get('combat_combo_sync_mask',0)&3!=3 or mask&3!=3 or not input_verified(raw,samples,touch_result,self.hold):raise world.SmokeError('COMBO_RENDER_OR_BUFFER_MISSING')
        result=world.safe_target_state(raw);result.update(animation_verified=selected['animation_verified'],actor_test=selected['actor_test'],target_test=selected['target_test'])
        t=dict(linked_input_verified=True,original_clips_rendered=[n+1 for n in range(4) if raw['combat_combo_render_mask']&(1<<n)],stage_mask=mask,
               render_mask=raw['combat_combo_render_mask'],sync_mask=raw['combat_combo_sync_mask'],accepted_buffered_inputs=raw['combat_combo_inputs'],
               attacks_sent=v['combat_attacks_sent'],motions_sent=raw['combat_combo_motions_sent'],target_damage_packets=v['combat_target_damage_packets'],
               selected_contacts=raw.get('combat_selected_contacts'),other_contacts=raw.get('combat_other_contacts'),
               enemy_deaths=v['combat_enemy_deaths'],initial_hp=before['target_hp_percent'],final_hp=v['target_hp_percent'] if v['target_hp_known'] else None,
               weapon_body_synchronized=True,reentry_verified=False,real_touch_events=touch_result,touch_samples=samples,target_invalidated=not v['target_selected'],approach_retries=approach_retries)
        result['combat_test']=t;result['combo_test']=t;self.failure_diagnostics={};return result

if __name__=='__main__':
    if '--boar-combo' in sys.argv:
        # Keep the vendor and the ordinary starting equipment. Only move the
        # fresh combat character to the audited wild boar area.
        from expanded_actors_live_smoke import CASES
        sys.argv.remove('--boar-combo')
        x,y,key=CASES['boar']['enemy']
        ComboPhone.species=key
        world.ACTOR_FIXTURES['enemy_dog'].update(x=x,y=y,model_keys=(key,),movement_wait_seconds=2)
    if '--hold-combo' in sys.argv:
        sys.argv.remove('--hold-combo')
        ComboPhone.hold=True
    TOUCHES=build_touch()
    world.PhoneWorld=ComboPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
