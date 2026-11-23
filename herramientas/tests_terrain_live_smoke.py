import unittest
import tests_skin_live_smoke as fixtures
from terrain_live_smoke import safe_materials,world
class TerrainGuards(unittest.TestCase):
    def state(self):
        d=fixtures.SharedSkinGuards().state();d.update(terrain_material_layers=17,terrain_anisotropy=4,terrain_material_manifest='c'*64);return d
    def test_material_evidence_has_no_identity(self):
        d=self.state();d['player_vid']=42;r=safe_materials(d);self.assertNotIn('player_vid',r);self.assertEqual(r['terrain_material_layers'],17)
    def test_layer_count_required(self):
        for v in (0,18,True):
            d=self.state();d['terrain_material_layers']=v
            with self.assertRaises(world.SmokeError):safe_materials(d)
    def test_filter_and_manifest_are_bounded(self):
        for k,v in (('terrain_anisotropy',0),('terrain_anisotropy',5),('terrain_anisotropy',True),('terrain_material_manifest','../evil')):
            d=self.state();d[k]=v
            with self.assertRaises(world.SmokeError):safe_materials(d)
    def test_armor_backend_stays_required(self):
        d=self.state();d['armor_storage']='old'
        with self.assertRaises(world.SmokeError):safe_materials(d)
if __name__=='__main__':unittest.main()
