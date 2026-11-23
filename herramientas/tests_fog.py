import io,json,struct,tempfile,unittest,zipfile
from pathlib import Path
import fog_assets as fog
class FogTests(unittest.TestCase):
    def setUp(self):self.text=(fog.GAME/'client/assets/ETC/ymir work/environment/a1.msenv').read_text(encoding='utf-8-sig')
    def test_exact_original_density(self):
        b=fog.parse_fog(self.text);self.assertEqual((len(b),b[:8],struct.unpack_from('<I',b,8)[0]),(36,b'M2FOG001',1))
        values=struct.unpack_from('<6f',b,12);self.assertAlmostEqual(values[0],.690196,places=6);self.assertAlmostEqual(values[3],.000036,places=10)
    def test_distinct_kingdom(self):
        text=(fog.GAME/'client/assets/ETC/ymir work/environment/b1.msenv').read_text(encoding='utf-8-sig');values=struct.unpack_from('<6f',fog.parse_fog(text),12)
        self.assertAlmostEqual(values[3],.000024,places=10);self.assertAlmostEqual(values[0],.847059,places=6)
    def test_invalid_levels(self):
        for n in ('-1','256','4.5','nan','inf'):
            with self.subTest(n=n),self.assertRaises(ValueError):fog.parse_fog(self.text.replace('foglevel\t\t6','foglevel '+n))
    def test_invalid_color(self):
        for n in ('-1','1.1','nan','inf'):
            with self.subTest(n=n),self.assertRaises(ValueError):fog.parse_fog(self.text.replace('0.690196',n))
    def test_linear_and_disabled(self):
        b=fog.parse_fog('Group Fog {\n Enable 1\n NearDistance 100\n FarDistance 300\n}')
        self.assertEqual(struct.unpack_from('<I',b,8)[0],2);self.assertEqual(struct.unpack_from('<2f',b,28),(75,225))
        b=fog.parse_fog('Group Fog {\n Enable 0\n}');self.assertEqual(struct.unpack_from('<I',b,8)[0],0)
        b=fog.parse_fog('Group Fog {\n foglevel 0\n}');self.assertEqual(struct.unpack_from('<I',b,8)[0],2)
    def test_invalid_distances_duplicates_and_missing_group(self):
        for text in ('Group Fog {\n NearDistance 5\n FarDistance 2\n}', 'Group Fog {\n foglevel 6\n foglevel 6\n}', 'Group Fog {\n Enable 2\n}', 'Group Other {\n}'):
            with self.subTest(text=text),self.assertRaises(ValueError):fog.parse_fog(text)
    def test_apk_bytes(self):
        b=io.BytesIO()
        with zipfile.ZipFile(b,'w') as z:r=fog.package_fog(z)
        self.assertEqual(r['maps'],6)
        with zipfile.ZipFile(b) as z:
            for p,n in fog.files()[1]:self.assertEqual(z.read('assets/fog/'+n),p.read_bytes())
    def test_manifest_guards(self):
        import shutil
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp)/'fog';shutil.copytree(fog.ROOT,root);initial=(root/'manifest.json').read_bytes()
            for case in ('traversal','duplicate','missing','tampered'):
                m=json.loads(initial)
                if case=='traversal':m['files'][0]['file']='../other'
                elif case=='duplicate':m['files'].append(m['files'][0])
                elif case=='missing':m['files'].pop()
                else:m['files'][0]['sha256']='0'*64
                (root/'manifest.json').write_text(json.dumps(m),encoding='utf-8')
                with self.subTest(case=case),self.assertRaises(ValueError):fog.files(root)
if __name__=='__main__':unittest.main()
