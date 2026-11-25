"""Cross-check the Android Ambush contract against both original PC models."""
import re
import unittest

from class_skill_assets import pc_asset
from flat_effect_assets import block, scalar
from pulse_effect_assets import vector
from weapon_assets import GAME, PROJECT


@unittest.skipUnless((GAME / 'client/assets/PC').is_dir(), 'Original PC assets unavailable')
class AmbushContactTests(unittest.TestCase):
    def test_contact_event_for_both_models_and_all_grades(self):
        header = (PROJECT / 'compartido/include/m2/net/OffensiveSkill.h').read_text(encoding='utf-8')
        constants = {name: float(re.search(rf'\b{name}=([.\d]+)', header).group(1))
                     for name in ('AmbushImpact', 'AmbushHitWindow', 'AmbushDuration')}
        for model in ('pc', 'pc2'):
            for grade, suffix in enumerate(('', '_2', '_3', '_4')):
                with self.subTest(model=model, grade=grade):
                    script = pc_asset(f'ymir work/{model}/assassin/skill/amseup{suffix}.msa').read_text(encoding='utf-8-sig')
                    event = block(script, 'Event03')
                    sphere = block(event, 'SphereData00')
                    self.assertEqual(scalar(script, 'MotionDuration'), constants['AmbushDuration'])
                    self.assertEqual(scalar(event, 'StartingTime'), constants['AmbushImpact'])
                    self.assertEqual(scalar(event, 'DuringTime'), constants['AmbushHitWindow'])
                    self.assertEqual(scalar(event, 'MotionEventType'), 4)
                    self.assertEqual(scalar(event, 'EnableHitProcess'), 1)
                    self.assertEqual(scalar(event, 'AttackType'), 1)  # Original SNIPE rule for PC targets.
                    self.assertEqual(scalar(event, 'HitLimitCount'), 10)
                    self.assertEqual(scalar(event, 'SphereDataCount'), 1)
                    self.assertEqual(scalar(sphere, 'Radius'), 130)
                    self.assertEqual(vector(sphere, 'Position'), (0., -50. if grade else -90., 100.))
                    self.assertEqual(vector(script, 'Accumulation'), (0., 0., 0.))

    def test_server_hit_budget_limits_the_original_event(self):
        table = (GAME / 'client/assets/locale/locale/common/skilltable.txt').read_text(encoding='utf-8-sig')
        row, = (line.split('\t') for line in table.splitlines() if line.startswith('31\t'))
        header = (PROJECT / 'compartido/include/m2/net/OffensiveSkill.h').read_text(encoding='utf-8')
        limit = int(re.search(r'\bAmbushMaxVictims=(\d+)', header).group(1))
        self.assertEqual(limit, int(row[23]))
        self.assertEqual(limit, 6)


if __name__ == '__main__':
    unittest.main()
