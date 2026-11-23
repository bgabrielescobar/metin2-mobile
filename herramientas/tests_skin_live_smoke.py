import unittest
import tests_armors_live_smoke as fixtures
from skin_live_smoke import safe_skin,world
class SharedSkinGuards(unittest.TestCase):
    def state(self):
        d=fixtures.ArmorGuards().state();d.update(armor_storage='shared_skeleton_v1',armor_bone_bytes=400000,armor_mesh_bytes=180000,armor_reconstructed_clips=3,armor_rebuild_us=15000);return d
    def test_no_identity_in_evidence(self):
        d=self.state();d['player_name']='private';r=safe_skin(d);self.assertNotIn('player_name',r);self.assertEqual(r['armor_reconstructed_clips'],3)
    def test_backend_required(self):
        d=self.state();d['armor_storage']='baked'
        with self.assertRaises(world.SmokeError):safe_skin(d)
    def test_reject_limits_types_and_missing_clips(self):
        for k,v in (('armor_bone_bytes',0),('armor_mesh_bytes',True),('armor_rebuild_us',60000001),('armor_reconstructed_clips',2)):
            d=self.state();d[k]=v
            with self.subTest(key=k),self.assertRaises(world.SmokeError):safe_skin(d)
    def test_previous_armor_validation_is_retained(self):
        d=self.state();d['armor_error']='failed'
        with self.assertRaises(world.SmokeError):safe_skin(d)
if __name__=='__main__':unittest.main()
