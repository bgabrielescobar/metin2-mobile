import json,tempfile,unittest
from pathlib import Path
import skinned_assets as a
class SharedSkinAssets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):cls.base=a.root();cls.m,cls.entries=a.files(cls.base)
    def test_shared_coverage_and_size(self):
        self.assertEqual((len(self.m['models']),len(self.m['appearances']),len(self.m['items']),len(self.entries)),(60,136,544,243))
        self.assertEqual(len({p for r in self.m['models'].values() for p in r['clips'].values()}),24)
        self.assertLess(sum(r['bytes'] for r in self.m['files']),self.m['reference_bytes']*.2)
        self.assertFalse(any(n.endswith('.m2model') for _,n in self.entries))
    def test_all_source_provenance(self):
        for r in self.m['source_inputs']:self.assertEqual(a.sha(a.GAME/r['path']),r['sha256'])
        self.assertTrue(self.m['reference_sdk_geometry_match']);self.assertLessEqual(self.m['reference_sdk_max_float_error'],.002)
    def test_original_textures_and_materials(self):
        for n,r in self.m['textures'].items():self.assertEqual((self.base/n).read_bytes(),(a.GAME/r['source']).read_bytes())
        rows={r['shape']:r for r in self.m['appearances'] if r['race']==0};self.assertEqual(rows[3]['model'],rows[4]['model']);self.assertNotEqual(rows[3]['skins'],rows[4]['skins'])
        r=self.m['models'][rows[3]['model']];self.assertFalse(dict(zip(r['materials'],r['cutouts']))['ymir work/pc/warrior/warrior_nahan.dds'])
    def invalid(self,change,message):
        m=json.loads((self.base/'manifest.json').read_bytes());change(m)
        with tempfile.TemporaryDirectory() as directory:
            p=Path(directory);(p/'manifest.json').write_text(json.dumps(m),encoding='utf-8')
            with self.assertRaisesRegex(ValueError,message):a.files(p)
    def test_reject_duplicate_or_out_of_range_items(self):
        self.invalid(lambda m:m['items'].append(m['items'][0]),'Objeto esquelético')
        self.invalid(lambda m:m['items'][0].update(vnum=True),'Objeto esquelético')
    def test_reject_duplicate_or_cross_race_appearance(self):
        self.invalid(lambda m:m['appearances'].append(m['appearances'][0]),'Apariencia esquelética')
        self.invalid(lambda m:m['appearances'][0].update(race=1),'Apariencia esquelética')
    def test_reject_unsafe_or_wrong_animation_paths(self):
        self.invalid(lambda m:m['models'][next(iter(m['models']))].update(file='../body.m2skin'),'Modelo esquelético')
        self.invalid(lambda m:m['models'][next(iter(m['models']))]['clips'].update(walk='race7/walk.m2bones'),'Modelo esquelético')
    def test_reject_missing_base_skin_or_opacity(self):
        self.invalid(lambda m:m['appearances'].__setitem__(slice(None),[r for r in m['appearances'] if (r['race'],r['shape'])!=(0,0)]),'Faltan apariencias base')
        self.invalid(lambda m:m['appearances'][0]['skins'].pop(next(iter(m['appearances'][0]['skins']))),'Material esquelético')
        self.invalid(lambda m:m['models'][next(iter(m['models']))]['cutouts'].pop(),'Opacidad esquelética')
    def test_dependency_cannot_omit_mesh_or_pose(self):
        for suffix in ('.m2skin','.m2bones'):
            self.invalid(lambda m:m['files'].__setitem__(slice(None),[r for r in m['files'] if not r['file'].endswith(suffix)]),'Dependencia esquelética incompleta')
if __name__=='__main__':unittest.main()
