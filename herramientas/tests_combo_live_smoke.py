import unittest
from unittest.mock import patch
import combo_live_smoke as c
class ComboDispatch(unittest.TestCase):
    def test_original_dispatch_survives_world_binding(self):
        phone=c.ComboPhone.__new__(c.ComboPhone)
        with patch.object(c.world,'PhoneWorld',c.ComboPhone),patch.object(c.battle.BASE_WORLD_PHONE,'exercise_target',side_effect=c.world.SmokeError('ORIGINAL_CALLED')) as base:
            with self.assertRaisesRegex(c.world.SmokeError,'ORIGINAL_CALLED'):phone.exercise_target({},dict(expected_kind='enemy'),1)
            base.assert_called_once()
    def test_invalid_touch_does_not_inject(self):
        phone=c.ComboPhone.__new__(c.ComboPhone);phone.command=lambda *a,**k:self.fail('invalid touch injected')
        with self.assertRaises(c.world.SmokeError):phone.attack_point(dict(world_attack=[-2,0,5,5],surface=[100,100]))
    def test_target_invalidation_finishes_only_after_linked_real_hits(self):
        raw=dict(combat_active=False,combat_combo_motions_sent=2);v=dict(target_selected=False,combat_enemy_deaths=0,combat_attacks_sent=2,combat_target_damage_packets=2)
        self.assertTrue(c.completed(raw,v,3));v['combat_attacks_sent']=1;self.assertFalse(c.completed(raw,v,3))
    def test_living_target_does_not_certify_an_interrupted_combo(self):
        raw=dict(combat_active=False,combat_combo_motions_sent=2);v=dict(target_selected=True,combat_enemy_deaths=0,combat_attacks_sent=2,combat_target_damage_packets=2)
        self.assertFalse(c.completed(raw,v,3))
if __name__=='__main__':unittest.main()
