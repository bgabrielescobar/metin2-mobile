"""Validate Dragon Roar grades against the Android particle limits."""
from io import BytesIO
from struct import unpack_from
import unittest
from zipfile import ZipFile

from dragon_roar_effects import package_dragon_roar, PREFIX, TEXTURES


class DragonRoarTests(unittest.TestCase):
    def test_effect_tracks(self):
        data = BytesIO()
        with ZipFile(data, 'w') as archive:
            tracks = package_dragon_roar(archive)['tracks']
        self.assertEqual([t['layers'] for t in tracks], [9, 7, 4, 16, 1, 16, 1, 6])
        with ZipFile(data) as archive:
            self.assertEqual(len(set(archive.namelist())), 17)
            for texture in TEXTURES:
                self.assertEqual(archive.read(PREFIX + texture.lower())[:4], b'DDS ')
            for grade, count in enumerate((1, 2, 2, 3)):
                for layer in range(count):
                    payload = archive.read(PREFIX + f'{grade}-{layer}.m2effect')
                    magic, version, frames, fps, textures = unpack_from('<8sIIII', payload)
                    self.assertEqual((magic, version, fps, textures), (b'M2FXBAKE', 3, 60, 9))
                    self.assertTrue(2 <= frames <= 360)
                    offset = 24
                    counts = []
                    for _ in range(frames):
                        live, = unpack_from('<H', payload, offset)
                        counts.append(live)
                        offset += 2 + 56*live
                    self.assertEqual(offset, len(payload))
                    self.assertEqual((counts[0], counts[-1]), (0, 0))
                    self.assertTrue(0 < max(counts) <= 160)
