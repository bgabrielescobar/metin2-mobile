import hashlib
from io import BytesIO
import json
import re
import struct
import unittest
from zipfile import ZipFile

import ninja_sword_assets as n
import game_audio_assets as audio


class NinjaSwordTests(unittest.TestCase):
    def test_timings_and_advance_match_both_pc_models(self):
        catalog = json.loads((n.ROOT / 'manifest.json').read_bytes())
        header = (n.PROJECT / 'compartido/include/m2/input/SwordCombo.h').read_text()
        table = header.split('NinjaSwordMotions{{', 1)[1].split('}};', 1)[0]
        rows = [[float(v) for v in row.split(',')] for row in re.findall(r'\{([^{}]+)\}', table)]
        self.assertEqual(len(rows), 7)
        for race in n.RACE_IDS:
            _, pack, job = n.RACES[race]
            advances = []
            for step, clip in enumerate(n.CLIPS, 1):
                source = n.pc_asset(f'ymir work/{pack}/{job}/onehand_sword/combo_{step:02}.msa')
                timing = n.motion_timing(source.read_text(encoding='utf-8-sig'))
                self.assertEqual(timing, catalog['timings'][clip])
                self.assertEqual(rows[step-1], [timing[k] for k in ('duration','impact','pre','direct','limit')])
                if step <= 4:
                    x, y, _ = timing['accumulation']
                    advances.append((x, -y))
            self.assertEqual(advances, [(0,113.8),(0,51.48),(0,129.35),(0,117.3)])
        self.assertEqual(catalog['timings']['attack4']['impact'], .434359)

    def test_packaged_clips_and_original_provenance(self):
        out = BytesIO()
        with ZipFile(out, 'w') as archive:
            n.package_ninja_sword(archive)
        with ZipFile(out) as archive:
            self.assertEqual(len(archive.namelist()), 29)
            data = json.loads(archive.read('assets/ninja-sword-battle/manifest.json'))
            for name, digest in data['sources'].items():
                self.assertEqual(n.sha(n.GAME / name), digest)
            for name, digest in data['files'].items():
                self.assertEqual(hashlib.sha256(archive.read('assets/ninja-sword-battle/'+name)).hexdigest(), digest)
            # The male's third GR2 differs from the MSA duration. Do not rescale it.
            self.assertAlmostEqual(data['clip_durations']['1/attack3'], 1.133333, places=5)
            self.assertAlmostEqual(data['clip_durations']['5/attack3'], 1.166667, places=5)
            for race in n.RACE_IDS:
                for clip in n.CLIPS:
                    base = f'assets/ninja-sword-battle/race{race}/{clip}'
                    bones = struct.unpack('<8sIIIffI', archive.read(base+'.m2bones')[:32])
                    hands = struct.unpack('<8sIIIffI', archive.read(base+'.m2attach')[:32])
                    self.assertEqual((bones[2],bones[4],bones[5]), (hands[2],hands[4],hands[5]))
                    self.assertEqual(bones[5], data['clip_durations'][f'{race}/{clip}'])

    def test_sword_audio_uses_pc_samples_and_script_times(self):
        out = BytesIO()
        with ZipFile(out, 'w') as archive:
            audio.package_game_audio(archive)
        with ZipFile(out) as archive:
            data = json.loads(archive.read('assets/audio/manifest.json'))
            for race, pack, pc in ((1,'sound_m','pc'),(5,'sound2','pc2')):
                for step, clip in enumerate(n.CLIPS, 1):
                    script = audio.CLIENT / 'assets' / pack / 'sound' / pc / 'assassin/onehand_sword' / f'combo_{step:02}.mss'
                    source = audio.sound_cues(script)
                    cues = data['animations'][f'{race}/{clip}']
                    self.assertEqual([row[0] for row in cues], [row[0] for row in source])
                    for (_, sample), (_, path) in zip(cues, source):
                        self.assertEqual(archive.read(f'assets/audio/sfx/{sample}.wav'), audio.soundpool_sample(path).read_bytes())


if __name__ == '__main__':
    unittest.main()
