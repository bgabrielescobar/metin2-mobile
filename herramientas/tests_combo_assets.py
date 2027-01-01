import copy,json,shutil,tempfile,unittest
from pathlib import Path
import combo_assets as c
class ComboAssets(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup);self.root=Path(self.tmp.name)
        self.m,entries=c.files(c.root());self.m=copy.deepcopy(self.m)
        for p,n in entries:q=self.root/n;q.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(p,q)
    def reject(self):
        (self.root/'manifest.json').write_text(json.dumps(self.m),encoding='utf-8')
        with self.assertRaises(ValueError):c.files(self.root)
    def test_original(self):self.assertEqual(len(c.files(self.root)[1]),37)
    def test_traversal(self):self.m['files'][0]['file']='../outside';self.reject()
    def test_hash(self):self.m['files'][0]['sha256']='0'*64;self.reject()
    def test_duplicate(self):self.m['files'].append(self.m['files'][0]);self.reject()
    def test_missing(self):self.m['files'].pop();self.reject()
    def test_window(self):self.m['races']['0']['attack2']['direct']=5;self.reject()
    def test_nan(self):self.m['races']['0']['attack']['impact']=float('nan');self.reject()
    def test_boolean(self):self.m['races']['0']['attack']['impact']=True;self.reject()
    def test_duplicate_weapon_mode(self):self.m['greatswords'].append(self.m['swords'][0]);self.reject()
    def test_missing_greatsword_clip(self):
        self.m['twohand']['4'].pop('attack_twohand4')
        self.reject()
if __name__=='__main__':unittest.main()
