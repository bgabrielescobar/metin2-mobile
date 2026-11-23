import json,shutil,tempfile,unittest
from pathlib import Path
from flat_effect_assets import ROOT,convert,files,disk_path

class OriginalFlatEffects(unittest.TestCase):
    def source(self):
        mse=disk_path('ymir work/pc/warrior/effect/palbang_spin.mse').read_text(encoding='utf-8-sig')
        msa=disk_path('ymir work/pc/warrior/skill/palbang.msa').read_text(encoding='utf-8-sig')
        return mse,msa
    def test_exact_export_and_both_attachments(self):
        raw,metadata=convert(*self.source());self.assertEqual(raw,(ROOT/'spin.m2effect').read_bytes())
        self.assertEqual(metadata['event'],.676923);self.assertEqual([e['maximum'] for e in metadata['emitters']],[1,2])
        self.assertEqual([e['rotation'] for e in metadata['emitters']],[-1000,-1500])
        m,entries=files();self.assertEqual(len(entries),6)
        self.assertEqual(m['attachments'],{'0':'original-bone-track','4':'original-actor-matrix-fallback-bone-absent'})
    def test_changing_emitter_direction_rejected(self):
        a,b=self.source();a=a.replace('0.000000 0.000000\n        }','0.000000 1.000000\n        }',1)
        with self.assertRaises(ValueError):convert(a,b)
    def test_looping_emitter_rejected(self):
        a,b=self.source();a=a.replace('CycleLoopEnable         0','CycleLoopEnable         1')
        with self.assertRaises(ValueError):convert(a,b)
    def test_blend_mode_change_rejected(self):
        a,b=self.source();a=a.replace('DestBlendType                2','DestBlendType                6')
        with self.assertRaises(ValueError):convert(a,b)
    def test_texture_escape_rejected(self):
        a,b=self.source();a=a.replace('"palbang_spin.dds"','"../palbang_spin.dds"')
        with self.assertRaises(ValueError):convert(a,b)
    def test_nonfollowing_attachment_rejected(self):
        a,b=self.source();b=b.replace('FollowingEnable      1','FollowingEnable      0')
        with self.assertRaises(ValueError):convert(a,b)
    def test_changed_texture_bytes_rejected(self):
        with tempfile.TemporaryDirectory(prefix='m2-fx-') as tmp:
            target=Path(tmp)/'assets';shutil.copytree(ROOT,target);(target/'palbang_spin.dds').write_bytes(b'changed')
            with self.assertRaises(ValueError):files(target)
    def test_manifest_escape_rejected(self):
        with tempfile.TemporaryDirectory(prefix='m2-fx-') as tmp:
            target=Path(tmp)/'assets';shutil.copytree(ROOT,target);p=target/'manifest.json';m=json.loads(p.read_bytes());m['files'][0]['file']='../escape';p.write_text(json.dumps(m),encoding='utf-8')
            with self.assertRaises(ValueError):files(target)
if __name__=='__main__':unittest.main()
