"""Real animated mesh shadows, RGB565 readback and full ordinary LAN QA."""
import sys,time
import terrain_shadow_live_smoke as ground
from dynamic_shadow_assets import ROOT,files,sha
from actor_shadow_assets import ROOT as ACTOR_ROOT
world=ground.world;sky=ground.sky;offensive=ground.offensive
def actor_state(raw):
    keys=('actor_shadow_ready','actor_shadow_manifest','actor_shadow_map','actor_shadow_cells','actor_shadow_cpu_bytes','actor_shadow_tinted_draws','actor_shadow_local_tint')
    if raw.get(keys[0]) is not True or raw.get(keys[1])!=sha(ACTOR_ROOT/'manifest.json') or raw.get(keys[2])!='metin2_map_a1':raise world.SmokeError('ACTOR_SHADOW_NOT_READY')
    for k in keys[3:6]:
        if type(raw.get(k)) is not int or not 0<=raw[k]<2**53:raise world.SmokeError('ACTOR_SHADOW_COUNTER_INVALID')
    scene=world.safe_scene_state(raw)
    if raw['actor_shadow_cells']!=scene['scene_cells'] or raw['actor_shadow_cpu_bytes']!=scene['scene_cells']*131072:raise world.SmokeError('ACTOR_SHADOW_WINDOW_INVALID')
    tint=raw.get('actor_shadow_local_tint')
    if type(tint) is not list or len(tint)!=3 or any(type(v) not in (int,float) or not 0<=v<=248/255 for v in tint) or tint[1]!=tint[2]:raise world.SmokeError('ACTOR_SHADOW_TINT_INVALID')
    return {k:raw[k] for k in keys}
def dynamic_state(raw):
    keys=('dynamic_shadow_ready','dynamic_shadow_manifest','dynamic_shadow_size','dynamic_shadow_frames','dynamic_shadow_draws','dynamic_shadow_casters','dynamic_shadow_body','dynamic_shadow_weapon','dynamic_shadow_enemies','dynamic_shadow_npcs','dynamic_shadow_budget_culls','dynamic_shadow_body_frame','dynamic_shadow_weapon_frame','dynamic_shadow_gpu_bytes','dynamic_shadow_errors','dynamic_shadow_readbacks','dynamic_shadow_mask_changes','dynamic_shadow_dark_pixels','dynamic_shadow_mask_hash','dynamic_shadow_sum_x','dynamic_shadow_sum_y','dynamic_shadow_white_border','dynamic_shadow_terrain_draws','dynamic_shadow_object_draws','dynamic_shadow_body_draws','dynamic_shadow_weapon_draws','dynamic_shadow_enemy_draws','dynamic_shadow_npc_draws')
    if raw.get(keys[0]) is not True or raw.get(keys[1])!=sha(ROOT/'manifest.json') or raw.get(keys[2])!=512:raise world.SmokeError('DYNAMIC_SHADOW_NOT_READY')
    for k in keys[3:]:
        if k=='dynamic_shadow_white_border':continue
        if type(raw.get(k)) is not int or not 0<=raw[k]<2**53:raise world.SmokeError('DYNAMIC_SHADOW_COUNTER_INVALID')
    if raw['dynamic_shadow_gpu_bytes']!=1048576 or raw['dynamic_shadow_errors'] or raw['dynamic_shadow_casters']>99 or raw['dynamic_shadow_body']!=1:raise world.SmokeError('DYNAMIC_SHADOW_BUDGET_OR_BODY_INVALID')
    if raw['dynamic_shadow_casters']!=sum(raw[k] for k in ('dynamic_shadow_body','dynamic_shadow_weapon','dynamic_shadow_enemies','dynamic_shadow_npcs')) or raw['dynamic_shadow_draws']!=sum(raw[k] for k in ('dynamic_shadow_body_draws','dynamic_shadow_weapon_draws','dynamic_shadow_enemy_draws','dynamic_shadow_npc_draws')):raise world.SmokeError('DYNAMIC_SHADOW_CASTER_ACCOUNTING_INVALID')
    if raw['dynamic_shadow_body_frame']!=raw['animation_frame'] or raw['dynamic_shadow_weapon'] and raw['dynamic_shadow_weapon_frame']!=raw['animation_frame']:raise world.SmokeError('DYNAMIC_SHADOW_POSE_DESYNCHRONIZED')
    if raw['dynamic_shadow_terrain_draws']!=raw['scene_draws'] or raw['dynamic_shadow_object_draws']!=raw['objects_draws'] or raw['dynamic_shadow_frames']<=0:raise world.SmokeError('DYNAMIC_SHADOW_RECEIVER_MISSING')
    if raw['dynamic_shadow_readbacks']<=0 or raw.get('dynamic_shadow_white_border') is not True or not 10<=raw['dynamic_shadow_dark_pixels']<510*510 or not 0<=raw['dynamic_shadow_mask_hash']<2**32:raise world.SmokeError('DYNAMIC_SHADOW_GPU_SILHOUETTE_MISSING')
    result={k:raw[k] for k in keys};result.update(actor_state(raw));return result
class DynamicPhone(ground.ShadowPhone):
    def observe_shadow(self,fixture):
        deadline=time.monotonic()+8
        while time.monotonic()<deadline:
            raw=self.state('world-state.json');s=dynamic_state(raw);self.failure_diagnostics={'dynamic_shadows':s}
            if s['dynamic_shadow_mask_changes']>=1:return s
            time.sleep(.12)
        raise world.SmokeError('ANIMATED_SHADOW_MASK_DID_NOT_CHANGE')
    def exercise_target(self,initial,fixture,timeout):
        result=super().exercise_target(initial,fixture,timeout);s=self.observe_shadow(fixture)
        if fixture['expected_kind']=='npc' and (not s['dynamic_shadow_npc_draws'] or not s['dynamic_shadow_weapon_draws'] or not s['dynamic_shadow_object_draws']):raise world.SmokeError('NPC_WEAPON_OR_OBJECT_SHADOW_MISSING')
        if fixture['expected_kind']=='enemy' and not s['dynamic_shadow_enemy_draws']:raise world.SmokeError('REAL_ENEMY_SHADOW_MISSING')
        result['dynamic_shadow_test']=dict(original_projection_verified=True,real_mesh_silhouette_verified=True,gpu_readback_verified=True,animated_mask_verified=True,pose_synchronization_verified=True,gpu_budget_verified=True,object_receivers_verified=fixture['expected_kind']!='npc' or s['dynamic_shadow_object_draws']>0,state=s)
        self.fast_capture('sombra-dinamica-ciudad' if fixture['expected_kind']=='npc' else 'sombra-dinamica-combate');return result
    def exercise_water(self,result,fixture,timeout):
        result=super().exercise_water(result,fixture,timeout);s=self.observe_shadow(fixture);result['dynamic_shadow_test']=dict(original_projection_verified=True,real_mesh_silhouette_verified=True,gpu_readback_verified=True,animated_mask_verified=True,pose_synchronization_verified=True,gpu_budget_verified=True,state=s);self.fast_capture('sombra-dinamica-orilla');return result
if __name__=='__main__':
    files();manifest,_=ground.water.files();sky.INJECTOR=sky.build_injector()
    if '--recover' not in sys.argv:offensive.verify_rules()
    world.ACTOR_FIXTURES['enemy_dog'].update(x=455100,y=948400);world.ACTOR_FIXTURES['water_bank']=manifest['qa_bank'];world.TemporaryWorldAccount=ground.water.WaterAccount;world.PhoneWorld=DynamicPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--verify-water','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
