import unittest,math
from unittest.mock import patch
import touch_controls_live_smoke as t
class TouchEvidence(unittest.TestCase):
    def state(self):return dict({k:False for k in t.FLAGS},**{k:0 for k in t.COUNTS},stick_distance=0,stick_axis=[0,0])
    def test_axis_stays_normalized(self):
        raw=self.state();raw['stick_axis']=[1,1]
        with self.assertRaises(t.world.SmokeError):t.controls(raw)
    def test_nonfinite_axis_rejected(self):
        for n in (math.nan,math.inf):
            raw=self.state();raw['stick_axis']=[n,0]
            with self.assertRaises(t.world.SmokeError):t.controls(raw)
    def test_only_explicit_diagnostics_retained(self):
        raw=dict(self.state(),player_name='private',pointer_id=123,password='private')
        self.assertEqual(t.controls(raw),self.state())
    def test_boolean_is_not_a_counter(self):
        raw=self.state();raw['stick_steps']=True
        with self.assertRaises(t.world.SmokeError):t.controls(raw)
    def test_flags_are_strict(self):
        raw=self.state();raw['stick_held']=1
        with self.assertRaises(t.world.SmokeError):t.controls(raw)
    def test_distance_cannot_be_invalid(self):
        for n in (-1,math.nan,math.inf):
            raw=self.state();raw['stick_distance']=n
            with self.assertRaises(t.world.SmokeError):t.controls(raw)
    def test_live_enemy_dispatch_uses_original_fixture(self):
        phone=t.TouchPhone.__new__(t.TouchPhone)
        with patch.object(t.world,'PhoneWorld',t.TouchPhone),patch.object(t.battle.BASE_WORLD_PHONE,'exercise_target',side_effect=t.world.SmokeError('BASE_CALLED')) as base:
            with self.assertRaisesRegex(t.world.SmokeError,'BASE_CALLED'):phone.exercise_target({},dict(expected_kind='enemy'),1)
            base.assert_called_once()
    def test_counter_limits(self):
        raw=self.state();raw['touch_attack_clicks']=10000001
        with self.assertRaises(t.world.SmokeError):t.controls(raw)



class FreeContactTests(unittest.TestCase):
    def test_requires_new_confirmed_target_and_damage_after_clearing(self):
        event=dict(unselected_at_press=True,requests_before_press=3,acquired_after_contact=True)
        raw=dict(target_requests=4,combat_target_damage_packets=1)
        self.assertTrue(t.acquired_on_contact(event,raw))
        for key in event:
            self.assertFalse(t.acquired_on_contact(dict(event,**{key:False}),raw))
        self.assertFalse(t.acquired_on_contact(event,dict(raw,target_requests=3)))
        self.assertFalse(t.acquired_on_contact(event,dict(raw,combat_target_damage_packets=0)))

if __name__=='__main__':unittest.main()
