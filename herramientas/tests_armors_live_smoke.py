import unittest
import tests_weapons_live_smoke as fixtures
from armors_live_smoke import safe_armor,world
class ArmorGuards(unittest.TestCase):
    def state(self):
        d=fixtures.WeaponGuards().state();d.update(armor_loaded=True,armor_supported=True,armor_vnum=11205,armor_shape=3,armor_changes=4,armor_loads=4,armor_model='a'*16,armor_manifest_sha256='b'*64,armor_error='');return d
    def test_evidence_excludes_identity(self):
        d=self.state();d.update(player_name='private',player_vid=11);r=safe_armor(d);self.assertEqual(r['armor_shape'],3);self.assertNotIn('player_name',r);self.assertNotIn('player_vid',r)
    def test_reject_counters_or_flag_types(self):
        for key,value in (('armor_loaded',1),('armor_supported','true'),('armor_vnum',True),('armor_shape',65536),('armor_loads',-1)):
            d=self.state();d[key]=value
            with self.subTest(key=key),self.assertRaises(world.SmokeError):safe_armor(d)
    def test_reject_invalid_fingerprint_or_render_error(self):
        for key,value in (('armor_model','../bad'),('armor_manifest_sha256','B'*64),('armor_error','load failed')):
            d=self.state();d[key]=value
            with self.subTest(key=key),self.assertRaises(world.SmokeError):safe_armor(d)
    def test_inventory_and_weapon_validation_remain_strict(self):
        for key in ('inventory_items','weapon_hands'):
            d=self.state();d[key]=[{'owner_id':1}] if key=='inventory_items' else 4
            with self.assertRaises(world.SmokeError):safe_armor(d)
if __name__=='__main__':unittest.main()
