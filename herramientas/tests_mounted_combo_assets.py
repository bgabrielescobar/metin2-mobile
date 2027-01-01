import json
import math
import unittest

import mounted_combo_assets as module


class MountedComboTests(unittest.TestCase):
    def test_original_queue_can_close_before_transition(self):
        msa=module.disk_path('ymir work/pc/warrior/horse_twohand_sword/combo_02.msa')
        text=msa.read_text(encoding='utf-8-sig')
        values=module.timing(text)
        self.assertLess(values['InputLimitTime'],values['DirectInputTime'])
        with self.assertRaises(ValueError):
            module.timing(text+'\nAttackingStartTime 0.1\n')
        with self.assertRaises(ValueError):
            module.timing(text.replace('0.184672','nan'))

    @unittest.skipUnless((module.OUTPUT/'manifest.json').exists(),'Run mounted_combo_assets.py first')
    def test_paired_clips_from_pc(self):
        entries=json.loads((module.OUTPUT/'manifest.json').read_bytes())
        expected={f'race{i}/ride_attack_{style}_{step}' for i,(_,_,job) in enumerate(module.RACES)
                  for style in module.STYLES[job] for step in (1,2,3)}
        self.assertEqual(set(entries),expected)
        for key,entry in entries.items():
            for name,digest in entry['sources'].items():
                self.assertEqual(module.digest(module.GAME/name),digest)
            body=module.OUTPUT/(key+'.m2bones')
            hands=module.OUTPUT/(key+'.m2attach')
            self.assertEqual(module.digest(body),entry['bones'])
            self.assertEqual(module.digest(hands),entry['hands'])
            timing=entry['timing']
            self.assertEqual(module.verify_tracks(body,hands,timing),timing['GR2Duration'])
            self.assertTrue(math.isfinite(timing['GR2Duration']))

