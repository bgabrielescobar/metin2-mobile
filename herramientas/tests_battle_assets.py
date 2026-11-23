import copy,json,shutil,tempfile,unittest
from pathlib import Path
import battle_assets as b

class BattleAssets(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup)
        self.root=Path(self.tmp.name);self.manifest,self.entries=b.files(b.root())
        for p,n in self.entries:
            q=self.root/n;q.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(p,q)
        self.m=copy.deepcopy(self.manifest)
    def reject(self):
        (self.root/'manifest.json').write_text(json.dumps(self.m),encoding='utf-8')
        with self.assertRaises(ValueError):b.files(self.root)
    def test_original(self):self.assertEqual(len(b.files(self.root)[1]),9)
    def test_path(self):self.m['files'][0]['file']='../outside';self.reject()
    def test_hash(self):self.m['files'][0]['sha256']='0'*64;self.reject()
    def test_timing(self):self.m['races']['0']['impact']=9;self.reject()
    def test_missing(self):self.m['files'].pop();self.reject()
    def test_duplicate(self):self.m['files'].append(self.m['files'][0]);self.reject()

if __name__=='__main__':unittest.main()
