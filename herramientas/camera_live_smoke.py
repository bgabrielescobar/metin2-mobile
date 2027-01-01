"""Real touchscreen camera gestures during the existing two disposable-world tests."""
import json,math,subprocess,sys,time,zipfile
from pathlib import Path
import world_live_smoke as world
from build import PROJECT,run,sdk_directory,executable

def build_injector():
    sys.stdout.reconfigure(encoding='utf-8');sys.stderr.reconfigure(encoding='utf-8')
    sdk=sdk_directory(None);folder=PROJECT/'build/camera-qa';classes=folder/'classes';classes.mkdir(parents=True,exist_ok=True)
    platform=sdk/'platforms/android-34/android.jar'
    run([executable('javac'),'--release','8','-cp',platform,'-d',classes,PROJECT/'herramientas/android_qa/CameraGesture.java'],folder/'javac.log')
    compiled=folder/'classes.jar'
    with zipfile.ZipFile(compiled,'w') as package:
        for path in classes.rglob('*.class'):package.write(path,path.relative_to(classes).as_posix())
    dex=folder/'dex';dex.mkdir(exist_ok=True)
    run([executable('java'),'-Xmx256m','-cp',sdk/'build-tools/36.1.0/lib/d8.jar','com.android.tools.r8.D8','--lib',platform,'--min-api','26','--output',dex,compiled],folder/'dex.log')
    output=folder/'gestures.jar'
    with zipfile.ZipFile(output,'w') as package:package.write(dex/'classes.dex','classes.dex')
    return output

def camera_state(value):
    result={}
    for key,low,high in (('camera_distance',600,6000),('camera_yaw',0,360),('camera_pitch',5,75)):
        number=value.get(key)
        if type(number) not in (int,float) or not math.isfinite(number) or not low<=number<=high:raise world.SmokeError('ANDROID_CAMERA_POSE_INVALID')
        result[key]=number
    for key in ('camera_revision','camera_drags','camera_pinches'):
        number=value.get(key)
        if type(number) is not int or not 0<=number<=10000000:raise world.SmokeError('ANDROID_CAMERA_COUNTER_INVALID')
        result[key]=number
    if type(value.get('camera_gesture_active')) is not bool:raise world.SmokeError('ANDROID_CAMERA_GESTURE_INVALID')
    result['camera_gesture_active']=value['camera_gesture_active'];return result

class CameraPhone(world.PhoneWorld):
    def exercise_target(self,initial,fixture,timeout):
        selected=super().exercise_target(initial,fixture,timeout)
        before=camera_state(self.state('world-state.json'))
        surface=self.state()['surface'];width,height=surface
        self.command(['push',str(INJECTOR),'/data/local/tmp/m2-camera-gestures.jar'])
        def capture(stage):
            image=subprocess.run([str(self.adb),'-s',self.serial,'exec-out','screencap','-p'],capture_output=True,timeout=20,check=True).stdout
            if not image.startswith(b'\x89PNG\r\n\x1a\n'):raise world.SmokeError('ANDROID_CAMERA_CAPTURE_FAILED')
            (PROJECT/'build/telefono'/('camara-'+stage+'-'+fixture['suffix']+'.png')).write_bytes(image)
        def gesture(kind,normalized):
            self.require_visible()
            xy=[round(v*(width if i%2==0 else height)) for i,v in enumerate(normalized)]
            self.command(['shell','CLASSPATH=/data/local/tmp/m2-camera-gestures.jar','app_process','/system/bin','CameraGesture',kind,*map(str,xy)])
            deadline=time.monotonic()+5
            while time.monotonic()<deadline:
                raw=self.state('world-state.json');current=camera_state(raw)
                self.target_session_unchanged(raw,selected)
                if current['camera_revision']>before['camera_revision'] and not current['camera_gesture_active']:return raw,current
                time.sleep(.1)
            raise world.SmokeError('ANDROID_CAMERA_GESTURE_TIMEOUT')
        raw,drag=gesture('drag',[.48,.62,.60,.68])
        if drag['camera_drags']<=before['camera_drags'] or abs(drag['camera_yaw']-before['camera_yaw'])<5:raise world.SmokeError('ANDROID_CAMERA_ORBIT_NOT_CONFIRMED')
        capture('giro')
        before=drag
        raw,closer=gesture('pinch',[.45,.64,.55,.64,.36,.64,.64,.64])
        if closer['camera_pinches']<=drag['camera_pinches'] or closer['camera_distance']>=drag['camera_distance']*.8:raise world.SmokeError('ANDROID_CAMERA_ZOOM_IN_NOT_CONFIRMED')
        capture('zoom')
        before=closer
        raw,farther=gesture('pinch',[.36,.64,.64,.64,.45,.64,.55,.64])
        if farther['camera_pinches']<=closer['camera_pinches'] or farther['camera_distance']<=closer['camera_distance']*1.2:raise world.SmokeError('ANDROID_CAMERA_ZOOM_OUT_NOT_CONFIRMED')
        capture('alejar')
        result=world.safe_target_state(raw)
        result.update(animation_verified=selected['animation_verified'],actor_test=selected['actor_test'],target_test=selected['target_test'])
        result.update(farther)
        result['camera_test']=dict(real_touchscreen_events=True,orbit_verified=True,zoom_in_verified=True,zoom_out_verified=True,
            gesture_release_verified=not farther['camera_gesture_active'],player_movement_sent=False,
            initial=drag,zoom_in=closer,zoom_out=farther)
        return result

if __name__=='__main__':
    INJECTOR=build_injector();world.PhoneWorld=CameraPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    try:raise SystemExit(world.main())
    finally:
        # The app-only marker and temporary accounts are cleaned by world.main.
        import subprocess
        subprocess.run([str(sdk_directory(None)/'platform-tools/adb.exe'),'shell','rm','-f','/data/local/tmp/m2-camera-gestures.jar'],capture_output=True,timeout=15)
