import hashlib
from io import BytesIO
import json
from struct import unpack
import unittest
import wave
from zipfile import ZIP_STORED, ZipFile

from class_skill_audio import RELEASE_SOUNDS, SAMPLE_RATE, render_release_sound
from game_audio_assets import CLIENT, OFFENSIVE_RELEASE_FILES, package_game_audio, sound_cues, sound_file


class ClassSkillAudioTests(unittest.TestCase):
    def test_six_distinct_clean_pcm_samples(self):
        self.assertEqual(set(RELEASE_SOUNDS), {31, 48, 61, 76, 91, 106})
        samples = set()
        for skill_id in RELEASE_SOUNDS:
            with self.subTest(skill_id=skill_id):
                payload = render_release_sound(skill_id)
                self.assertEqual(payload, render_release_sound(skill_id))
                with wave.open(BytesIO(payload)) as audio:
                    count = audio.getnframes()
                    self.assertEqual((audio.getnchannels(), audio.getsampwidth(), audio.getframerate()),
                                     (1, 2, SAMPLE_RATE))
                    self.assertTrue(.10 * SAMPLE_RATE < count < .35 * SAMPLE_RATE)
                    values = unpack(f'<{count}h', audio.readframes(count))
                    self.assertEqual((values[0], values[-1]), (0, 0))
                    self.assertTrue(15000 < max(map(abs, values)) <= 20000)
                    self.assertGreater(sum(value * value for value in values) / count, 2500 ** 2)
                samples.add(hashlib.sha256(payload).digest())
        self.assertEqual(len(samples), len(RELEASE_SOUNDS))

    def test_pack_releases_uses_soundpool_compatible_assets(self):
        buffer = BytesIO()
        with ZipFile(buffer, 'w') as archive:
            report = package_game_audio(archive)
        with ZipFile(buffer) as archive:
            manifest = json.loads(archive.read('assets/audio/manifest.json'))
            scripts = {
                1: ('assassin', {49: 'gyeonggong'}),
                2: ('sura', {63: 'gwigeom', 64: 'gongpo', 65: 'jumagap', 78: 'muyeong', 79: 'heuksin'}),
                3: ('shaman', {94: 'hosin_me', 95: 'boho_me', 96: 'gicheon_me',
                               109: 'jeongeop_me', 110: 'kwaesok_me', 111: 'jeungryeok_me'}),
            }
            expected_keys = set()
            for offset, pack, pc in ((0, 'sound_m', 'pc'), (4, 'sound2', 'pc2')):
                for job, (family, names) in scripts.items():
                    for skill_id, script in names.items():
                        key = f'{offset + job}/{skill_id}'
                        expected_keys.add(key)
                        folder = CLIENT / 'assets' / pack / 'sound' / pc / family / 'skill'
                        expected = sound_cues(folder / f'{script}.mss')
                        actual = manifest['animations'][key]
                        self.assertEqual([time for time, _ in actual], [time for time, _ in expected])
                        for (_, sample_id), (_, source) in zip(actual, expected):
                            name = f'sfx/{sample_id}.wav'
                            entry = archive.getinfo(f'assets/audio/{name}')
                            self.assertEqual(entry.compress_type, ZIP_STORED)
                            self.assertEqual(archive.read(entry), sound_file(source).read_bytes())
            self.assertEqual({key for key in manifest['animations'] if key.split('/')[-1].isdigit()},
                             expected_keys)
            impact_time, impact_clip = manifest['animations']['2/muyeong_blow'][0]
            original_time, original_path = sound_cues(
                CLIENT/'assets/sound_m/sound/pc/sura/effect/muyeong_blow.mss')[0]
            self.assertEqual(impact_time, original_time)
            self.assertEqual(archive.read(f'assets/audio/sfx/{impact_clip}.wav'), sound_file(original_path).read_bytes())
            expected_prep = {
                '1/prep_31': (.231, 'sound/pc/assassin/skill/amseup_v.wav'),
                '5/prep_31': (.198, 'sound/pc2/assassin/skill/amsub.wav'),
                '1/prep_48': (.099, 'sound/pc/assassin/skill/hwajo_idle.wav'),
                '5/prep_48': (.099, 'sound/pc/assassin/skill/hwajo_idle.wav'),
                '2/prep_61': (0., 'sound/pc/sura/skill/swaeryeong_v.wav'),
                '6/prep_61': (.297, 'sound/pc2/sura/skill/sueeryoungji.wav'),
                '2/prep_76': (0., 'sound/pc/sura/skill/maryeong_v.wav'),
                '6/prep_76': (0., 'sound/pc2/sura/skill/maryung.wav'),
                '3/prep_91': (.132, 'sound/pc/shaman/skill/bipa_v.wav'),
                '7/prep_91': (0., 'sound/pc2/shaman/skill/bipabu.wav'),
                '7/prep_106': (0., 'sound/pc2/shaman/skill/nuejunryung.wav'),
            }
            actual_prep = {key for key in manifest['animations'] if '/prep_' in key}
            self.assertEqual(actual_prep, set(expected_prep) |
                             {f'{race}/prep_{skill}' for race in (2, 6) for skill in (66, 80, 81)})
            for key, path in {
                '2/prep_66': 'sound_m/sound/pc/sura/skill/pabeop.mss',
                '6/prep_66': 'sound2/sound/pc2/sura/skill/pabeop.mss',
                '2/pabeopsul_blow': 'sound_m/sound/pc/sura/effect/pabeopsul_blow.mss',
            }.items():
                cues = [(time, archive.read(f'assets/audio/sfx/{sample}.wav'))
                        for time, sample in manifest['animations'][key]]
                expected = [(time, sound_file(source).read_bytes())
                            for time, source in sound_cues(CLIENT / 'assets' / path)]
                self.assertEqual(cues, expected)
            for race,pack,pc in ((2,'sound_m','pc'),(6,'sound2','pc2')):
                script=CLIENT/'assets'/pack/'sound'/pc/'sura'/'skill'/'tusok.mss'
                expected=sound_cues(script)
                actual=manifest['animations'][f'{race}/prep_80']
                self.assertEqual([time for time,_ in actual],[time for time,_ in expected])
                for (_,sample),(_,source) in zip(actual,expected):
                    self.assertEqual(archive.read(f'assets/audio/sfx/{sample}.wav'),sound_file(source).read_bytes())
            for race,pack,pc,script_name in ((2,'sound_m','pc','mahwan_2.mss'),(6,'sound2','pc2','mahwan.mss')):
                script=CLIENT/'assets'/pack/'sound'/pc/'sura'/'skill'/script_name
                expected=sound_cues(script)
                actual=manifest['animations'][f'{race}/prep_81']
                self.assertEqual([time for time,_ in actual],[time for time,_ in expected])
                for (_,sample),(_,source) in zip(actual,expected):
                    self.assertEqual(archive.read(f'assets/audio/sfx/{sample}.wav'),sound_file(source).read_bytes())
            for key, (time, original) in expected_prep.items():
                (actual_time, sample), = manifest['animations'][key]
                self.assertEqual(actual_time, time)
                self.assertEqual(archive.read(f'assets/audio/sfx/{sample}.wav'),
                                 sound_file(original).read_bytes())
            catalog = dict(manifest['skill_releases'])
            self.assertEqual(report['skill_releases'], 6)
            self.assertEqual(set(catalog), {31, 48, 61, 76, 91, 106})
            self.assertEqual(len(set(catalog.values())), 6)
            arrivals = dict(manifest['skill_arrivals'])
            self.assertEqual(report['skill_arrivals'], 4)
            self.assertEqual(set(arrivals), {76, 81, 91, 106})
            self.assertTrue(set(arrivals.values()).isdisjoint(catalog.values()))
            for skill, basename in {76: 'sura/skill/maryeong_explo',
                                    81: 'sura/skill/geomhwan_explo',
                                    91: 'shaman/skill/bipa_explo',
                                    106: 'shaman/skill/noejeon_explo'}.items():
                path = f'sfx/{arrivals[skill]}.wav'
                entry = archive.getinfo('assets/audio/' + path)
                self.assertEqual(entry.compress_type, ZIP_STORED)
                payload = archive.read(entry)
                self.assertEqual(payload, sound_file('sound/pc/' + basename + '.wav').read_bytes())
                self.assertEqual(manifest['files'][path], hashlib.sha256(payload).hexdigest())
            self.assertIn('sfx/8.wav', manifest['files'])
            for skill_id, sample in catalog.items():
                with self.subTest(skill_id=skill_id):
                    self.assertTrue(200 <= sample < 1000)
                    path = f'sfx/{sample}.wav'
                    entry = archive.getinfo('assets/audio/' + path)
                    self.assertEqual(entry.compress_type, ZIP_STORED)
                    payload = archive.read(entry)
                    self.assertEqual(payload, sound_file(OFFENSIVE_RELEASE_FILES[skill_id]).read_bytes())
                    self.assertEqual(manifest['files'][path], hashlib.sha256(payload).hexdigest())


if __name__ == '__main__':
    unittest.main()
