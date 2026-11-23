import json,tempfile,unittest
from pathlib import Path
import terrain_materials as m
class TerrainMaterialsTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):cls.base=m.root();cls.catalogue,cls.entries=m.files(cls.base)
    def test_original_catalogue_and_sources(self):
        self.assertEqual(len(self.entries),27);self.assertEqual(len(self.catalogue['files']),26)
        for r in self.catalogue['source_inputs']:self.assertEqual(m.sha(m.GAME/r['path']),r['sha256'])
    def test_original_pixel_bytes(self):
        for rows in self.catalogue['maps'].values():
            for r in rows:self.assertEqual((self.base/r['file']).read_bytes(),(m.GAME/r['source']).read_bytes())
    def test_legacy_uv_scales_and_all_cities(self):
        rows=self.catalogue['maps']['metin2_map_a1'];self.assertEqual(rows[0]['uv'],[5.,5.,0.,0.]);self.assertEqual(rows[4]['uv'],[9.,9.,0.,0.]);self.assertEqual(self.catalogue['uv_base'],3200)
        self.assertEqual({n:len(r) for n,r in self.catalogue['maps'].items()},
                         {'metin2_map_a1':17,'metin2_map_b1':17,'metin2_map_c1':17,'metin2_map_a3':11,'metin2_map_b3':11,'metin2_map_c3':11})
    def invalid(self,change,message):
        d=json.loads((self.base/'manifest.json').read_bytes());change(d)
        with tempfile.TemporaryDirectory() as directory:
            p=Path(directory);(p/'manifest.json').write_text(json.dumps(d),encoding='utf-8')
            with self.assertRaisesRegex(ValueError,message):m.files(p)
    def test_reject_missing_map_or_duplicate_index(self):
        self.invalid(lambda d:d['maps'].pop('metin2_map_c1'),'Catálogo')
        self.invalid(lambda d:d['maps']['metin2_map_a1'][0].update(index=2),'Índices')
    def test_reject_unsafe_path_or_scale(self):
        self.invalid(lambda d:d['maps']['metin2_map_a1'][0].update(file='../bad.dds'),'Material')
        self.invalid(lambda d:d['maps']['metin2_map_a1'][0]['uv'].__setitem__(0,0),'Material')
    def test_missing_payload_rejected(self):self.invalid(lambda d:d['files'].clear(),'incompletos')
if __name__=='__main__':unittest.main()
