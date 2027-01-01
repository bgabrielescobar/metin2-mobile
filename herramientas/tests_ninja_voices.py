import json,unittest,zipfile,io
from unittest.mock import patch
import game_audio_assets as audio

class NinjaVoices(unittest.TestCase):
    def build(self):
        buf=io.BytesIO()
        with zipfile.ZipFile(buf,'w') as archive:
            audio.package_game_audio(archive)
        with zipfile.ZipFile(buf) as archive:
            data=archive.read('assets/audio/manifest.json')
            self.assertLess(len(data),65536)
            manifest=json.loads(data)
            for row in manifest['substitutions']:
                clip=dict(manifest['animations'][row['animation']])[row['time']]
                self.assertEqual(archive.read(f'assets/audio/sfx/{clip}.wav'),
                                 audio.soundpool_sample(row['source']).read_bytes())
            return manifest

    def test_ninja_cues(self):
        manifest=self.build()
        self.assertEqual(manifest['missing_samples'],[])
        self.assertEqual([t for t,n in manifest['animations']['5/attack_dagger7']],[.033,.066])
        self.assertEqual([t for t,n in manifest['animations']['5/attack_bow']],[.132,.165,.462])

    def test_exact_sample_has_priority(self):
        original=audio.soundpool_sample
        def resolved(path):
            if path=='sound/pc2/assassin/bow/attack1.wav':
                return original('sound/pc2/assassin/general/attack1.wav')
            return original(path)
        with patch.object(audio,'soundpool_sample',side_effect=resolved):
            m=self.build()
        self.assertNotIn('5/attack_bow',[r['animation'] for r in m['substitutions']])

    def test_other_missing_file_not_silenced(self):
        with patch.object(audio,'soundpool_sample',side_effect=FileNotFoundError):
            with self.assertRaises(FileNotFoundError):
                self.build()
