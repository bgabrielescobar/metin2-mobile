"""Observe real mob attacks and death poses, over the ordinary H24 fixtures."""
import json,subprocess,sys,time
import flat_effect_live_smoke as effects
world=effects.world;offensive=effects.offensive

def mob_state(raw):
    names=('actor_attack_events','actor_hit_events','actor_death_events','enemy_attack_draws','enemy_damage_draws','enemy_dead_draws',
           'enemy_attacking_visible','enemy_hurt_visible','enemy_dead_visible','actor_frustum_culls','actor_budget_culls','combat_own_damage_packets','combat_hp')
    result={k:raw.get(k) for k in names}
    if any(type(v) is not int or not 0<=v<=1000000000 for v in result.values()):raise world.SmokeError('MOB_DIAGNOSTICS_INVALID')
    return result

class MobPhone(effects.EffectPhone):
    def fast_capture(self,name):
        data=subprocess.run([str(self.adb),'-s',self.serial,'exec-out','screencap','-p'],capture_output=True,timeout=20,check=True).stdout
        if not data.startswith(b'\x89PNG\r\n\x1a\n'):raise world.SmokeError('MOB_CAPTURE_INVALID')
        (world.PROJECT/'build/telefono'/('npc-'+name+'.png')).write_bytes(data)
    def exercise_target(self,initial,fixture,timeout):
        result=super().exercise_target(initial,fixture,timeout)
        if fixture['expected_kind']=='npc':return result
        first=mob_state(self.state('world-state.json'));captured=False;attempts=0;deadline=time.monotonic()+25
        while time.monotonic()<deadline:
            raw=self.state('world-state.json');m=mob_state(raw);self.failure_diagnostics={'mob':m}
            if raw.get('state')!='world' or raw.get('combat_dead'):raise world.SmokeError('MOB_WORLD_OR_PLAYER_LOST')
            if m['enemy_attacking_visible']>0 and not captured:self.fast_capture('mobs-ataque');captured=True
            if captured and m['actor_attack_events'] and m['combat_own_damage_packets'] and m['enemy_dead_draws']:
                result['mob_combat_test']=dict(real_mob_attack_received=True,original_mob_attack_drawn=True,real_incoming_damage=True,
                    original_death_pose_drawn=True,attack_capture=True,extra_basic_presses=attempts,first=first,final=m)
                self.fast_capture('mobs-final');return result
            # One normal press can aggro a surviving natural group; no spawns,
            # mob/character stat edits or fabricated enemy attacks are used.
            if attempts<3 and not raw.get('combat_active') and not raw.get('touch_attack_pending') and not raw.get('walking') and time.monotonic()>deadline-23+attempts*5:
                if not raw.get('target_selected') or not raw.get('target_hp_percent'):
                    self.tap('touch_target')
                    self.wait_offensive(lambda r:r.get('target_selected') and r.get('target_server_confirmed') and r.get('target_hp_known') and r.get('target_hp_percent',0)>0,'MOB_TARGET_NOT_CONFIRMED',seconds=5)
                self.tap('touch_attack');attempts+=1
            time.sleep(.08)
        raise world.SmokeError('MOB_ATTACK_VISUAL_OR_INCOMING_DAMAGE_MISSING')

if __name__=='__main__':
    if '--recover' not in sys.argv:offensive.verify_rules()
    world.ACTOR_FIXTURES['enemy_dog'].update(x=455100,y=948400);world.TemporaryWorldAccount=offensive.SpinAccount;world.PhoneWorld=MobPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
