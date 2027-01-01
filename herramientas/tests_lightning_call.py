"""Validate Lightning Call grades against the Android particle limits."""
from io import BytesIO
from struct import unpack_from
import unittest
from zipfile import ZipFile

from lightning_call_effects import package_lightning_call, PREFIX, TEXTURES


class LightningCallTests(unittest.TestCase):
    def test_effect_tracks(self):
        data = BytesIO()
        with ZipFile(data, 'w') as archive:
            tracks = package_lightning_call(archive)['tracks']
        self.assertEqual([t['layers'] for t in tracks], [11, 10, 1, 11, 1, 11, 2])
        with ZipFile(data) as archive:
            self.assertEqual(len(set(archive.namelist())), 21)
            for texture in TEXTURES:
                self.assertEqual(archive.read(PREFIX + texture.lower())[:4], b'DDS ')
            for grade, count in enumerate((1, 2, 2, 2)):
                for layer in range(count):
                    payload = archive.read(PREFIX + f'{grade}-{layer}.m2effect')
                    magic, version, frames, fps, textures = unpack_from('<8sIIII', payload)
                    self.assertEqual((magic, version, fps, textures), (b'M2FXBAKE', 3, 60, 14))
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
