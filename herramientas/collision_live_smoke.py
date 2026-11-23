"""Original city collision catalog and real camera obstruction/recovery on Samsung."""
import math,sys,time
import world_objects_live_smoke as objects
from collision_assets import ROOT,files,sha
world=objects.world;sky=objects.sky;offensive=objects.offensive

def collision_state(raw):
    keys=('collision_ready','collision_manifest_sha256','collision_shapes','collision_height_triangles','collision_index_entries','collision_blocks','camera_collision_frames','camera_collision_fraction','camera_collision_property','camera_effective_distance','camera_unobstructed_distance')
    if raw.get('collision_ready') is not True or raw.get('collision_manifest_sha256')!=sha(ROOT/'manifest.json') or raw.get('collision_shapes')!=1334 or raw.get('collision_height_triangles')!=688 or raw.get('collision_index_entries')!=3527:raise world.SmokeError('ORIGINAL_COLLISION_INDEX_MISSING')
    f=raw.get('camera_collision_fraction',-1);effective=raw.get('camera_effective_distance',0);full=raw.get('camera_unobstructed_distance',0)
    if not 0<=f<=1 or not 0<effective<=full or not math.isclose(effective,full*max(.0001,f),rel_tol=.0001,abs_tol=.01):raise world.SmokeError('CAMERA_COLLISION_DISTANCE_INVALID')
    return {k:raw[k] for k in keys}

class CollisionPhone(objects.ObjectPhone):
    def exercise_target(self,initial,fixture,timeout):
        result=super().exercise_target(initial,fixture,timeout);raw=self.state('world-state.json');first=collision_state(raw)
        result['world_collision_test']=dict(original_catalog_verified=True,walkable_heights_loaded=True,initial=first)
        if fixture['expected_kind']!='npc':return result
        fixed={k:raw[k] for k in ('local_x','local_y','movement_packets_sent','stop_packets_sent')}
        width,height=self.state()['surface'];remote='/data/local/tmp/m2-collision-camera.jar';self.command(['push',str(sky.INJECTOR),remote])
        def gesture(kind,values):
            self.require_visible();revision=self.state('world-state.json')['camera_revision'];xy=[round(v*(width if i%2==0 else height)) for i,v in enumerate(values)]
            self.command(['shell','CLASSPATH='+remote,'app_process','/system/bin','CameraGesture',kind,*map(str,xy)])
            deadline=time.monotonic()+5
            while time.monotonic()<deadline:
                r=self.state('world-state.json')
                if any(r[k]!=v for k,v in fixed.items()):raise world.SmokeError('COLLISION_CAMERA_MOVED_PLAYER')
                if r['camera_revision']>revision and not r['camera_gesture_active']:return r,collision_state(r)
                time.sleep(.1)
            raise world.SmokeError('COLLISION_CAMERA_GESTURE_TIMEOUT')
        try:
            raw,state=gesture('pinch',[.33,.53,.67,.53,.45,.53,.55,.53]);samples=[];blocked=None;clear=None
            for _ in range(10):
                raw,state=gesture('drag',[.40,.48,.60,.48]);samples.append(dict(yaw=raw['camera_yaw'],distance=raw['camera_distance'],**state))
                if state['camera_collision_fraction']<.98 and state['camera_collision_property'] and blocked is None:
                    blocked=samples[-1];self.fast_capture('colision-camara')
                elif blocked and state['camera_collision_fraction']==1:clear=samples[-1];break
            if not blocked or not clear:raise world.SmokeError('CAMERA_OBSTRUCTION_OR_RECOVERY_NOT_OBSERVED')
            if blocked['camera_effective_distance']>=blocked['camera_unobstructed_distance'] or blocked['distance']!=clear['distance']:raise world.SmokeError('CAMERA_ZOOM_INTENT_NOT_PRESERVED')
            result['world_collision_test'].update(real_touchscreen_events=True,camera_obstruction_verified=True,camera_recovery_verified=True,no_character_movement=True,requested_zoom_preserved=True,blocked=blocked,recovered=clear,samples=samples,final=collision_state(self.state('world-state.json')))
            return result
        finally:self.command(['shell','rm','-f',remote])
if __name__=='__main__':
    files();sky.INJECTOR=sky.build_injector()
    if '--recover' not in sys.argv:offensive.verify_rules()
    world.ACTOR_FIXTURES['enemy_dog'].update(x=455100,y=948400);world.TemporaryWorldAccount=offensive.SpinAccount;world.PhoneWorld=CollisionPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
