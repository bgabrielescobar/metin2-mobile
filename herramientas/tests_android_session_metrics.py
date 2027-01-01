import unittest
from android_session_metrics import audit


class SessionMetrics(unittest.TestCase):
    def setUp(self):
        self.rows = [dict(seconds=i*15, pid=123, map='test', pss=204800+i, native=80000,
                          packets=i, draws=i*888, turns=i*3, yaw=i%2*90,
                          pressure=i//8, idle_evictions=i//12) for i in range(61)]
        self.report = dict(map='test', records=61, warnings=[
            dict(accepted=True, level='RUNNING_LOW'), dict(accepted=True, level='RUNNING_CRITICAL')],
            trim_events=2, gaps=0)
        self.times = list(range(0, 900_000_000_001, 16_666_667))

    def run_audit(self):
        return audit(self.rows, self.times, self.report)

    def test_exact_intervals(self):
        self.rows[-1]['pss'] += 50000
        result = self.run_audit()
        self.assertEqual(result['pss_kib']['delta_mib'], 0.06)
        self.assertEqual(result['pss_kib']['peak'], 254860)
        self.assertEqual(result['presentation']['mean_fps'], 60)
        self.assertEqual(result['idle_evictions'], 5)

    def test_gaps_are_not_fps(self):
        self.report['gaps'] = 1
        self.assertNotIn('presentation', self.run_audit())

    def test_interruptions(self):
        for key, value in [('seconds', 0), ('pid', 1), ('map', 'other'), ('pss', 0),
                           ('draws', 0), ('packets', 0), ('pressure', 0)]:
            before = self.rows[20][key]
            self.rows[20][key] = value
            with self.assertRaises(ValueError, msg=key):
                self.run_audit()
            self.rows[20][key] = before

    def test_repeated_low_after_critical(self):
        self.report['warnings'].append(dict(accepted=False, level='RUNNING_LOW'))
        with self.assertRaisesRegex(ValueError, 'Missing trim warning'):
            self.run_audit()

    def test_missing_pressure(self):
        self.report['trim_events'] = 0
        with self.assertRaisesRegex(ValueError, 'Trim callback'):
            self.run_audit()

    def test_network_no_progress(self):
        for row in self.rows:
            row['packets'] = 0
        with self.assertRaisesRegex(ValueError, 'Network stalled'):
            self.run_audit()

    def test_relocation(self):
        for i, row in enumerate(self.rows):
            row.update(scene_draws=row['draws'], scene_packets=row['packets'],
                       terrain_generation=123, reloaded=False, x=10, y=15)
            if i>=30:
                row.update(scene_draws=row['draws']-29*888, terrain_generation=456,
                           reloaded=i==30, x=20)
        self.assertEqual(self.run_audit()['reloads'], 1)
        self.rows[30]['terrain_generation']=123
        with self.assertRaisesRegex(ValueError, 'Unverified reload'):
            self.run_audit()

    def test_short_trace(self):
        self.times = self.times[:200]
        with self.assertRaisesRegex(ValueError, 'Incomplete trace'):
            self.run_audit()
