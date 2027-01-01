import json
from pathlib import Path
import tempfile
import unittest

from pair_clock import PairClock
from check_pair_stability import overlap


class PairTests(unittest.TestCase):
    def setUp(self):
        root = tempfile.TemporaryDirectory()
        self.addCleanup(root.cleanup)
        self.a = Path(root.name)/'qa330c'
        self.b = Path(root.name)/'qa330d'
        self.a.mkdir()
        self.b.mkdir()
        self.rows = [dict(host_time=3000+i, seconds=i, peers=int(i>0)) for i in (0,30,60)]

    def test_common_interval(self):
        later = [dict(r,host_time=r['host_time']+1) for r in self.rows]
        self.assertEqual(overlap(self.rows,later,59),59)
        with self.assertRaisesRegex(ValueError,'simultaneous'):
            overlap(self.rows,later,60)

    def test_missing_peer(self):
        with self.assertRaisesRegex(ValueError,'No other'):
            overlap(self.rows,[dict(r,peers=0) for r in self.rows],30)

    def test_clock_jump(self):
        self.rows[1]['host_time'] += 2
        with self.assertRaisesRegex(ValueError,'Clock'):
            overlap(self.rows,self.rows,30)

    def test_no_same_report_or_physical_device(self):
        for b, serial in [(self.a,'emulator-5584'),(self.b,'physical')]:
            with self.assertRaises(ValueError):
                PairClock(self.a,b,serial)

    def test_partner_failure(self):
        status = self.b/'result.json'
        clock = PairClock(self.a,self.b,'emulator-5584')
        status.write_text(json.dumps(dict(success=False)))
        clock.require_running()
        status.write_text(json.dumps(dict(success=False,completed_utc='done')))
        with self.assertRaises(RuntimeError):
            clock.require_running()

    def test_missing_peer_timeout(self):
        with self.assertRaises(TimeoutError):
            PairClock(self.a,self.b,'emulator-5584').meet('ready',0)

    def test_stale_report_or_same_emulator(self):
        from time import monotonic
        for phase, serial, age in [('ready','emulator-5586',150),('finished','emulator-5584',0)]:
            (self.b/(phase+'.json')).write_text(json.dumps(dict(phase=phase,serial=serial,
                                              at=monotonic()-age,peer=self.a.name)))
            with self.assertRaises(ValueError):
                PairClock(self.a,self.b,'emulator-5584').meet(phase)
