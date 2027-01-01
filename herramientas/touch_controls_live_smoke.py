"""Original-art joystick/action UI with real multi-finger Android events.

Owned ordinary fixtures only; positions audited before first selection. The
existing helper confirms movement through a fresh server MAIN and deletes the
temporary players through the normal protocol before removing their caches.
"""
import json,math,subprocess,sys,time,zipfile
import combo_live_smoke as combo
world=combo.world;npc=combo.npc;battle=combo.battle
from build import PROJECT,sdk_directory,run,executable

FLAGS=('stick_held','stick_driving','touch_attack_pending')
COUNTS=('stick_gestures','stick_steps','stick_blocks','touch_attack_clicks','touch_target_clicks','touch_invalid_sequences')
def controls(raw):
    out={}
    for k in FLAGS:
        if type(raw.get(k)) is not bool:raise world.SmokeError('TOUCH_FLAG_INVALID')
        out[k]=raw[k]
    for k in COUNTS:
        if type(raw.get(k)) is not int or not 0<=raw[k]<=10000000:raise world.SmokeError('TOUCH_COUNTER_INVALID')
        out[k]=raw[k]
    for k in ('stick_distance',):
        v=raw.get(k)
        if type(v) not in (int,float) or not math.isfinite(v) or not 0<=v<=1e12:raise world.SmokeError('TOUCH_DISTANCE_INVALID')
        out[k]=v
    axis=raw.get('stick_axis')
    if not isinstance(axis,list) or len(axis)!=2 or any(type(v) not in (int,float) or not math.isfinite(v) for v in axis) or math.hypot(*axis)>1.001:
        raise world.SmokeError('TOUCH_AXIS_INVALID')
    out['stick_axis']=axis;return out

def build_injector():
    sys.stdout.reconfigure(encoding='utf-8');sys.stderr.reconfigure(encoding='utf-8')
    sdk=sdk_directory(None);folder=PROJECT/'build/touch-controls-qa';classes=folder/'classes';classes.mkdir(parents=True,exist_ok=True);platform=sdk/'platforms/android-34/android.jar'
    run([executable('javac'),'--release','8','-cp',platform,'-d',classes,PROJECT/'herramientas/android_qa/TouchControlsGesture.java'],folder/'javac.log')
    compiled=folder/'classes.jar'
    with zipfile.ZipFile(compiled,'w') as z:
        for p in classes.rglob('*.class'):z.write(p,p.relative_to(classes).as_posix())
    dex=folder/'dex';dex.mkdir(exist_ok=True)
    run([executable('java'),'-Xmx256m','-cp',sdk/'build-tools/36.1.0/lib/d8.jar','com.android.tools.r8.D8','--lib',platform,'--min-api','26','--output',dex,compiled],folder/'dex.log')
    output=folder/'touches.jar'
    with zipfile.ZipFile(output,'w') as z:z.write(dex/'classes.dex','classes.dex')
    return output

def acquired_on_contact(event,raw):
    before=event.get('requests_before_press')
    return (event.get('unselected_at_press') is True and event.get('acquired_after_contact') is True
            and type(before) is int and before>=0 and raw['target_requests']>before
            and raw['combat_target_damage_packets']>0)


class TouchPhone(combo.ComboPhone):
    assisted=False
    def push_injector(self):self.command(['push',str(INJECTOR),'/data/local/tmp/m2-touch-controls.jar'])
    def start_mode(self,mode):
        self.push_injector()
        return subprocess.Popen([str(self.adb),'-s',self.serial,'shell','CLASSPATH=/data/local/tmp/m2-touch-controls.jar','app_process','/system/bin','TouchControlsGesture',mode],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
    def start_combo_touch(self,x,y):
        before=self.state('world-state.json');self.tap('touch_target');deadline=time.monotonic()+6
        while time.monotonic()<deadline:
            raw=self.state('world-state.json')
            if raw.get('touch_target_clicks',0)>before.get('touch_target_clicks',0) and raw.get('target_requests',0)>before.get('target_requests',0) and raw.get('target_server_confirmed') and raw.get('target_hp_known'):break
            time.sleep(.1)
        else:raise world.SmokeError('TOUCH_TARGET_CYCLE_NOT_CONFIRMED')
        self.target_cycle_verified=True
        if self.assisted:
            return self.start_mode('assisted')
        return self.start_mode('combat')
    def capture_npc(self,name):
        if name=='combate-reentrada':
            raw=self.state('world-state.json');v=controls(raw)
            if any(v[k] for k in FLAGS+COUNTS) or v['stick_distance'] or v['stick_axis']!=[0,0]:raise world.SmokeError('TOUCH_REENTRY_NOT_CLEARED')
            name='touch-reentrada'
        return super().capture_npc(name)
    def gesture(self,mode,capture=None):
        process=self.start_mode(mode);self.injector=process;captured=False;deadline=time.monotonic()+25
        while process.poll() is None and time.monotonic()<deadline:
            raw=self.state('world-state.json');v=controls(raw);self.failure_diagnostics={'controls':dict(v,state=raw.get('state'),message=raw.get('movement_message'))}
            if raw.get('state')!='world':raise world.SmokeError('TOUCH_WORLD_LOST')
            if capture and v['stick_held'] and v['stick_driving'] and not captured:self.capture_npc(capture);captured=True
            time.sleep(.04)
        try:out,err=process.communicate(timeout=5)
        except subprocess.TimeoutExpired:process.kill();process.communicate(timeout=5);raise world.SmokeError('TOUCH_INJECTOR_TIMEOUT')
        if process.returncode:raise world.SmokeError('TOUCH_INJECTOR_FAILED')
        try:return json.loads(out.strip())
        except ValueError:raise world.SmokeError('TOUCH_INJECTOR_RESULT_INVALID') from None
    def exercise_target(self,initial,fixture,timeout):
        if fixture['expected_kind']=='enemy':
            selected=super().exercise_target(initial,fixture,timeout);raw=self.state('world-state.json');v=controls(raw);event=selected['combo_test']['real_touch_events']
            if any(event.get(k) is not True for k in ('simultaneous_stick_attack','stick_moved','released')) or v['touch_attack_clicks']<2 or v['touch_invalid_sequences']:
                raise world.SmokeError('TOUCH_SIMULTANEOUS_COMBAT_NOT_VERIFIED')
            auto=not self.assisted and acquired_on_contact(event,raw)
            if not self.assisted and not auto:raise world.SmokeError('TOUCH_AUTOTARGET_NOT_CONFIRMED')
            if self.assisted and not event.get('assisted'):raise world.SmokeError('TOUCH_ASSISTED_NOT_VERIFIED')
            selected['touch_combat_test']=dict(simultaneous_stick_attack=True,joystick_movement_observed=True,release_stopped=True,target_cycle_verified=self.target_cycle_verified,automatic_target_verified=auto,assisted_with_target=self.assisted,**v)
            self.capture_npc('touch-combate');return selected
        selected=npc.NpcPhone.exercise_target(self,initial,fixture,timeout);before=self.state('world-state.json');self.capture_npc('touch-antes')
        moved=self.gesture('move-camera','touch-mover');time.sleep(.35);raw=self.state('world-state.json');v=controls(raw)
        if any(moved.get(k) is not True for k in ('orbit_while_stick','pinch_while_stick','release_stopped')) or v['stick_distance']<100 or raw['movement_packets_sent']<before['movement_packets_sent']+2:
            raise world.SmokeError('TOUCH_MOVEMENT_OR_CAMERA_NOT_VERIFIED')
        stopped=(raw['local_x'],raw['local_y']);time.sleep(.4);raw=self.state('world-state.json')
        if raw['walking'] or any(abs(raw['local_'+axis]-stopped[i])>3 for i,axis in enumerate(('x','y'))):raise world.SmokeError('TOUCH_RELEASE_DRIFT')
        modal=self.gesture('modal')
        if modal.get('modal_stopped') is not True:raise world.SmokeError('TOUCH_MODAL_DID_NOT_STOP')
        self.capture_npc('touch-inventario');self.tap('inventory_close');time.sleep(.3);raw=self.state('world-state.json');v=controls(raw)
        if raw.get('inventory_open'):raise world.SmokeError('TOUCH_MODAL_CLOSE_FAILED')
        if v['stick_held'] or v['stick_driving'] or raw['walking'] or v['touch_invalid_sequences']:raise world.SmokeError('TOUCH_CANCEL_NOT_CLEARED')
        tested=dict(real_touchscreen_events=True,multitouch_camera_verified=True,stick_movement_verified=True,release_without_drift=True,modal_cancellation_verified=True,
                    start_x=before['local_x'],start_y=before['local_y'],final_x=raw['local_x'],final_y=raw['local_y'],
                    move_packets=raw['movement_packets_sent']-before['movement_packets_sent'],stop_packets=raw['stop_packets_sent']-before['stop_packets_sent'],
                    camera_drags=raw['camera_drags'],camera_pinches=raw['camera_pinches'],fresh_server_position_verified=False,**v)
        result=world.safe_target_state(raw);result.update(animation_verified=selected['animation_verified'],actor_test=selected['actor_test'],target_test=selected['target_test'],npc_test=selected['npc_test'],touch_controls_test=tested)
        result['npc_test'].update(expected_x=raw['local_x'],expected_y=raw['local_y']);self.capture_npc('touch-despues');self.failure_diagnostics={};return result
    def clear_target(self,result,timeout):
        if 'touch_controls_test' in result and not self.state('world-state.json').get('target_selected'):
            result['target_test']['deselection_verified']=True;return
        return super().clear_target(result,timeout)
    def enter_world(self,account,timeout):
        result=super().enter_world(account,timeout)
        if 'touch_controls_test' in result:
            result['touch_controls_test']['fresh_server_position_verified']=result['npc_test'].get('server_position_verified') is True
            (PROJECT/'build/telefono/world-state-npc.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
        return result

if __name__=='__main__':
    world.ACTOR_FIXTURES['enemy_dog'].update(x=455100,y=948400)
    if '--qa-folder' in sys.argv:
        import re
        index=sys.argv.index('--qa-folder')
        if index+1>=len(sys.argv) or not re.fullmatch('qa[0-9]+[a-z]?',sys.argv[index+1]):
            raise SystemExit('Carpeta de pruebas incorrecta.')
        TouchPhone.qa_apk=PROJECT/'build'/sys.argv[index+1]/'Metin2-Base-Android.apk'
        del sys.argv[index:index+2]
    if '--assisted' in sys.argv:
        TouchPhone.assisted=True
        sys.argv.remove('--assisted')
    INJECTOR=build_injector();world.PhoneWorld=TouchPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    try:raise SystemExit(world.main())
    finally:
        device=['-s',sys.argv[sys.argv.index('--serial')+1]] if '--serial' in sys.argv else []
        subprocess.run([str(sdk_directory(None)/'platform-tools/adb.exe'),*device,'shell','rm','-f','/data/local/tmp/m2-touch-controls.jar'],capture_output=True,timeout=20)
