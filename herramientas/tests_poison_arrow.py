"""Check the two Ninja models against the original poison arrow resources."""
from io import BytesIO
import json
import math
import struct
import unittest
from zipfile import ZipFile

import poison_cloud_effects as poison


class PoisonArrowTests(unittest.TestCase):
    def test_original_preparation_and_launch(self):
        memory = BytesIO()
        with ZipFile(memory, 'w') as archive:
            report = poison.package_poison_arrow(archive)
        self.assertEqual((report['tracks'], report['textures']), (8, 5))
        prefix = poison.ARROW_PREFIX
        with ZipFile(memory) as archive:
            self.assertEqual(len(archive.namelist()), 14)
            launch = json.loads(archive.read(prefix+'launch.json'))
            self.assertEqual([len(model) for model in launch], [4, 4])
            for model in range(2):
                for grade in range(4):
                    point = launch[model][grade]
                    self.assertEqual(len(point), 3)
                    self.assertTrue(all(math.isfinite(v) for v in point))
                    self.assertGreater(point[2], 0)
                    payload = archive.read(prefix+f'{model}-{grade}.m2effect')
                    magic, version, frames, fps, textures = struct.unpack_from('<8sIIII', payload)
                    self.assertEqual((magic, version, fps, textures), (b'M2FXBAKE', 3, 60, 5))
                    offset = 24
                    counts = []
                    used = set()
                    for _ in range(frames):
                        count, = struct.unpack_from('<H', payload, offset)
                        counts.append(count)
                        offset += 2
                        for _ in range(count):
                            used.add(payload[offset+2])
                            offset += 56
                    self.assertEqual(offset, len(payload))
                    self.assertEqual((counts[0], counts[-1]), (0, 0))
                    self.assertEqual(used, set(range(5 if grade==3 else 3)))
                    self.assertEqual(max(counts), report['stats'][4*model+grade]['peak'])
                    start = ((.379487,)*4, (.350365,.472019,.447689,.510949))[model][grade]
                    first = next(i for i,n in enumerate(counts) if n)/fps
                    self.assertLessEqual(start, first)
                    self.assertLess(first, poison.ARROW_RELEASE[model][grade])
            for i, name in enumerate(poison.ARROW_TEXTURES):
                original = poison.pc_asset('ymir work/pc/assassin/effect/'+name)
                self.assertEqual(archive.read(prefix+f'{i}.dds'), original.read_bytes())


if __name__ == '__main__':
    unittest.main()
