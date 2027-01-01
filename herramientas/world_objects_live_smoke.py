"""Observe static original objects during the complete H27 LAN regression."""
import sys
import fog_live_smoke as fog
world=fog.world;sky=fog.sky;offensive=fog.offensive
def object_state(raw,require_visible=True):
    keys=('objects_ready','objects_map','objects_manifest_sha256','objects_models','objects_textures','objects_placements','objects_visible','objects_cell_culls','objects_frustum_culls','objects_frames','objects_draws','objects_instances','objects_fog_draws','objects_texture_bytes','objects_geometry_bytes')
    if raw.get('objects_ready') is not True or raw.get('objects_map')!=raw.get('map_name') or raw.get('objects_models')!=119 or raw.get('objects_placements')!=601 or raw.get('objects_textures')!=63:raise world.SmokeError('WORLD_OBJECTS_CATALOG_MISSING')
    for name in keys[3:]:
        if type(raw.get(name)) is not int or not 0<=raw[name]<1000000000:raise world.SmokeError('WORLD_OBJECTS_COUNTER_INVALID')
    if (require_visible and raw['objects_visible']<=0) or any(raw[k]<=0 for k in ('objects_frames','objects_geometry_bytes','objects_texture_bytes')) or raw['objects_fog_draws']!=raw['objects_draws']:raise world.SmokeError('WORLD_OBJECTS_NOT_DRAWN')
    if raw['objects_visible']>0 and (raw['objects_draws']<=0 or raw['objects_instances']<=0):raise world.SmokeError('WORLD_OBJECTS_VISIBLE_WITHOUT_DRAW')
    if (raw['objects_draws']==0)!=(raw['objects_instances']==0):raise world.SmokeError('WORLD_OBJECTS_DRAW_COUNTER_MISMATCH')
    if raw['objects_geometry_bytes']+raw['objects_texture_bytes']>48*1024*1024:raise world.SmokeError('WORLD_OBJECTS_GPU_BUDGET_EXCEEDED')
    optional=('objects_occlusion_culls','objects_occluders','objects_occlusion_queries','objects_occlusion_query_draws')
    values={name:raw.get(name,0) for name in optional}
    if any(type(value) is not int or not 0<=value<1000000000 for value in values.values()):raise world.SmokeError('WORLD_OBJECTS_OCCLUSION_COUNTER_INVALID')
    if values['objects_occluders']>16 or values['objects_occlusion_queries']!=values['objects_occlusion_query_draws']:raise world.SmokeError('WORLD_OBJECTS_OCCLUSION_BUDGET_INVALID')
    if raw['objects_visible']+raw['objects_cell_culls']+raw['objects_frustum_culls']+values['objects_occlusion_culls']!=601:raise world.SmokeError('WORLD_OBJECTS_CULL_ACCOUNTING_INVALID')
    return dict({k:raw[k] for k in keys},**values)
class ObjectPhone(fog.FogPhone):
    def exercise_target(self,initial,fixture,timeout):
        result=super().exercise_target(initial,fixture,timeout);s=object_state(self.state('world-state.json'),require_visible=fixture['expected_kind']=='npc')
        result['world_objects_test']=dict(original_catalog_verified=True,objects_drawn=s['objects_draws']>0,shared_textures_verified=True,gpu_budget_verified=True,culling_accounted=True,final=s)
        self.fast_capture('objetos-'+fixture['suffix']);return result
if __name__=='__main__':
    sky.INJECTOR=sky.build_injector()
    if '--recover' not in sys.argv:offensive.verify_rules()
    world.ACTOR_FIXTURES['enemy_dog'].update(x=455100,y=948400);world.TemporaryWorldAccount=offensive.SpinAccount;world.PhoneWorld=ObjectPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
