"""Original Background/Character lighting over the complete dynamic-shadow LAN QA."""
import struct,sys
import dynamic_shadow_live_smoke as dynamic
from terrain_shadow_assets import ROOT,sha
world=dynamic.world;sky=dynamic.sky;offensive=dynamic.offensive

def expected(role):
    text=(world.GAME/'client/assets/ETC/ymir work/environment/a1.msenv').read_text(encoding='utf-8-sig')
    from terrain_shadow_assets import parse_light
    raw=parse_light(text,role);values=struct.unpack_from('<18f',raw,12)
    names=('direction','ambient','diffuse','material_diffuse','material_ambient','emissive')
    result={'enabled':bool(struct.unpack_from('<I',raw,8)[0])}
    for index,name in enumerate(names):result[name]=list(values[index*3:index*3+3])
    return result

def compare(actual,wanted):
    if actual.get('enabled') is not wanted['enabled']:raise world.SmokeError('ORIGINAL_LIGHT_ENABLE_MISMATCH')
    for key,value in wanted.items():
        if key=='enabled':continue
        observed=actual.get(key)
        if type(observed) is not list or len(observed)!=3 or any(type(v) not in (int,float) or abs(v-reference)>.00001 for v,reference in zip(observed,value)):raise world.SmokeError('ORIGINAL_LIGHT_PARAMETER_MISMATCH_'+key.upper())

def lighting_state(raw):
    if raw.get('lighting_map')!='metin2_map_a1' or raw.get('terrain_shadow_manifest')!=sha(ROOT/'manifest.json'):raise world.SmokeError('ORIGINAL_LIGHTING_MANIFEST_MISSING')
    compare(raw.get('background_light',{}),expected('Background'));compare(raw.get('character_light',{}),expected('Character'))
    pairs=(('object_lighting_draws','objects_draws'),('character_lighting_draws','character_draws'),('weapon_lighting_draws','weapon_draws'),('actor_lighting_draws','actor_draws'))
    for lit,total in pairs:
        if type(raw.get(lit)) is not int or type(raw.get(total)) is not int or raw[lit]!=raw[total] or raw[lit]<0:raise world.SmokeError('ORIGINAL_LIGHTING_DRAW_ACCOUNTING_'+lit.upper())
    if not raw['object_lighting_draws'] or not raw['character_lighting_draws'] or not raw['actor_lighting_draws']:raise world.SmokeError('ORIGINAL_LIGHTING_DRAW_MISSING')
    return {key:raw[key] for pair in pairs for key in pair}|{'background_light':raw['background_light'],'character_light':raw['character_light']}

class LightingPhone(dynamic.DynamicPhone):
    def enter_world(self,account,timeout):
        try:return super().enter_world(account,timeout)
        except world.SmokeError:
            # Preserve bounded native state before the ordinary cleanup resets it.
            diagnostics=dict(getattr(self,'failure_diagnostics',{}))
            for filename,fields in (('world-state.json',('state','secure','main_character_ready','points_ready','terrain_loaded','world_entered','world_packets','scene_cells','character_loaded','objects_ready','lighting_map','error','model_error','actor_error')),
                    ('game-state.json',('state','code','secure','success','roster_received','gameplay_ready','pings_answered'))):
                try:
                    raw=self.state(filename);diagnostics[filename]={key:raw.get(key) for key in fields}
                except Exception:pass
            self.failure_diagnostics=diagnostics;raise
    def observe_shadow(self,fixture):
        result=super().observe_shadow(fixture);result['original_lighting']=lighting_state(self.state('world-state.json'));return result
    def exercise_target(self,initial,fixture,timeout):
        result=super().exercise_target(initial,fixture,timeout);state=result['dynamic_shadow_test']['state']['original_lighting']
        result['original_lighting_test']=dict(background_and_character_verified=True,actual_draws_verified=True,state=state)
        self.fast_capture('iluminacion-ciudad' if fixture['expected_kind']=='npc' else 'iluminacion-combate');return result
    def exercise_water(self,result,fixture,timeout):
        result=super().exercise_water(result,fixture,timeout);state=result['dynamic_shadow_test']['state']['original_lighting']
        result['original_lighting_test']=dict(background_and_character_verified=True,actual_draws_verified=True,state=state)
        self.fast_capture('iluminacion-orilla');return result

if __name__=='__main__':
    sky.INJECTOR=sky.build_injector()
    if '--recover' not in sys.argv:offensive.verify_rules()
    world.ACTOR_FIXTURES['enemy_dog'].update(x=455100,y=948400)
    manifest,_=dynamic.ground.water.files();world.ACTOR_FIXTURES['water_bank']=manifest['qa_bank']
    world.TemporaryWorldAccount=dynamic.ground.water.WaterAccount;world.PhoneWorld=LightingPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--verify-water','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
