import unittest
import tests_inventory_live_smoke as fixtures
import weapons_live_smoke as live
class WeaponGuards(unittest.TestCase):
    def state(self):
        d=fixtures.InventoryGuards().state();d['inventory_sent_by_kind']=[0]*9
        d.update(weapon_loaded=True,weapon_vnum=15,weapon_hands=1,weapon_draws=100,weapon_changes=2,weapon_frame=3,weapon_vertices=558,weapon_gpu_bytes=1084888,weapon_manifest_sha256='a'*64)
        return d
    def test_bounded_render_evidence_has_no_identity(self):
        d=self.state();d.update(player_name='private',player_vid=123)
        result=live.safe_weapon(d);self.assertEqual(result['weapon_vnum'],15);self.assertNotIn('player_name',result);self.assertNotIn('player_vid',result)
    def test_reject_invalid_boolean_or_counter(self):
        for k,v in (('weapon_loaded',1),('weapon_vnum',True),('weapon_hands',4),('weapon_vertices',100001),('weapon_gpu_bytes',67108865),('weapon_frame',-1)):
            d=self.state();d[k]=v
            with self.subTest(field=k),self.assertRaises(live.world.SmokeError):live.safe_weapon(d)
    def test_reject_missing_or_malformed_manifest_fingerprint(self):
        for v in (None,'a'*63,'../../x','A'*64):
            d=self.state();d['weapon_manifest_sha256']=v
            with self.subTest(value=v),self.assertRaises(live.world.SmokeError):live.safe_weapon(d)
    def test_inventory_snapshot_still_strict(self):
        d=self.state();d['inventory_items'][0]['owner_id']=1
        with self.assertRaises(live.world.SmokeError):live.safe_weapon(d)
if __name__=='__main__':unittest.main()
