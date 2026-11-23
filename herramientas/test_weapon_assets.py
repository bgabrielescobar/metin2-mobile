"""Weapon catalogue, immutable texture provenance and portable dependency guards."""
import copy,hashlib,json,tempfile,unittest
from pathlib import Path
import weapon_assets as w
class WeaponAssetsTests(unittest.TestCase):
    def test_current_catalogue_and_source_provenance(self):
        base=w.root();m,entries=w.files(base);self.assertEqual(len(m['models']),131);self.assertEqual(len(m['items']),1307)
        self.assertEqual(len(entries),169)
        for row in m['source_inputs']:self.assertEqual(w.sha(w.GAME/row['path']),row['sha256'])
    def test_weapon_types_use_original_hands(self):
        m,_=w.files(w.root());rows={r['vnum']:r for r in m['items']}
        self.assertEqual(rows[15]['hands'],1);self.assertEqual(rows[1005]['hands'],3);self.assertEqual(rows[2005]['hands'],2);self.assertEqual(rows[7005]['hands'],1)
        self.assertEqual(rows[10]['model'],rows[19]['model'])
    def invalid(self,mutate):
        m=json.loads((w.root()/'manifest.json').read_bytes());mutate(m)
        with tempfile.TemporaryDirectory() as folder:
            p=Path(folder);(p/'manifest.json').write_text(json.dumps(m),encoding='utf-8')
            with self.assertRaises((ValueError,KeyError)):w.files(p)
    def test_reject_duplicate_and_unknown_item(self):
        self.invalid(lambda m:m['items'].append(m['items'][0]))
        self.invalid(lambda m:m['items'][0].update(model='0'*16))
    def test_reject_unsafe_paths_and_modified_payloads(self):
        self.invalid(lambda m:m['files'][0].update(file='../other.m2model'))
        self.invalid(lambda m:m['models'][next(iter(m['models']))].update(file='/tmp/evil'))
    def test_dependency_cannot_omit_tracks_or_geometry(self):
        self.invalid(lambda m:m['tracks'].pop())
        self.invalid(lambda m:m['files'].pop())
    def test_textures_are_exact_original_bytes(self):
        base=w.root();m,_=w.files(base)
        for name,record in m['textures'].items():
            original=w.GAME/'client/assets/item'/record['source'];self.assertEqual((base/name).read_bytes(),original.read_bytes());self.assertIn(hashlib.sha256(original.read_bytes()).hexdigest(),name)
if __name__=='__main__':unittest.main()
