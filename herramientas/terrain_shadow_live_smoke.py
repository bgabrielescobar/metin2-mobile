"""Original ground shadow/light observation over the complete water LAN QA."""
import sys
import water_live_smoke as water
from terrain_shadow_assets import ROOT,files,sha
world=water.world;sky=water.sky;offensive=water.offensive
def shadow_state(raw):
    keys=('terrain_shadow_ready','terrain_shadow_map','terrain_shadow_manifest','terrain_shadow_cells','terrain_shadow_bytes','terrain_shadow_draws')
    if raw.get(keys[0]) is not True or raw.get(keys[1])!='metin2_map_a1' or raw.get(keys[2])!=sha(ROOT/'manifest.json'):raise world.SmokeError('ORIGINAL_TERRAIN_SHADOW_MISSING')
    for k in keys[3:]:
        if type(raw.get(k)) is not int or not 0<=raw[k]<1000000000:raise world.SmokeError('TERRAIN_SHADOW_COUNTER_INVALID')
    scene=world.safe_scene_state(raw)
    if raw[keys[3]]!=scene['scene_cells'] or raw[keys[4]]!=scene['scene_cells']*262144 or raw[keys[5]]!=scene['scene_draws'] or raw[keys[5]]<=0:raise world.SmokeError('TERRAIN_SHADOW_WINDOW_OR_DRAWS_INVALID')
    if raw['scene_texture_bytes']+raw['scene_geometry_bytes']>64*1024*1024:raise world.SmokeError('TERRAIN_SHADOW_GPU_BUDGET_INVALID')
    return {k:raw[k] for k in keys}
class ShadowPhone(water.WaterPhone):
    def exercise_target(self,initial,fixture,timeout):
        result=super().exercise_target(initial,fixture,timeout);result['terrain_shadow_test']=dict(original_catalog_verified=True,stream_window_verified=True,gpu_budget_verified=True,drawn=True,state=shadow_state(self.state('world-state.json')))
        self.fast_capture('sombras-ciudad' if fixture['expected_kind']=='npc' else 'sombras-enemigos');return result
    def exercise_water(self,result,fixture,timeout):
        result=super().exercise_water(result,fixture,timeout);result['terrain_shadow_test']=dict(original_catalog_verified=True,stream_window_verified=True,gpu_budget_verified=True,drawn=True,state=shadow_state(self.state('world-state.json')));self.fast_capture('sombras-orilla');return result
if __name__=='__main__':
    files();manifest,_=water.files();sky.INJECTOR=sky.build_injector()
    if '--recover' not in sys.argv:offensive.verify_rules()
    world.ACTOR_FIXTURES['enemy_dog'].update(x=455100,y=948400);world.ACTOR_FIXTURES['water_bank']=manifest['qa_bank'];world.TemporaryWorldAccount=water.WaterAccount;world.PhoneWorld=ShadowPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--verify-water','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
