import unittest

from market_live_smoke import verify_partial
from world_live_smoke import SmokeError


class PartialTradeTests(unittest.TestCase):
    def setUp(self):
        self.bracelet = dict(count=1, sockets=[0]*6, attributes=[[5,4]]+[[0,0]]*6)
        self.mobile = dict(yang=5000, red=[2,3], bracelets=[])
        self.native = dict(yang=5000, red=[], bracelets=[self.bracelet])

    def test_cuts_keep_both_stacks_and_original_owners(self):
        for phase in ("early", "drop", "mobile"):
            verify_partial(phase, self.mobile, self.native)

    def test_same_totals_wrong_owner(self):
        self.mobile.update(yang=4875)
        self.native.update(yang=5125)
        with self.assertRaises(SmokeError):
            verify_partial("drop", self.mobile, self.native)

    def test_no_missing_or_duplicated_units(self):
        for stacks in ([3], [2,2,3], [1,4]):
            with self.assertRaises(SmokeError):
                verify_partial("early", dict(self.mobile, red=stacks), self.native)

    def test_no_duplicate_gear(self):
        with self.assertRaises(SmokeError):
            verify_partial("drop", dict(self.mobile, bracelets=[self.bracelet]), self.native)

    def test_commit_preserves_bonus(self):
        mobile = dict(yang=4875, red=[3], bracelets=[self.bracelet])
        native = dict(yang=5125, red=[2], bracelets=[])
        verify_partial("commit", mobile, native)
        self.bracelet["attributes"][0][1] = 3
        with self.assertRaises(SmokeError):
            verify_partial("commit", mobile, native)
