import json
import subprocess
import tempfile
import unittest
from pathlib import Path
import bow_pose_clock_assets as a

class BowPoseClockTests(unittest.TestCase):
    def test_original_sdk_pose_clocks_reproduce(self):
        manifest=json.loads((a.ROOT/'manifest.json').read_bytes())
        self.assertEqual(manifest['format'],a.FORMAT);self.assertEqual(set(manifest['files']),a.FILES)
        for path,digest in manifest['sources'].items():self.assertEqual(a.sha(a.GAME/path),digest)
        for path,digest in manifest['files'].items():self.assertEqual(a.sha(a.ROOT/path),digest)
        exe=a.PROJECT/'build/root-motion-export/Release/m2_pose_clock_export.exe'
        if not exe.is_file():self.skipTest('Original SDK pose-clock exporter not built')
        with tempfile.TemporaryDirectory() as temporary:
            for race in (1,5):
                script,pack,job=a.RACES[race];base=f'ymir work/{pack}/{job}'
                text=(a.GAME/f'client/assets/root/msm/{script}.msm').read_text(encoding='utf-8-sig')
                body=a.disk_path(a.canonical(a.prop(a.block(text,'ShapeData00'),'Model',a.prop(text,'BaseModelFileName')),base))
                for clip in a.CLIPS:
                    target=Path(temporary)/'report.json'
                    subprocess.run([exe,target,body,a.pc_asset(f'{base}/bow/{clip}.gr2'),a.pc_asset(f'{base}/bow/run.gr2')],check=True,capture_output=True,timeout=30)
                    self.assertEqual(target.read_bytes(),(a.ROOT/f'race{race}-{clip}.json').read_bytes())
                    self.assertEqual(len(json.loads(target.read_bytes())['samples']),84)
                target=Path(temporary)/'once.json'
                subprocess.run([exe,target,body,a.pc_asset(f'{base}/bow/attack.gr2'),a.pc_asset(f'{base}/bow/run.gr2'),'--once'],check=True,capture_output=True,timeout=30)
                self.assertEqual(target.read_bytes(),(a.ROOT/f'race{race}-attack-once.json').read_bytes())
                report=json.loads(target.read_bytes());self.assertTrue(report['one_shot']);self.assertEqual(len(report['samples']),560)

if __name__=='__main__':unittest.main()
