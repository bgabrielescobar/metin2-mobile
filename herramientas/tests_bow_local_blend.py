import json
import tempfile
import unittest
from pathlib import Path
import bow_local_blend_assets as blend
import ninja_bow_assets as n

class BowLocalBlendTests(unittest.TestCase):
    def test_original_controlled_pose_provenance(self):
        data=json.loads((blend.ROOT/'manifest.json').read_bytes())
        self.assertEqual(data['format'],'m2-bow-local-blend-v3');self.assertEqual(data['cases'],11264)
        self.assertEqual(len(data['files']),50)
        self.assertLess(data['max_matrix_delta'],.02);self.assertLess(data['max_normalized_sdk_delta'],.001)
        for name,digest in data['sources'].items():self.assertEqual(n.sha(n.GAME/name),digest)
        for name,digest in data['files'].items():self.assertEqual(n.sha(blend.ROOT/name),digest)

    def test_sdk_regenerates_controlled_pose_references(self):
        if not (n.PROJECT/'build/root-motion-export/Release/m2_local_blend_export.exe').is_file():
            self.skipTest('Offline original Granny SDK exporter not built')
        with tempfile.TemporaryDirectory() as temporary:
            blend.generate(temporary)
            data=json.loads((Path(temporary)/'manifest.json').read_bytes())
            self.assertEqual(data,json.loads((blend.ROOT/'manifest.json').read_bytes()))
            for name in data['files']:self.assertEqual((Path(temporary)/name).read_bytes(),(blend.ROOT/name).read_bytes())

if __name__=='__main__':unittest.main()
