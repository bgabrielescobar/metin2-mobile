import json
import re
import subprocess
import tempfile
import unittest
from pathlib import Path
import bow_root_blend_assets as a
from class_skill_assets import pc_asset

class BowRootBlendTests(unittest.TestCase):
    def test_reproducible_original_sdk_transitions(self):
        data=json.loads((a.ROOT/'manifest.json').read_bytes())
        self.assertEqual(data['format'],a.FORMAT);self.assertEqual(set(data['files']),a.FILES)
        for path,digest in data['sources'].items():self.assertEqual(a.sha(a.GAME/path),digest)
        for name,digest in data['files'].items():self.assertEqual(a.sha(a.ROOT/name),digest)
        movement=(a.GAME/'client-src/src/GameLib/ActorInstance.cpp').read_text(encoding='utf-8-sig')
        for name in ('Move','SetWalkMode','SetRunMode'):
            body=movement.split(f'void CActorInstance::{name}()',1)[-1] if name!='Move' else movement.split('void  CActorInstance::Move()',1)[-1]
            self.assertRegex(body.split('\nvoid ',1)[0],r'SetLoopMotion\([^\n]+0\.15f')
        exe=a.PROJECT/'build/root-motion-export/Release/m2_root_blend_export.exe'
        if not exe.is_file():self.skipTest('Original SDK transition exporter not built')
        with tempfile.TemporaryDirectory() as temporary:
            for race in (1,5):
                script,pack,job=a.RACES[race];base=f'ymir work/{pack}/{job}'
                text=(a.GAME/f'client/assets/root/msm/{script}.msm').read_text(encoding='utf-8-sig')
                body=a.disk_path(a.canonical(a.prop(a.block(text,'ShapeData00'),'Model',a.prop(text,'BaseModelFileName')),base))
                for i,sequence in enumerate(a.SEQUENCES):
                    target=Path(temporary)/'report.json';motions=[pc_asset(f'{base}/bow/{clip}.gr2') for clip in sequence]
                    options=['--speed-change',pc_asset(f'{base}/bow/wait.gr2')] if len(sequence)==2 and sequence[0]==sequence[1] else []
                    subprocess.run([exe,target,body,*motions,*options],check=True,capture_output=True,timeout=30)
                    self.assertEqual(target.read_bytes(),(a.ROOT/f'race{race}-{i}.json').read_bytes())
                    report=json.loads(target.read_bytes())
                    self.assertEqual(len(report['samples']),99)
                    self.assertAlmostEqual(report['blend'],.15,places=7)
                    self.assertAlmostEqual(report['track_weight_epsilon'],.001,places=8)

if __name__=='__main__':unittest.main()
