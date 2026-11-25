import hashlib
from io import BytesIO
import json
import struct
import unittest
from zipfile import ZipFile

import ninja_dagger_assets as n
import game_audio_assets as audio


class NinjaDaggerTests(unittest.TestCase):
    def test_contacts_match_both_original_models(self):
        data = json.loads((n.ROOT/'manifest.json').read_bytes())
        for race in n.RACE_IDS:
            _, pack, job = n.RACES[race]
            for step, clip in enumerate(n.CLIPS, 1):
                text = n.pc_asset(f'ymir work/{pack}/{job}/dualhand_sword/combo_{step:02}.msa').read_text(encoding='utf-8-sig')
                timing = n.motion_timing(text)
                self.assertEqual(timing, data['timings'][str(race)][clip])
                self.assertEqual(len(timing['contacts']), (2,2,1,1,2,2,1,1)[step-1])
                self.assertEqual([hit['begin'] for hit in timing['contacts']], sorted(hit['begin'] for hit in timing['contacts']))
                for contact in timing['contacts']:
                    self.assertLess(contact['begin'], contact['end'])
                    self.assertLess(contact['end'], data['clip_durations'][f'{race}/{clip}'])
        # HitData01 precedes HitData00 in the second motion's timeline.
        self.assertEqual([hit['begin'] for hit in data['timings']['1']['attack_dagger2']['contacts']], [.217179,.558462])
        self.assertNotEqual(data['timings']['1']['attack_dagger7']['contacts'], data['timings']['5']['attack_dagger7']['contacts'])

    def test_packaged_clips_have_both_hand_tracks(self):
        output = BytesIO()
        with ZipFile(output,'w') as archive:
            n.package_ninja_dagger(archive)
        with ZipFile(output) as archive:
            self.assertEqual(len(archive.namelist()), 33)
            data = json.loads(archive.read('assets/ninja-dagger-battle/manifest.json'))
            for name, digest in data['sources'].items():
                self.assertEqual(n.sha(n.GAME/name), digest)
            for name, digest in data['files'].items():
                self.assertEqual(hashlib.sha256(archive.read('assets/ninja-dagger-battle/'+name)).hexdigest(), digest)
            for race in n.RACE_IDS:
                for clip in n.CLIPS:
                    base = f'assets/ninja-dagger-battle/race{race}/{clip}'
                    bones = struct.unpack('<8sIIIffI',archive.read(base+'.m2bones')[:32])
                    hands = struct.unpack('<8sIIIffI',archive.read(base+'.m2attach')[:32])
                    self.assertEqual(hands[3], 2)
                    self.assertEqual((bones[2],bones[4],bones[5]), (hands[2],hands[4],hands[5]))
            self.assertAlmostEqual(data['clip_durations']['1/attack_dagger'], 1.)
            self.assertAlmostEqual(data['clip_durations']['5/attack_dagger'], 1.166667,places=5)
            self.assertAlmostEqual(data['clip_durations']['1/attack_dagger3'], .9)

    def test_original_dagger_sound_scripts(self):
        output = BytesIO()
        with ZipFile(output,'w') as archive:
            audio.package_game_audio(archive)
        with ZipFile(output) as archive:
            data = json.loads(archive.read('assets/audio/manifest.json'))
            missing_path = 'sound/pc2/assassin/dualhand_sword/combo7.wav'
            self.assertEqual(data['missing_samples'], [dict(animation='5/attack_dagger7',time=.066,file=missing_path)])
            with self.assertRaises(FileNotFoundError):
                audio.sound_file(missing_path)
            for race,pack,pc in ((1,'sound_m','pc'),(5,'sound2','pc2')):
                for step,clip in enumerate(n.CLIPS,1):
                    script = audio.CLIENT/'assets'/pack/'sound'/pc/'assassin/dualhand_sword'/f'combo_{step:02}.mss'
                    original = audio.sound_cues(script)
                    original = [(time,path) for time,path in original if path!=missing_path]
                    cues = data['animations'][f'{race}/{clip}']
                    self.assertEqual(len(cues),len(original))
                    for (time,sample),(original_time,path) in zip(cues,original):
                        self.assertEqual(time,original_time)
                        self.assertEqual(archive.read(f'assets/audio/sfx/{sample}.wav'),audio.soundpool_sample(path).read_bytes())


if __name__ == '__main__':
    unittest.main()
