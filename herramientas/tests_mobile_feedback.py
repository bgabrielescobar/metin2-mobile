import io
import unittest
import wave
from game_audio_assets import whisper_chime
from projectile_live_smoke import confirmed, CASES, ALTERNATE


class MobileFeedback(unittest.TestCase):
    def test_doctrines(self):
        self.assertEqual({(job,group) for cases in (CASES,ALTERNATE)
                          for job,(group,_,_) in cases.items()},
                         {(job,group) for job in range(4) for group in (1,2)})

    def test_spin(self):
        state=dict(offensive_skill_id=2,offensive_casts_sent=1,offensive_hits_sent=1,
                   offensive_shots_sent=0,offensive_synced_draws=1,offensive_mana_observed=True,
                   offensive_positive_damage_events=1,offensive_active=False,combat_dead=False)
        self.assertTrue(confirmed(state,2))
        self.assertFalse(confirmed(dict(state,offensive_hits_sent=0),2))
        self.assertFalse(confirmed(dict(state,offensive_shots_sent=1),2))

    def test_chime(self):
        with wave.open(io.BytesIO(whisper_chime()),'rb') as sample:
            self.assertEqual((sample.getnchannels(),sample.getsampwidth()),(1,2))
            self.assertEqual(sample.getnframes()*4,sample.getframerate())
            data=sample.readframes(sample.getnframes())
            self.assertTrue(any(data))
            self.assertEqual(data[:2],bytes(2))

    def test_single_confirmed_projectile(self):
        state=dict(offensive_skill_id=91,offensive_casts_sent=1,offensive_shots_sent=1,
                   offensive_synced_draws=3,offensive_mana_observed=True,
                   offensive_positive_damage_events=1,offensive_active=False,combat_dead=False)
        self.assertTrue(confirmed(state,91))
        for key,value in state.items():
            changed=dict(state)
            changed[key]=not value if isinstance(value,bool) else 0
            self.assertFalse(confirmed(changed,91),key)
        self.assertFalse(confirmed(dict(state,offensive_shots_sent=2),91))
