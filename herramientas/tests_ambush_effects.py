from io import BytesIO
import json
import struct
import unittest
from unittest.mock import patch
from zipfile import ZipFile

import ambush_effect_assets as ambush
from pulse_effect_assets import IDENTITY, bake, groups
from weapon_assets import GAME, sha


@unittest.skipUnless((ambush.ROOT / 'manifest.json').is_file(), 'Original Ambush export unavailable')
class AmbushEffectsTests(unittest.TestCase):
    def test_original_sources_all_grades_and_reproducible_layers(self):
        manifest = json.loads((ambush.ROOT / 'manifest.json').read_bytes())
        metadata = json.loads((ambush.ROOT / 'layers.json').read_bytes())
        self.assertEqual(manifest['format'], ambush.FORMAT)
        self.assertEqual(set(manifest['files']), ambush.FILES)
        self.assertEqual(len(manifest['stats']), 49)
        for name, digest in manifest['sources'].items():
            self.assertEqual(sha(GAME / name), digest, name)
        attached, detached, blend_modes = 0, 0, set()
        for grade in range(4):
            for phase, effect in enumerate(ambush.phase_sources(grade)):
                original = groups(effect.read_text(encoding='utf-8-sig'), 'Particle')
                self.assertEqual(len(original), ambush.LAYERS[grade][phase])
                for layer, group in enumerate(original):
                    with self.subTest(grade=grade, phase=phase, layer=layer):
                        emitter, row, frames = ambush.layer_data(group, ambush.TIMES[phase])
                        self.assertEqual(metadata[grade][phase][layer], row)
                        attached += row['attached']
                        detached += not row['attached']
                        blend_modes.add(row['source'])
                        raw, _ = bake([emitter], lambda _: IDENTITY, frames=frames, fps=60,
                                      texture_count=5, enhanced=True)
                        name = f'grade{grade}-{phase}-{layer}.m2effect'
                        self.assertEqual(raw, (ambush.ROOT / name).read_bytes())
                        self.assertEqual(struct.unpack_from('<8sIIII', raw), (b'M2FXBAKE', 3, frames, 60, 5))
        self.assertGreater(attached, 0)
        self.assertGreater(detached, 0)
        self.assertEqual(blend_modes, {3, 5})

    def test_package_contains_exact_original_catalog_and_rejects_tampering(self):
        buffer = BytesIO()
        with ZipFile(buffer, 'w') as archive:
            result = ambush.package_ambush(archive)
        self.assertEqual(result['files'], 57)
        with ZipFile(buffer) as archive:
            self.assertEqual(set(archive.namelist()), {ambush.PREFIX + name for name in ambush.FILES | {'manifest.json'}})
        with patch.object(ambush, 'sha', return_value='changed'):
            with ZipFile(BytesIO(), 'w') as archive, self.assertRaises(ValueError):
                ambush.package_ambush(archive)


if __name__ == '__main__':
    unittest.main()
