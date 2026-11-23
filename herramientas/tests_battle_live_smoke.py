import unittest
from unittest.mock import patch
import battle_live_smoke as b

class Dispatch(unittest.TestCase):
    def test_enemy_dispatch_survives_installation_as_world_helper(self):
        phone=b.BattlePhone.__new__(b.BattlePhone)
        with patch.object(b.world,'PhoneWorld',b.BattlePhone),patch.object(b.BASE_WORLD_PHONE,'exercise_target',side_effect=b.world.SmokeError('BASE_CALLED')) as base:
            with self.assertRaisesRegex(b.world.SmokeError,'BASE_CALLED'):
                phone.exercise_target({},dict(expected_kind='enemy'),1)
            base.assert_called_once()

if __name__=='__main__':unittest.main()
