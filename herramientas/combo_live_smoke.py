"""Real linked sword hits against ordinary enemies, on owned QA characters."""
import json,math,re,sys,time,subprocess,zipfile
import battle_live_smoke as battle
from build import PROJECT,run,sdk_directory,executable
world=battle.world;inv=battle.inv;npc=battle.npc

def completed(raw,v,mask):
    ended=not raw.get('combat_active') and (mask==15 or not v['target_selected'] or v['combat_enemy_deaths']>0)
    return ended and v['combat_attacks_sent']>=2 and raw.get('combat_combo_motions_sent')==v['combat_attacks_sent'] and v['combat_target_damage_packets']>=1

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

class ComboPhone(battle.BattlePhone):
    def close(self):
        result=super().close()
        p=getattr(self,'injector',None)
        if p is not None:
            try:p.communicate(timeout=20)
            except subprocess.TimeoutExpired:p.kill();p.communicate(timeout=5)
        return result
    def capture_npc(self,name):
        return super().capture_npc(name.replace('combate-','combo-'))
    def attack_point(self,geometry):
        x,y,w,h=geometry['world_attack'];sw,sh=geometry['surface']
        if any(type(v) not in (int,float) or not math.isfinite(v) for v in (x,y,w,h,sw,sh)) or min(w,h,sw,sh)<=0 or x<0 or y<0 or x+w>sw+1 or y+h>sh+1:raise world.SmokeError('COMBO_TOUCH_INVALID')
        return round(x+w/2),round(y+h/2)
    def start_combo_touch(self,x,y):
        self.command(['push',str(TOUCHES),'/data/local/tmp/m2-combo-touches.jar'])
        return subprocess.Popen([str(self.adb),'-s',self.serial,'shell','CLASSPATH=/data/local/tmp/m2-combo-touches.jar','app_process','/system/bin','ComboTouch',str(x),str(y)],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
    def exercise_target(self,initial,fixture,timeout):
        if fixture['expected_kind']=='npc':return npc.NpcPhone.exercise_target(self,initial,fixture,timeout)
        selected=battle.BASE_WORLD_PHONE.exercise_target(self,initial,fixture,timeout)
        ready=self.wait_inventory(lambda v:v['inventory_ready'] and not v['inventory_action_pending'],'COMBO_INVENTORY_NOT_READY')
        self.tap('world_inventory');self.click_cell(self.item(ready,50187)['cell']);self.tap('inventory_action_0')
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
        # Enemies keep walking while the chest/equipment windows are open.
        # Re-select through the normal touch UI if that actor left the view.
        if not raw.get('target_selected') or not raw.get('target_server_confirmed'):
            selected=battle.BASE_WORLD_PHONE.exercise_target(self,initial,fixture,timeout)
            raw=self.state('world-state.json')
        before=battle.combat(raw);self.capture_npc('combo-antes')
        x,y=self.attack_point(self.state())
        injector=self.start_combo_touch(x,y)
        self.injector=injector
        deadline=time.monotonic()+18;queued=set();captured=set();approach_retries=0
        while time.monotonic()<deadline:
            raw=self.state('world-state.json');v=battle.combat(raw)
            step=raw.get('combat_combo_step');mask=raw.get('combat_combo_stage_mask')
            if type(step) is not int or not 0<=step<=4 or type(mask) is not int or not 0<=mask<=15:raise world.SmokeError('COMBO_STAGE_INVALID')
            self.failure_diagnostics={'combo':{k:raw[k] for k in raw if k.startswith('combat_') and type(raw[k]) in (int,bool)}}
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
            if step and step not in captured and frame>=1 and raw.get('weapon_frame')==frame:
                self.capture_npc('combo-golpe-'+str(step));captured.add(step)
            if completed(raw,v,mask):break
            time.sleep(.025)
        else:raise world.SmokeError('COMBO_LINKED_DAMAGE_NOT_OBSERVED')
        self.capture_npc('combo-despues')
        out,err=injector.communicate(timeout=20)
        if injector.returncode:raise world.SmokeError('COMBO_TOUCH_PROCESS_FAILED')
        touch_result=json.loads(out.strip())
        if raw.get('combat_combo_render_mask',0)&3!=3 or raw.get('combat_combo_sync_mask',0)&3!=3 or mask&3!=3 or raw['combat_combo_inputs']<1:raise world.SmokeError('COMBO_RENDER_OR_BUFFER_MISSING')
        result=world.safe_target_state(raw);result.update(animation_verified=selected['animation_verified'],actor_test=selected['actor_test'],target_test=selected['target_test'])
        t=dict(linked_input_verified=True,original_clips_rendered=[n+1 for n in range(4) if raw['combat_combo_render_mask']&(1<<n)],stage_mask=mask,
               render_mask=raw['combat_combo_render_mask'],sync_mask=raw['combat_combo_sync_mask'],accepted_buffered_inputs=raw['combat_combo_inputs'],
               attacks_sent=v['combat_attacks_sent'],motions_sent=raw['combat_combo_motions_sent'],target_damage_packets=v['combat_target_damage_packets'],
               enemy_deaths=v['combat_enemy_deaths'],initial_hp=before['target_hp_percent'],final_hp=v['target_hp_percent'] if v['target_hp_known'] else None,
               weapon_body_synchronized=True,reentry_verified=False,real_touch_events=touch_result,target_invalidated=not v['target_selected'],approach_retries=approach_retries)
        result['combat_test']=t;result['combo_test']=t;self.failure_diagnostics={};return result

if __name__=='__main__':
    TOUCHES=build_touch()
    world.PhoneWorld=ComboPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    try:raise SystemExit(world.main())
    finally:subprocess.run([str(sdk_directory(None)/'platform-tools/adb.exe'),'shell','rm','-f','/data/local/tmp/m2-combo-touches.jar'],capture_output=True,timeout=20)
