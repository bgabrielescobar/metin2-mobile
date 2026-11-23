"""Observe real terrain/actor/equipped fog while retaining H26 camera QA."""
import math,sys
import skybox_live_smoke as sky
world=sky.world;offensive=sky.offensive
def fog_state(raw):
    keys=('fog_mode','fog_density','fog_color','fog_map','fog_manifest_sha256','fog_terrain_draws','fog_actor_draws','fog_character_draws','fog_weapon_draws')
    if raw.get('fog_mode')!=1 or raw.get('fog_map')!=raw.get('map_name') or not math.isclose(raw.get('fog_density',0),.000036,rel_tol=.000001):raise world.SmokeError('FOG_ORIGINAL_PARAMETERS_MISSING')
    color=raw.get('fog_color')
    if not isinstance(color,list) or len(color)!=3 or any(type(v) not in (int,float) or not math.isclose(v,c,abs_tol=.000001) for v,c in zip(color,(.690196,.741176,.839216))):raise world.SmokeError('FOG_ORIGINAL_COLOR_MISSING')
    for key in keys[-4:]:
        if type(raw.get(key)) is not int or not 0<raw[key]<1000000000:raise world.SmokeError('FOG_DRAW_MISSING_'+key)
    if raw['fog_terrain_draws']!=raw.get('scene_draws'):raise world.SmokeError('FOG_TERRAIN_DRAW_MISMATCH')
    return {k:raw[k] for k in keys}
class FogPhone(sky.SkyPhone):
    def exercise_target(self,initial,fixture,timeout):
        result=super().exercise_target(initial,fixture,timeout)
        fog=fog_state(self.state('world-state.json'))
        result['fog_test']=dict(original_parameters_verified=True,terrain_and_actors_drawn=True,equipped_weapon_drawn=True,final=fog)
        self.fast_capture('niebla-'+fixture['suffix']);return result
if __name__=='__main__':
    sky.INJECTOR=sky.build_injector()
    if '--recover' not in sys.argv:offensive.verify_rules()
    world.ACTOR_FIXTURES['enemy_dog'].update(x=455100,y=948400);world.TemporaryWorldAccount=offensive.SpinAccount;world.PhoneWorld=FogPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
