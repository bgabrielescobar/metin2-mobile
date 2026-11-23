"""Prove shared-skeleton reconstruction in the normal armor/weapon phone flow."""
import json,subprocess,sys
import armors_live_smoke as armor
weapon=armor.weapon;world=armor.world;inv=armor.inv
def safe_skin(raw):
    d=armor.safe_armor(raw)
    if raw.get('armor_storage')!='shared_skeleton_v1':raise world.SmokeError('SHARED_SKIN_BACKEND_INVALID')
    for key,high in (('armor_bone_bytes',32*1024*1024),('armor_mesh_bytes',8*1024*1024),('armor_reconstructed_clips',3),('armor_rebuild_us',60000000)):
        v=raw.get(key)
        if type(v) is not int or not 1<=v<=high:raise world.SmokeError('SHARED_SKIN_COUNTER_INVALID')
        d[key]=v
    if d['armor_reconstructed_clips']!=3:raise world.SmokeError('SHARED_SKIN_CLIPS_MISSING')
    d['armor_storage']=raw['armor_storage'];return d
class SkinPhone(armor.ArmorPhone):
    def exercise_target(self,initial,fixture,timeout):
        r=super().exercise_target(initial,fixture,timeout)
        if fixture['expected_kind']=='npc':
            d=safe_skin(self.state('world-state.json'));r['skin_test']={k:d[k] for k in ('armor_storage','armor_bone_bytes','armor_mesh_bytes','armor_reconstructed_clips','armor_rebuild_us','armor_manifest_sha256')}
            r['skin_test']['shared_backend_rendered']=d['armor_loaded'] and d['armor_vnum']==11205
        return r
    def after_reentry(self,raw):
        super().after_reentry(raw);safe_skin(raw);self.skin_reentries=getattr(self,'skin_reentries',0)+1
    def enter_world(self,account,timeout):
        r=super().enter_world(account,timeout)
        if 'skin_test' in r:
            r['skin_test']['shared_backend_reentries']=self.skin_reentries
            (world.PROJECT/'build/telefono/world-state-npc.json').write_text(json.dumps(r,indent=2)+'\n',encoding='utf-8')
        return r
if __name__=='__main__':
    weapon.INJECTOR=weapon.camera.build_injector();world.TemporaryWorldAccount=inv.CoinAccount;world.PhoneWorld=SkinPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    try:raise SystemExit(world.main())
    finally:subprocess.run([str(weapon.camera.sdk_directory(None)/'platform-tools/adb.exe'),'shell','rm','-f','/data/local/tmp/m2-camera-gestures.jar'],capture_output=True,timeout=15)
