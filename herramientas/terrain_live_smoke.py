"""Verify detailed terrain through the existing owned inventory/weapon flow."""
import json,re,subprocess,sys
import skin_live_smoke as skin
world=skin.world;weapon=skin.weapon;inv=skin.inv
def safe_materials(raw):
    d=skin.safe_skin(raw)
    if raw.get('terrain_material_layers')!=17 or type(raw['terrain_material_layers']) is not int:raise world.SmokeError('TERRAIN_MATERIAL_LAYERS_INVALID')
    an=raw.get('terrain_anisotropy');digest=raw.get('terrain_material_manifest')
    if type(an) not in (int,float) or not 1<=an<=4:raise world.SmokeError('TERRAIN_FILTER_INVALID')
    if not isinstance(digest,str) or not re.fullmatch('[a-f0-9]{64}',digest):raise world.SmokeError('TERRAIN_MATERIAL_MANIFEST_INVALID')
    d.update(terrain_material_layers=17,terrain_anisotropy=an,terrain_material_manifest=digest);return d
class TerrainPhone(skin.SkinPhone):
    def exercise_target(self,initial,fixture,timeout):
        r=super().exercise_target(initial,fixture,timeout)
        if fixture['expected_kind']=='npc':
            d=safe_materials(self.state('world-state.json'));r['terrain_test']={k:d[k] for k in ('terrain_material_layers','terrain_anisotropy','terrain_material_manifest','scene_texture_bytes','scene_geometry_bytes')}
            r['terrain_test']['detailed_terrain_loaded']=True
        return r
    def after_reentry(self,raw):
        super().after_reentry(raw);safe_materials(raw);self.material_reentries=getattr(self,'material_reentries',0)+1
    def enter_world(self,account,timeout):
        r=super().enter_world(account,timeout)
        if 'terrain_test' in r:
            r['terrain_test']['material_reentries']=self.material_reentries
            (world.PROJECT/'build/telefono/world-state-npc.json').write_text(json.dumps(r,indent=2)+'\n',encoding='utf-8')
        return r
if __name__=='__main__':
    weapon.INJECTOR=weapon.camera.build_injector();world.TemporaryWorldAccount=inv.CoinAccount;world.PhoneWorld=TerrainPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    try:raise SystemExit(world.main())
    finally:subprocess.run([str(weapon.camera.sdk_directory(None)/'platform-tools/adb.exe'),'shell','rm','-f','/data/local/tmp/m2-camera-gestures.jar'],capture_output=True,timeout=15)
