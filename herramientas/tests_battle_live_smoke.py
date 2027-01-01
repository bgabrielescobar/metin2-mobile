import unittest
from unittest.mock import Mock, patch
import battle_live_smoke as b

class Dispatch(unittest.TestCase):
    def test_enemy_dispatch_survives_installation_as_world_helper(self):
        phone=b.BattlePhone.__new__(b.BattlePhone)
        with patch.object(b.world,'PhoneWorld',b.BattlePhone),patch.object(b.BASE_WORLD_PHONE,'exercise_target',side_effect=b.world.SmokeError('BASE_CALLED')) as base:
            with self.assertRaisesRegex(b.world.SmokeError,'BASE_CALLED'):
                phone.exercise_target({},dict(expected_kind='enemy'),1)
            base.assert_called_once()

class NearbyTarget(unittest.TestCase):
    def setUp(self):
        self.phone=b.BattlePhone.__new__(b.BattlePhone)
        self.phone.tap=Mock()
        self.phone.target_session_unchanged=Mock()
        self.cleared=dict(target_requests=2,target_updates=2)
        self.enemy=dict(target_requests=3,target_updates=3,target_kind='enemy',
                        target_server_confirmed=True,target_hp_known=True,target_hp_percent=100,
                        combat_ready=True)

    def test_requires_fresh_server_confirmation_after_equipping(self):
        stale=dict(self.enemy,target_updates=2)
        self.phone.state=Mock(side_effect=[self.cleared,stale,dict(self.enemy,target_hp_percent=0),self.enemy])
        with patch.object(b.BASE_WORLD_PHONE,'clear_target') as clear, patch.object(b,'combat',side_effect=lambda value:value):
            self.assertIs(self.phone.select_nearby_enemy({},10),self.enemy)
        clear.assert_called_once_with(self.phone,{},10)
        self.phone.tap.assert_called_once_with('touch_target')
        self.assertEqual(self.phone.target_session_unchanged.call_count,3)

    def test_timeout_does_not_send_an_attack(self):
        self.phone.state=Mock(return_value=self.cleared)
        with patch.object(b.BASE_WORLD_PHONE,'clear_target'), patch.object(b,'combat',side_effect=lambda value:value):
            with self.assertRaisesRegex(b.world.SmokeError,'BATTLE_NEARBY_ENEMY_NOT_CONFIRMED'):
                self.phone.select_nearby_enemy({},0)
        self.phone.tap.assert_called_once_with('touch_target')


if __name__=='__main__':unittest.main()
