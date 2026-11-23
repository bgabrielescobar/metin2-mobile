"""Original forest draw, camera-facing leaves and complete owned LAN regression."""
import math,sys,time
import collision_live_smoke as collision
from tree_assets import ROOT,files,sha
world=collision.world;sky=collision.sky;offensive=collision.offensive

def tree_state(raw,require_drawn=False):
    keys=('trees_ready','trees_map','trees_manifest_sha256','trees_models','trees_textures','trees_placements','trees_visible','trees_cell_culls','trees_frustum_culls','trees_frames','trees_draws','trees_instances','trees_leaf_draws','trees_shadow_draws','trees_fog_draws','trees_lod_changes','trees_drawn_indices','trees_drawn_triangles','trees_geometry_bytes','trees_texture_bytes','trees_leaf_table_bytes','trees_pose_changes','trees_wind_updates','trees_wind_changes','trees_wind_vertices','trees_wind_weighted_vertices','trees_wind_probe_matrix','trees_collision_ready','trees_collision_shapes','trees_collision_index_entries')
    wind_keys=('trees_wind_strength','trees_wind_time','trees_wind_probe_weight')
    if raw.get('trees_ready') is not True or raw.get('trees_map')!='metin2_map_a1' or raw.get('trees_manifest_sha256')!=sha(ROOT/'manifest.json') or raw.get('trees_models')!=14 or raw.get('trees_textures')!=8 or raw.get('trees_placements')!=368:raise world.SmokeError('ORIGINAL_TREE_CATALOG_MISSING')
    for k in keys[3:]:
        if k=='trees_collision_ready':continue
        if type(raw.get(k)) is not int or not 0<=raw[k]<1000000000:raise world.SmokeError('TREE_COUNTER_INVALID_'+k)
    if raw.get('trees_collision_ready') is not True or raw.get('trees_collision_shapes')!=804 or raw.get('trees_collision_index_entries')!=2481:raise world.SmokeError('ORIGINAL_TREE_COLLISION_MISSING')
    if raw['trees_visible']+raw['trees_cell_culls']+raw['trees_frustum_culls']!=368 or raw['trees_draws']!=raw['trees_fog_draws'] or raw['trees_leaf_draws']>raw['trees_draws'] or raw['trees_shadow_draws']>raw['trees_draws']:raise world.SmokeError('TREE_CULL_OR_MATERIAL_ACCOUNTING_INVALID')
    m,_=files();expected=4096*12+sum(m['models'][str(i)]['vertices']*44+m['models'][str(i)]['indices']*4 for i in m['maps']['metin2_map_a1']['models'])
    if raw['trees_geometry_bytes']!=expected or raw['trees_texture_bytes']!=11184836 or raw['trees_leaf_table_bytes']!=648704 or raw['trees_frames']<=0:raise world.SmokeError('TREE_MEMORY_OR_DRAW_MISSING')
    arrays={n:raw.get(n) for n in ('trees_lod_instances','trees_lod_indices','trees_lod_instance_totals')}
    if any(type(a) is not list or len(a)!=8 or any(type(v) is not int or v<0 for v in a) for a in arrays.values()):raise world.SmokeError('TREE_LOD_COUNTERS_INVALID')
    if sum(arrays['trees_lod_instances'])!=raw['trees_visible'] or sum(arrays['trees_lod_indices'])!=raw['trees_drawn_indices'] or raw['trees_drawn_indices']%3 or raw['trees_drawn_triangles']*3!=raw['trees_drawn_indices'] or any(a<b for a,b in zip(arrays['trees_lod_instance_totals'],arrays['trees_lod_instances'])):raise world.SmokeError('TREE_LOD_ACCOUNTING_INVALID')
    if raw['trees_visible']>0 and raw['trees_drawn_indices']==0:raise world.SmokeError('TREE_LOD_GEOMETRY_NOT_DRAWN')
    if require_drawn and (raw['trees_visible']<=0 or raw['trees_leaf_draws']<=0 or raw['trees_shadow_draws']<=0):raise world.SmokeError('ORIGINAL_FOREST_NOT_DRAWN')
    if any(type(raw.get(k)) not in (int,float) or not math.isfinite(raw[k]) for k in wind_keys) or abs(raw['trees_wind_strength']-.2)>.000001 or raw['trees_wind_time']<0 or not 0<raw['trees_wind_probe_weight']<=1 or raw['trees_wind_probe_matrix']>3 or raw['trees_wind_weighted_vertices']<=0 or raw['trees_wind_changes']<=0:raise world.SmokeError('TREE_WIND_STATE_INVALID')
    vectors={n:raw.get(n) for n in ('trees_wind_probe_rest','trees_wind_probe_current','trees_wind_matrices')}
    if any(type(a) is not list or len(a)!=(64 if n=='trees_wind_matrices' else 3) or any(type(v) not in (int,float) or not math.isfinite(v) for v in a) for n,a in vectors.items()):raise world.SmokeError('TREE_WIND_VALUES_INVALID')
    return dict({k:raw[k] for k in keys+wind_keys},**arrays,**vectors)

class TreePhone(collision.CollisionPhone):
    def exercise_target(self,initial,fixture,timeout):
        result=super().exercise_target(initial,fixture,timeout);raw=self.state('world-state.json');first=tree_state(raw)
        result['world_trees_test']=dict(original_catalog_verified=True,original_tree_collisions_loaded=True,culling_accounted=True,gpu_budget_verified=True,initial=first)
        if fixture['expected_kind']!='npc':
            self.fast_capture('arboles-enemy');return result
        fixed={k:raw[k] for k in ('local_x','local_y','movement_packets_sent','stop_packets_sent')};width,height=self.state()['surface'];remote='/data/local/tmp/m2-trees-camera.jar';self.command(['push',str(sky.INJECTOR),remote])
        def gesture(kind,values):
            self.require_visible();revision=self.state('world-state.json')['camera_revision'];xy=[round(v*(width if i%2==0 else height)) for i,v in enumerate(values)]
            self.command(['shell','CLASSPATH='+remote,'app_process','/system/bin','CameraGesture',kind,*map(str,xy)])
            deadline=time.monotonic()+5
            while time.monotonic()<deadline:
                r=self.state('world-state.json')
                if any(r[k]!=v for k,v in fixed.items()):raise world.SmokeError('TREE_CAMERA_MOVED_PLAYER')
                if r['camera_revision']>revision and not r['camera_gesture_active']:return r,tree_state(r)
                time.sleep(.1)
            raise world.SmokeError('TREE_CAMERA_GESTURE_TIMEOUT')
        try:
            samples=[];visible=None
            for _ in range(8):
                raw,s=gesture('drag',[.40,.48,.60,.48]);samples.append(dict(yaw=raw['camera_yaw'],distance=raw['camera_distance'],**s))
                unobstructed=raw['camera_collision_property']==0 and raw['camera_effective_distance']>=raw['camera_unobstructed_distance']*.95
                if s['trees_visible']>0 and s['trees_leaf_draws']>0 and s['trees_shadow_draws']>0 and unobstructed:
                    visible=s;self.fast_capture('arboles-horizonte');break
            if visible is None:raise world.SmokeError('VISIBLE_FOREST_NOT_OBSERVED')
            if visible['trees_lod_instances'][0]<=0:raise world.SmokeError('NEAR_LOD0_NOT_OBSERVED')
            self.fast_capture('arboles-lod-cerca');before=raw['camera_distance'];near_camera=raw;zoom=visible
            for _ in range(3):
                raw,zoom=gesture('pinch',[.33,.53,.67,.53,.43,.53,.57,.53])
                if sum(zoom['trees_lod_instances'][1:])>0:break
            self.fast_capture('arboles-lod-lejos')
            if raw['camera_distance']<=before*1.2 or zoom['trees_pose_changes']<=first['trees_pose_changes']:raise world.SmokeError('TREE_CAMERA_POSE_OR_PINCH_NOT_OBSERVED')
            detail=f"near_distance={before:.1f} far_distance={raw['camera_distance']:.1f} near_effective={near_camera['camera_effective_distance']:.1f} far_effective={raw['camera_effective_distance']:.1f} near_unobstructed={near_camera['camera_unobstructed_distance']:.1f} far_unobstructed={raw['camera_unobstructed_distance']:.1f} near_lod={visible['trees_lod_instances']} far_lod={zoom['trees_lod_instances']} near_indices={visible['trees_drawn_indices']} far_indices={zoom['trees_drawn_indices']} near_visible={visible['trees_visible']} far_visible={zoom['trees_visible']} near_changes={visible['trees_lod_changes']} far_changes={zoom['trees_lod_changes']}"
            if sum(zoom['trees_lod_instances'][1:])<=0 or zoom['trees_lod_changes']<=visible['trees_lod_changes'] or zoom['trees_visible']<=0 or zoom['trees_drawn_indices']/zoom['trees_visible']>=visible['trees_drawn_indices']/visible['trees_visible']:raise world.SmokeError('DISTANT_LOD_SAVINGS_NOT_OBSERVED '+detail)
            result['world_trees_test'].update(real_touchscreen_events=True,forest_drawn=True,camera_leaf_update_verified=True,zoom_verified=True,no_character_movement=True,leaf_and_shadow_draws=True,lod0_near_verified=True,distant_lod_verified=True,lod_transition_verified=True,index_savings_verified=True,visible=visible,samples=samples,final=zoom)
            return result
        finally:self.command(['shell','rm','-f',remote])
if __name__=='__main__':
    files();sky.INJECTOR=sky.build_injector()
    if '--recover' not in sys.argv:offensive.verify_rules()
    world.ACTOR_FIXTURES['enemy_dog'].update(x=455100,y=948400);world.TemporaryWorldAccount=offensive.SpinAccount;world.PhoneWorld=TreePhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
