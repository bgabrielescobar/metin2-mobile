"""Observe original sky/clouds under real orbit and pinch on owned LAN QA."""
import subprocess,sys,time
import mob_combat_live_smoke as mobs
from camera_live_smoke import build_injector,camera_state
world=mobs.world;offensive=mobs.offensive

def sky_state(raw):
    keys=('sky_ready','sky_map','sky_manifest_sha256','sky_draws','cloud_draws','sky_vertices','sky_gpu_bytes','cloud_offset_u','cloud_offset_v')
    if raw.get('sky_ready') is not True or raw.get('sky_map')!=raw.get('map_name') or raw.get('sky_vertices')!=138 or not 0<raw.get('sky_gpu_bytes',0)<2*1024*1024 or raw.get('sky_draws',0)<=0 or raw.get('cloud_draws')!=raw.get('sky_draws'):raise world.SmokeError('SKY_RENDER_NOT_READY')
    for k in ('cloud_offset_u','cloud_offset_v'):
        v=raw.get(k)
        if type(v) not in (int,float) or not 0<=v<1:raise world.SmokeError('SKY_CLOUD_OFFSET_INVALID')
    return {k:raw[k] for k in keys}

class SkyPhone(mobs.MobPhone):
    def exercise_target(self,initial,fixture,timeout):
        result=super().exercise_target(initial,fixture,timeout)
        if fixture['expected_kind']!='npc':
            result['sky_reentry']=sky_state(self.state('world-state.json'));return result
        raw=self.state('world-state.json');first=sky_state(raw);start=camera_state(raw)
        fixed={k:raw[k] for k in ('local_x','local_y','movement_packets_sent','stop_packets_sent')}
        width,height=self.state()['surface'];remote='/data/local/tmp/m2-camera-gestures.jar'
        self.command(['push',str(INJECTOR),remote])
        self.fast_capture('cielo-inicial')
        def gesture(kind,values):
            self.require_visible();before=camera_state(self.state('world-state.json'))
            xy=[round(v*(width if i%2==0 else height)) for i,v in enumerate(values)]
            self.command(['shell','CLASSPATH='+remote,'app_process','/system/bin','CameraGesture',kind,*map(str,xy)])
            deadline=time.monotonic()+6
            while time.monotonic()<deadline:
                raw=self.state('world-state.json');pose=camera_state(raw);s=sky_state(raw)
                if any(raw[k]!=v for k,v in fixed.items()):raise world.SmokeError('SKY_CAMERA_MOVED_CHARACTER')
                if pose['camera_revision']>before['camera_revision'] and not pose['camera_gesture_active']:return pose,s
                time.sleep(.1)
            raise world.SmokeError('SKY_CAMERA_GESTURE_TIMEOUT')
        try:
            horizon,hs=gesture('drag',[.50,.72,.50,.19])
            if horizon['camera_pitch']>6:
                self.failure_diagnostics={'sky_horizon':horizon,'camera_before':start,'sky':hs}
                raise world.SmokeError('SKY_HORIZON_NOT_EXPOSED')
            self.fast_capture('cielo-horizonte')
            orbit,os=gesture('drag',[.45,.55,.61,.55])
            if abs(orbit['camera_yaw']-horizon['camera_yaw'])<10:raise world.SmokeError('SKY_ORBIT_NOT_OBSERVED')
            self.fast_capture('cielo-giro')
            zoom,zs=gesture('pinch',[.43,.53,.57,.53,.33,.53,.67,.53])
            if zoom['camera_distance']>=orbit['camera_distance']*.8:raise world.SmokeError('SKY_PINCH_NOT_OBSERVED')
            self.fast_capture('cielo-zoom')
            if zs['cloud_draws']<=first['cloud_draws'] or zs['cloud_offset_u']==first['cloud_offset_u']:raise world.SmokeError('SKY_CLOUDS_NOT_ADVANCING')
            result['sky_test']=dict(real_touchscreen_events=True,horizon_exposed=True,orbit_verified=True,zoom_verified=True,no_character_movement=True,cloud_motion_verified=True,
                initial=first,initial_camera=start,horizon_camera=horizon,orbit_camera=orbit,zoom_camera=zoom,final=zs)
            return result
        finally:self.command(['shell','rm','-f',remote])

if __name__=='__main__':
    INJECTOR=build_injector()
    if '--recover' not in sys.argv:offensive.verify_rules()
    world.ACTOR_FIXTURES['enemy_dog'].update(x=455100,y=948400);world.TemporaryWorldAccount=offensive.SpinAccount;world.PhoneWorld=SkyPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
