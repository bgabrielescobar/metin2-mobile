import io,json,shutil,tempfile,unittest,zipfile
from pathlib import Path,PurePosixPath
import actor_shadow_assets as s
class ActorShadowContracts(unittest.TestCase):
    def test_catalog_has_all_original_city_cells(self):
        m,entries=s.files();self.assertEqual(len(entries),109);self.assertEqual(len(m['files']),108)
        self.assertEqual(sum(len(row['cells']) for row in m['maps'].values()),108)
        self.assertTrue(all(row['bytes']==131072 for row in m['files']))
    def test_original_raw_maps_are_unchanged(self):
        m,_=s.files()
        for row in m['original_shadow_maps']:self.assertEqual(s.sha(s.GAME/row['path']),row['sha256'])
    def test_sources_still_original(self):
        for row in s.files()[0]['source_inputs']:self.assertEqual(s.sha(s.GAME/row['path']),row['sha256'])
    def test_archive_contains_exact_bytes(self):
        b=io.BytesIO();m,entries=s.files()
        with zipfile.ZipFile(b,'w') as z:meta=s.package_actor_shadows(z)
        with zipfile.ZipFile(b) as z:
            self.assertEqual(set(z.namelist()),{'assets/actor-shadows/'+n for p,n in entries})
            for p,n in entries:self.assertEqual(z.read('assets/actor-shadows/'+n),p.read_bytes())
        self.assertEqual((meta['maps'],meta['cells'],meta['files'],meta['bytes']),(6,108,109,14155776))
    def test_source_snapshot_includes_original_data(self):
        from snapshot import package_for,excluded
        for p,n in s.files()[1]:
            r=PurePosixPath(p.relative_to(s.GAME).as_posix());self.assertEqual(package_for(r),'fuentes');self.assertFalse(excluded(r))
    def reject(self,change):
        with tempfile.TemporaryDirectory() as name:
            root=Path(name);shutil.copytree(s.ROOT,root,dirs_exist_ok=True);m=json.loads((root/'manifest.json').read_bytes());change(m);(root/'manifest.json').write_text(json.dumps(m),encoding='utf-8')
            with self.assertRaises(ValueError):s.files(root)
    def test_reject_traversal(self):self.reject(lambda m:m['files'][0].update(file='../other.raw'))
    def test_reject_corrupt_payload(self):self.reject(lambda m:m['files'][0].update(sha256='0'*64))
    def test_reject_duplicate_payload(self):self.reject(lambda m:m['files'].append(m['files'][0]))
    def test_reject_unknown_format_or_missing_cell(self):
        self.reject(lambda m:m.update(format='m2actor-shadow-v2'));self.reject(lambda m:m['maps']['metin2_map_a1']['cells'].pop('003004'))
    def test_reject_wrong_cell_path(self):self.reject(lambda m:m['maps']['metin2_map_a1']['cells'].update({'000000':'cells/metin2_map_b1/000000.raw'}))
if __name__=='__main__':unittest.main()
