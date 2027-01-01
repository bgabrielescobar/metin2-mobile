"""The remote must actually leave while the local rider keeps rendering."""
import unittest
from rider_live_smoke import departed


class RiderDeparture(unittest.TestCase):
    def setUp(self):
        self.pair=dict(actors_removed=2,remote_rider_draws=10,remote_mounted_gear_draws=12)
        self.before=dict(self.pair,rider_draws=100)
        self.after=dict(self.before,rider_draws=120,secure=True,world_entered=True,actors_removed=3,
                        remote_player_failures=0,remote_equipment_failures=0)

    def test_removed_with_active_world(self):
        self.assertTrue(departed(self.pair,self.before,self.after))

    def test_reject_frozen_world_and_residual_gear(self):
        for change in (dict(rider_draws=100),dict(secure=False),dict(world_entered=False),
                       dict(remote_mounted_gear_draws=13),dict(remote_rider_draws=11),
                       dict(actors_removed=2),dict(remote_player_failures=1),dict(remote_equipment_failures=1)):
            with self.subTest(change=change):
                self.assertFalse(departed(self.pair,self.before,dict(self.after,**change)))
