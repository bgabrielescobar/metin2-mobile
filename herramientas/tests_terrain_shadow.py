import io,json,shutil,struct,tempfile,unittest,zipfile
from pathlib import Path,PurePosixPath
import terrain_shadow_assets as s
class TerrainShadowContracts(unittest.TestCase):
    def text(self):return (s.GAME/'client/assets/ETC/ymir work/environment/a1.msenv').read_text(encoding='utf-8-sig')
    def test_original_catalog(self):
        m,entries=s.files();self.assertEqual(len(entries),121);self.assertEqual(len(m['original_pack_sources']),120);self.assertEqual(sum(len(r['cells']) for r in m['maps'].values()),108)
        for name,row in m['maps'].items():self.assertEqual(row['character_light'],name+'.character.m2shadow')
    def test_original_light_values(self):
        b=s.parse_light(self.text());self.assertEqual(len(b),84);self.assertEqual(b[:8],b'M2SHDW01');self.assertEqual(struct.unpack_from('<I',b,8)[0],1);self.assertAlmostEqual(struct.unpack_from('<f',b,20)[0],-.748907,places=6);self.assertAlmostEqual(struct.unpack_from('<f',b,72)[0],.321569,places=6)
    def test_native_background_not_character_ambient(self):
        background=s.parse_light(self.text(),'Background');character=s.parse_light(self.text(),'Character')
        self.assertEqual(struct.unpack_from('<3f',background,24),(0,0,0))
        for value in struct.unpack_from('<3f',character,24):self.assertAlmostEqual(value,.15)
        self.assertNotEqual(background,character)
        self.assertEqual(background[12:24],character[12:24]);self.assertEqual(background[48:],character[48:])
    def test_character_role_is_required_and_validated(self):
        with self.assertRaises(ValueError):s.parse_light(self.text(),'Unknown')
        with self.assertRaises(ValueError):s.parse_light(self.text().replace('Group Character','Group Missing'),'Character')
    def test_reject_invalid_direction(self):
        for text in ('0 0 0','nan 0 -1','101 0 -1','1 2'):
            with self.assertRaises(ValueError):s.parse_light(self.text().replace('0.350156 0.562609 -0.748907',text))
    def test_reject_missing_duplicate_and_unclosed_groups(self):
        for text in (self.text().replace('Group Material','Group Missing'),self.text()+'\nGroup Material { }',self.text().replace('Group Material\n{','Group Material\n{{')):
            with self.assertRaises(ValueError):s.parse_light(text)
    def test_reject_invalid_color_and_enable(self):
        for text in (self.text().replace('0.321569','1.2'),self.text().replace('Enable        1','Enable        2'),self.text().replace('Diffuse       1.000000','Diffuse       nan')):
            with self.assertRaises(ValueError):s.parse_light(text)
    def test_sources_still_original(self):
        for r in s.files()[0]['original_pack_sources']:self.assertEqual(s.sha(s.GAME/r['path']),r['sha256'])
    def test_exact_archive_bytes(self):
        b=io.BytesIO();m,entries=s.files()
        with zipfile.ZipFile(b,'w') as z:meta=s.package_shadows(z)
        with zipfile.ZipFile(b) as z:
            self.assertEqual(set(z.namelist()),{'assets/terrain-shadows/'+n for p,n in entries})
            for p,n in entries:self.assertEqual(z.read('assets/terrain-shadows/'+n),p.read_bytes())
        self.assertEqual(meta['cells'],108)
    def test_snapshot_contains_shadow_data(self):
        from snapshot import package_for,excluded
        for p,n in s.files()[1]:
            r=PurePosixPath(p.relative_to(s.GAME).as_posix());self.assertEqual(package_for(r),'fuentes');self.assertFalse(excluded(r))
    def reject(self,change):
        with tempfile.TemporaryDirectory() as name:
            root=Path(name);shutil.copytree(s.ROOT,root,dirs_exist_ok=True);m=json.loads((root/'manifest.json').read_bytes());change(m);(root/'manifest.json').write_text(json.dumps(m),encoding='utf-8')
            with self.assertRaises(ValueError):s.files(root)
    def test_reject_traversal(self):self.reject(lambda m:m['maps']['metin2_map_a1']['cells'].update({'000000':'../bad.dds'}))
    def test_reject_corrupt_and_duplicate_payload(self):
        self.reject(lambda m:m['files'][0].update(sha256='0'*64));self.reject(lambda m:m['files'].append(m['files'][0]))
    def test_reject_missing_cell_and_unknown_map(self):
        self.reject(lambda m:m['maps']['metin2_map_a1']['cells'].pop('000000'));self.reject(lambda m:m['maps'].update(unknown=m['maps']['metin2_map_a1']))
if __name__=='__main__':unittest.main()
