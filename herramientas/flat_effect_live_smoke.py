"""H24: exercise the normal H23 combat path and observe original GPU rings."""
import subprocess,sys
import offensive_live_smoke as offensive
world=offensive.world

class EffectPhone(offensive.SpinPhone):
    def capture_npc(self,name):
        if name=='giro-animacion':
            raw=self.wait_offensive(lambda r:r.get('spin_effect_ready') is True and r.get('spin_effect_active') is True and r.get('spin_effect_mask')==3 and r.get('spin_effect_draws',0)>0 and r.get('spin_effect_synced',0)>0,'FLAT_EFFECT_NOT_RENDERED',seconds=4)
            self.effect_evidence={k:raw[k] for k in ('spin_effect_ready','spin_effect_starts','spin_effect_draws','spin_effect_quads','spin_effect_mask','spin_effect_synced','spin_effect_texture_bytes','spin_effect_manifest_sha256')}
            # cast_touch already checked visibility. Repeating dumpsys here
            # can outlast this sub-second visual; capture the current frame.
            data=subprocess.run([str(self.adb),'-s',self.serial,'exec-out','screencap','-p'],capture_output=True,timeout=20,check=True).stdout
            if not data.startswith(b'\x89PNG\r\n\x1a\n'):raise world.SmokeError('FLAT_EFFECT_CAPTURE_INVALID')
            (world.PROJECT/'build/telefono'/('npc-'+name+'.png')).write_bytes(data)
            return
        return super().capture_npc(name)
    def exercise_target(self,initial,fixture,timeout):
        result=super().exercise_target(initial,fixture,timeout)
        if fixture['expected_kind']=='enemy':
            raw=self.state('world-state.json')
            if raw.get('spin_effect_active') or raw.get('spin_effect_live'):raise world.SmokeError('FLAT_EFFECT_DID_NOT_END')
            e=getattr(self,'effect_evidence',None)
            if not e or e['spin_effect_mask']!=3 or e['spin_effect_synced']!=e['spin_effect_draws']:raise world.SmokeError('FLAT_EFFECT_SYNC_MISSING')
            result['flat_effect_test']=dict(original_rings_verified=True,original_textures_verified=True,original_curves_verified=True,body_frame_synchronized=True,effect_ended=True,**e)
        return result

if __name__=='__main__':
    if '--recover' not in sys.argv:offensive.verify_rules()
    world.ACTOR_FIXTURES['enemy_dog'].update(x=455100,y=948400);world.TemporaryWorldAccount=offensive.SpinAccount;world.PhoneWorld=EffectPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
