"""Real shore/camera/wave observation after the complete owned LAN regression."""
import math,sys,time
import trees_live_smoke as trees
from water_assets import ROOT,files,sha
world=trees.world;sky=trees.sky;offensive=trees.offensive

def water_state(raw,drawn=False):
    m,_=files();keys=('water_ready','water_map','water_manifest_sha256','water_cells','water_patches','water_vertices','water_visible','water_culled','water_frames','water_draws','water_near_draws','water_far_draws','water_fog_draws','water_frame','water_frame_mask','water_frame_changes','water_wave_height','water_wave_transitions','water_geometry_bytes','water_texture_bytes','water_uploads','water_evictions','water_revision','water_anisotropy')
    if raw.get('water_ready') is not True or raw.get('water_map')!='metin2_map_a1' or raw.get('water_manifest_sha256')!=sha(ROOT/'manifest.json'):raise world.SmokeError('ORIGINAL_WATER_CATALOG_MISSING')
    for k in keys[3:]:
        v=raw.get(k)
        if k in ('water_wave_height','water_anisotropy'):
            if type(v) not in (int,float) or not math.isfinite(v):raise world.SmokeError('WATER_FLOAT_INVALID')
        elif type(v) is not int or not 0<=v<2000000000:raise world.SmokeError('WATER_COUNTER_INVALID_'+k)
    scene=world.safe_scene_state(raw);cells=[m['maps']['metin2_map_a1']['cells']['%03d%03d'%(r['x'],r['y'])] for r in scene['scene_loaded_cells']]
    if raw['water_cells']!=scene['scene_cells'] or raw['water_revision']!=scene['scene_revision'] or raw['water_vertices']!=sum(c['vertices'] for c in cells) or raw['water_patches']!=sum(c['patches'] for c in cells):raise world.SmokeError('WATER_STREAM_WINDOW_MISMATCH')
    if raw['water_geometry_bytes']!=raw['water_vertices']*16 or raw['water_texture_bytes']!=10485720 or raw['water_geometry_bytes']+raw['water_texture_bytes']>32*1024*1024:raise world.SmokeError('WATER_GPU_BUDGET_INVALID')
    if raw['water_visible']+raw['water_culled']!=raw['water_patches'] or raw['water_draws']!=raw['water_near_draws']+raw['water_far_draws'] or raw['water_draws']!=raw['water_fog_draws']:raise world.SmokeError('WATER_DRAW_ACCOUNTING_INVALID')
    if raw['water_frame']>=30 or raw['water_frame_mask']>=1<<30 or not -15<=raw['water_wave_height']<=0 or not 1<=raw['water_anisotropy']<=4 or raw['water_frames']<=0:raise world.SmokeError('WATER_CLOCK_OR_FILTER_INVALID')
    if drawn and (raw['water_visible']<=0 or raw['water_near_draws']<=0):raise world.SmokeError('ORIGINAL_SHORE_NOT_DRAWN')
    return {k:raw[k] for k in keys}

class WaterAccount(offensive.SpinAccount):
    fixture_skill_groups={'npc_vendor':1,'enemy_dog':1,'water_bank':1}

class WaterPhone(trees.TreePhone):
    def exercise_target(self,initial,fixture,timeout):
        result=super().exercise_target(initial,fixture,timeout)
        result['world_water_test']=dict(original_catalog_verified=True,gpu_budget_verified=True,stream_window_verified=True,initial=water_state(self.state('world-state.json')))
        return result
    def exercise_water(self,result,fixture,timeout):
        raw=self.state('world-state.json');first=water_state(raw);fixed={k:raw[k] for k in ('local_x','local_y','movement_packets_sent','stop_packets_sent')}
        width,height=self.state()['surface'];remote='/data/local/tmp/m2-water-camera.jar';self.command(['push',str(sky.INJECTOR),remote])
        def observe():
            r=self.state('world-state.json');s=water_state(r)
            if any(r[k]!=v for k,v in fixed.items()) or r['walking'] or r['predicted_distance']:raise world.SmokeError('WATER_CAMERA_MOVED_PLAYER')
            self.failure_diagnostics={'water':s,'camera':{k:r.get(k) for k in ('camera_yaw','camera_pitch','camera_distance')},'position':fixed}
            return r,s
        def gesture(kind,values):
            self.require_visible();revision=self.state('world-state.json')['camera_revision'];xy=[round(v*(width if i%2==0 else height)) for i,v in enumerate(values)]
            self.command(['shell','CLASSPATH='+remote,'app_process','/system/bin','CameraGesture',kind,*map(str,xy)])
            end=time.monotonic()+5
            while time.monotonic()<end:
                r,s=observe()
                if r['camera_revision']>revision and not r['camera_gesture_active']:return r,s
                time.sleep(.1)
            raise world.SmokeError('WATER_CAMERA_GESTURE_TIMEOUT')
        try:
            # Face the nearby surveyed surface, rather than accepting a patch
            # barely intersecting the bottom edge of the camera frustum.
            dx=fixture['water_x']-(fixture['x']-409600);dy=(fixture['y']-896000)-fixture['water_y'];wanted=math.degrees(math.atan2(-dx,dy))%360
            for _ in range(4):
                r,_=observe();delta=(wanted-r['camera_yaw']+180)%360-180
                if abs(delta)<1:break
                pixels=max(-65,min(65,delta))/180*min(width,height)
                gesture('drag',[.45,.50,.45+pixels/width,.50])
            r,_=observe();pixels=(25-r['camera_pitch'])/90*min(width,height)
            if abs(pixels)>2:gesture('drag',[.48,.52,.48,.52+pixels/height])
            samples=[];visible=None
            for i in range(9):
                r,s=observe() if i==0 else gesture('drag',[.40,.48,.60,.48]);samples.append(dict(yaw=r['camera_yaw'],**s))
                if s['water_visible'] and s['water_near_draws']:
                    visible=s;self.fast_capture('agua-orilla');break
            if visible is None:raise world.SmokeError('VISIBLE_SHORE_NOT_OBSERVED')
            deadline=time.monotonic()+12;heights=[]
            while time.monotonic()<deadline:
                r,s=observe();heights.append(s['water_wave_height'])
                if s['water_frame_mask']==(1<<30)-1 and s['water_wave_transitions']>=2 and max(heights)-min(heights)>.5:break
                time.sleep(.035)
            else:raise world.SmokeError('WATER_FULL_TEXTURE_LOOP_OR_WAVE_NOT_OBSERVED')
            self.fast_capture('agua-animada');before=r['camera_distance'];r,zoom=gesture('pinch',[.43,.53,.57,.53,.33,.53,.67,.53]);self.fast_capture('agua-zoom')
            if r['camera_distance']>=before*.8:raise world.SmokeError('WATER_PINCH_NOT_OBSERVED')
            water_state(r,drawn=True)
            result['world_water_test']=dict(original_catalog_verified=True,gpu_budget_verified=True,stream_window_verified=True,real_touchscreen_events=True,shore_drawn=True,full_texture_loop_verified=True,vertical_wave_verified=True,zoom_verified=True,water_visible_after_zoom=True,no_character_movement=True,initial=first,visible=visible,animated=s,final=zoom,height_samples=heights,samples=samples,final_camera={k:r[k] for k in ('camera_yaw','camera_pitch','camera_distance')})
            return result
        finally:self.command(['shell','rm','-f',remote])

if __name__=='__main__':
    manifest,_=files();sky.INJECTOR=sky.build_injector()
    if '--recover' not in sys.argv:offensive.verify_rules()
    world.ACTOR_FIXTURES['enemy_dog'].update(x=455100,y=948400);world.ACTOR_FIXTURES['water_bank']=manifest['qa_bank'];world.TemporaryWorldAccount=WaterAccount;world.PhoneWorld=WaterPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--verify-water','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
