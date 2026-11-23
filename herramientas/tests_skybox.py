import io,json,math,struct,tempfile,unittest,zipfile
from pathlib import Path
import skybox_assets as sky

class SkyTests(unittest.TestCase):
    def setUp(self):self.text=(sky.GAME/'client/assets/ETC/ymir work/environment/a1.msenv').read_text(encoding='utf-8-sig')
    def test_original_gradient_geometry_input(self):
        data=sky.parse_environment(self.text)
        self.assertEqual((len(data),data[:8],struct.unpack_from('<II',data,8)),(248,b'M2SKY001',(4,1)))
        self.assertEqual(struct.unpack_from('<3f',data,16),(3500,3500,3500))
        self.assertAlmostEqual(struct.unpack_from('<f',data,88)[0],.094118,places=6)
    def test_other_kingdom_retains_distinct_horizon(self):
        b=(sky.GAME/'client/assets/ETC/ymir work/environment/b1.msenv').read_text(encoding='utf-8-sig')
        self.assertNotEqual(sky.parse_environment(b),sky.parse_environment(self.text))
        self.assertAlmostEqual(struct.unpack_from('<f',sky.parse_environment(b),216)[0],.847059,places=6)
    def test_texture_mode_rejected(self):
        with self.assertRaises(ValueError):sky.parse_environment(self.text.replace('Group SkyBox\n{','Group SkyBox\n{\n bTextureRenderMode 1'))
    def test_invalid_counts(self):
        for value in ('0','17','4.5','nan'):
            with self.subTest(value=value),self.assertRaises(ValueError):sky.parse_environment(self.text.replace('GradientLevelUpper    4','GradientLevelUpper    '+value))
    def test_invalid_scales(self):
        for value in ('nan','inf','-1','1000001'):
            with self.subTest(value=value),self.assertRaises(ValueError):sky.parse_environment(self.text.replace('3500.000000',value))
    def test_missing_and_duplicate_fields(self):
        for replacement in ('','CloudHeight 30000\n CloudHeight 30000'):
            with self.assertRaises(ValueError):sky.parse_environment(self.text.replace('CloudHeight           30000.000000',replacement))
    def test_cloud_source_path_guarded(self):
        with self.assertRaises(ValueError):sky.parse_environment(self.text.replace('clouds_zone01.tga','../../other.tga'))
    def test_packaged_bytes_exact(self):
        stream=io.BytesIO()
        with zipfile.ZipFile(stream,'w') as z:meta=sky.package_skybox(z)
        with zipfile.ZipFile(stream) as z:
            self.assertEqual(len(z.namelist()),8)
            for p,name in sky.files()[1]:self.assertEqual(z.read('assets/skybox/'+name),p.read_bytes())
        self.assertEqual(meta['maps'],6)
    def test_tampering_missing_duplicate_and_traversal_rejected(self):
        import shutil
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp)/'sky';shutil.copytree(sky.ROOT,root);original=(root/'manifest.json').read_bytes()
            for kind in ('duplicate','traversal','missing','tampered'):
                m=json.loads(original)
                if kind=='duplicate':m['files'].append(m['files'][0])
                elif kind=='traversal':m['files'][0]['file']='../a.m2sky'
                elif kind=='missing':m['files'].pop()
                else:m['files'][0]['sha256']='0'*64
                (root/'manifest.json').write_text(json.dumps(m),encoding='utf-8')
                with self.subTest(kind=kind),self.assertRaises(ValueError):sky.files(root)
if __name__=='__main__':unittest.main()
