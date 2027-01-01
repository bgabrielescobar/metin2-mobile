import unittest
from android_frame_times import STAGES, summarize, summarize_combo


def record(length, cost):
    return f'M2Frame : frame={length} ' + ' '.join(f'{k}={cost}' for k in STAGES)


class FrameTimes(unittest.TestCase):
    def test_preparation_breakdown_and_old_logs(self):
        base = record(3000, 100)
        row = base + ' camera=20 collect=15 stream=60 pose=5'
        result = summarize([row,row],0)
        self.assertEqual(result['worst_breakdown_ms']['stream'],.06)
        self.assertEqual(result['median_ms']['outside'],1.9)
        self.assertNotIn('stream',summarize([base,base],0)['peak_ms'])
        for invalid in (base,row.replace(' pose=5',''),row.replace('pose=5','pose=7')):
            with self.assertRaises(ValueError):
                summarize([row,invalid],0)

    def test_slow_frame_is_attributed_to_the_preceding_draw(self):
        base = ' effects=80 indicators=10 controls=10 after_scene=5 markers=10 routes=80 target_test=5'
        row = record(5000,100) + base + ' skills=20 experience=50 before_hud=10'
        slow = row.replace('frame=5000','frame=130000').replace('experience=50','experience=60').replace('skills=20','skills=10')
        result = summarize([row,slow,row],0)
        self.assertEqual(result['worst_breakdown_ms']['experience'], .05)
        self.assertEqual(result['peak_ms']['experience'], .06)
        self.assertEqual(result['worst_breakdown_ms']['routes'], .08)
        self.assertEqual(result['worst_breakdown_ms']['outside'],128.9)
        for bad in (row.replace(' markers=10',''),row.replace('routes=80','routes=79'),
                    row.replace('experience=50','experience=49'),record(5000,100)):
            with self.assertRaises(ValueError):
                summarize([row,bad],0)

    def test_ground_and_sky_costs_stay_in_actor_total(self):
        base = record(3000, 100) + ' effects=10 indicators=20 controls=70'
        full = base + ' sky=5 ground_items=80 characters=15'
        result = summarize([full, full], 0)['median_ms']
        self.assertEqual(result['outside'], 1.9)
        self.assertEqual(result['actors'], .1)
        self.assertEqual(result['characters'], .015)
        self.assertEqual(result['ground_items'], .08)
        for bad in (base, base + ' sky=5', full.replace('items=80', 'items=81')):
            with self.assertRaises(ValueError):
                summarize([full,bad], 0)

    def test_ui_parts_are_not_counted_twice(self):
        row = record(3000, 100)
        full = row + ' effects=10 indicators=20 controls=70'
        result = summarize([full, full], 0)['median_ms']
        self.assertEqual(result['outside'], 1.9)
        self.assertEqual(result['controls'], .07)
        for invalid in (row, row + ' effects=10', full.replace('controls=70', 'controls=71')):
            with self.assertRaises(ValueError):
                summarize([full, invalid], 0)

    def test_strikes_exclude_other_threads_and_time_outside_combat(self):
        def log(ms, text, tid=2):
            return f'12-12 12:00:00.{ms:03} 1 {tid} I {text}'
        frames = [log(ms, record(50000, 10)) for ms in (0, 50, 100, 150)]
        frames.insert(2, log(75, record(999999, 10), 3))
        strikes = [log(40, 'M2Strike: step=1 result=impact'),
                   log(110, 'M2Strike: step=2 result=late')]
        result = summarize_combo(frames, strikes)
        self.assertEqual(result['count'], 1)
        self.assertEqual(result['mean_fps'], 20)
        self.assertEqual(result['impacts'], [1])
        self.assertEqual(result['late'], 1)
        for invalid in ([], strikes[::-1], strikes + [log(120, 'M2Strike: step=3', 3)]):
            with self.assertRaises(ValueError):
                summarize_combo(frames, invalid)

    def test_next_interval_measures_current_work(self):
        data = summarize(['other', record(1, 999), record(2, 100), record(3000, 20)], 1)
        self.assertEqual(data['count'], 1)
        self.assertEqual(data['median_ms']['frame'], 3)
        self.assertEqual(data['median_ms']['outside'], 1.9)
        self.assertEqual(data['mean_fps'], 333.33)
        self.assertEqual(data['p95_frame_ms'], 3)

    def test_tail_and_throughput_use_paired_intervals_only(self):
        rows = [record(999999, 0), record(200000, 0), record(100000, 0)]
        rows += [record(50000, 0)] * 18
        data = summarize(rows, 0)
        self.assertEqual(data['count'], 20)
        self.assertEqual(data['mean_fps'], 16.67)
        self.assertEqual(data['p95_frame_ms'], 100)
        self.assertEqual(data['worst_frame_ms'], 200)
        self.assertEqual(data['over_100ms'], 1)

    def test_split_setup_counted_once_and_compared_per_frame(self):
        rows = [record(3000, 100) + ' setup=250'] * 2
        result = summarize(rows, 0)['median_ms']
        self.assertEqual(result['setup_and_shadows'], .35)
        self.assertEqual(result['outside'], 1.65)
        self.assertNotIn('setup', summarize([record(3000, 100)] * 2, 0)['median_ms'])
        with self.assertRaises(ValueError):
            summarize([record(3000, 100), rows[0]], 0)

    def test_reject_truncated_or_unpaired_records(self):
        for rows in ([record(1, 0)], [record(1, 1), 'M2Frame frame=2'],
                     [record(1, 100), record(500, 0)]):
            with self.assertRaises(ValueError):
                summarize(rows, 0)
