"""Physical fixed-camera evidence for original SpeedTree GPU wind on Android."""
import json
import math
import shutil
import subprocess
import sys
import time

import trees_live_smoke as trees

world=trees.world


def displacement(sample):
    return math.dist(sample['trees_wind_probe_rest'],sample['trees_wind_probe_current'])


class WindPhone(world.PhoneWorld):
    def capture(self,name):
        data=subprocess.run([str(self.adb),'-s',self.serial,'exec-out','screencap','-p'],capture_output=True,timeout=20,check=True).stdout
        if not data.startswith(b'\x89PNG\r\n\x1a\n'):raise world.SmokeError('WIND_CAPTURE_INVALID')
        folder=world.PROJECT/'build/telefono';folder.mkdir(parents=True,exist_ok=True)
        target=folder/('viento-'+name+'.png');target.write_bytes(data)
        return str(target.relative_to(world.PROJECT))

    def exercise_target(self,initial,fixture,timeout):
        result=super().exercise_target(initial,fixture,timeout)
        if fixture['expected_kind']!='npc':return result
        self.require_visible();raw=self.state('world-state.json')
        fixed={k:raw[k] for k in ('local_x','local_y','movement_packets_sent','stop_packets_sent')}
        width,height=self.state()['surface'];remote='/data/local/tmp/m2-wind-camera.jar';self.command(['push',str(INJECTOR),remote])
        def gesture(kind,values):
            self.require_visible();revision=self.state('world-state.json')['camera_revision']
            xy=[round(v*(width if i%2==0 else height)) for i,v in enumerate(values)]
            self.command(['shell','CLASSPATH='+remote,'app_process','/system/bin','CameraGesture',kind,*map(str,xy)])
            deadline=time.monotonic()+5
            while time.monotonic()<deadline:
                current=self.state('world-state.json')
                if any(current[k]!=v for k,v in fixed.items()):raise world.SmokeError('WIND_CAMERA_MOVED_PLAYER')
                if current['camera_revision']>revision and not current['camera_gesture_active']:return current,trees.tree_state(current)
                time.sleep(.1)
            raise world.SmokeError('WIND_CAMERA_GESTURE_TIMEOUT')
        try:
            near_raw=None;near=None
            for _ in range(8):
                candidate_raw,candidate=gesture('drag',[.40,.48,.60,.48])
                if candidate['trees_visible']>0 and candidate['trees_leaf_draws']>0 and candidate['trees_shadow_draws']>0 and candidate['trees_lod_instances'][0]>0 and candidate_raw['camera_collision_property']==0:
                    near_raw,near=candidate_raw,candidate;break
            if near is None:raise world.SmokeError('WIND_NEAR_FOREST_NOT_OBSERVED')
            first_capture=self.capture('cerca-a');time.sleep(1.25)
            second_raw=self.state('world-state.json');second=trees.tree_state(second_raw,True);second_capture=self.capture('cerca-b')
            for key in ('camera_revision','camera_yaw','camera_pitch','camera_distance'):
                if second_raw[key]!=near_raw[key]:raise world.SmokeError('WIND_FIXED_CAMERA_CHANGED')
            if any(second_raw[k]!=v for k,v in fixed.items()):raise world.SmokeError('WIND_SAMPLE_MOVED_PLAYER')
            if second['trees_wind_time']<=near['trees_wind_time'] or second['trees_wind_updates']<=near['trees_wind_updates'] or second['trees_wind_changes']<=near['trees_wind_changes'] or second['trees_wind_matrices']==near['trees_wind_matrices'] or second['trees_wind_probe_current']==near['trees_wind_probe_current'] or displacement(second)<.001:
                raise world.SmokeError('WIND_REAL_VERTEX_DISPLACEMENT_NOT_OBSERVED')
            far_raw=near_raw;far=near
            for _ in range(3):
                far_raw,far=gesture('pinch',[.33,.53,.67,.53,.43,.53,.57,.53])
                if sum(far['trees_lod_instances'][1:])>0:break
            if sum(far['trees_lod_instances'][1:])<=0 or far['trees_lod_changes']<=near['trees_lod_changes'] or far['trees_visible']<=0:raise world.SmokeError('WIND_DISTANT_LOD_NOT_OBSERVED')
            self.capture('lejos-a');time.sleep(.6);last_raw=self.state('world-state.json');last=trees.tree_state(last_raw,True);self.capture('lejos-b')
            if last['trees_wind_changes']<=far['trees_wind_changes'] or last['trees_wind_matrices']==far['trees_wind_matrices'] or displacement(last)<.001:raise world.SmokeError('WIND_DISTANT_MATRICES_NOT_UPDATED')
            if any(last_raw[k]!=v for k,v in fixed.items()):raise world.SmokeError('WIND_FAR_SAMPLE_MOVED_PLAYER')
            result['tree_wind_test']=dict(original_gpu_formula=True,wind_strength=.2,weighted_vertices=second['trees_wind_weighted_vertices'],fixed_camera=True,no_character_movement=True,near_lod0=True,distant_lod=True,real_touchscreen_camera=True,near_probe_displacement=displacement(second),far_probe_displacement=displacement(last),captures=[first_capture,second_capture],initial=near,second=second,far=far,final=last)
            return result
        finally:self.command(['shell','rm','-f',remote])


if __name__=='__main__':
    INJECTOR=trees.sky.build_injector();world.PhoneWorld=WindPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    code=world.main();source=world.PROJECT/'build/resultado-world-live-android.json'
    if source.is_file():shutil.copyfile(source,world.PROJECT/'build/resultado-hito38.json')
    raise SystemExit(code)
