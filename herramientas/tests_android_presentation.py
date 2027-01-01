import unittest
from unittest.mock import Mock, patch

from android_presentation import measure, presented_times, summary


class PresentationTests(unittest.TestCase):
    def test_actual_only(self):
        self.assertEqual(presented_times('16666666\n1 0 1\n2 9223372036854775807 3\n4 9 5'), [9])

    def test_overlap_and_slow_frame(self):
        report = summary([100000001,1,100000001,300000001])
        self.assertEqual(report['count'],2)
        self.assertEqual(report['mean_fps'],6.67)
        self.assertEqual(report['over_100ms'],1)
        self.assertEqual(report['p95_ms'],200)
        self.assertRaises(ValueError,summary,[1,1])

    @patch('android_presentation.time.sleep')
    @patch('android_presentation.subprocess.run')
    def test_missing_overlap_is_not_a_valid_session(self, run, sleep):
        layer = 'dev.metin2local.portable/dev.metin2local.portable.GameActivity#89'
        run.side_effect = [Mock(stdout=s) for s in (layer,'1 2 3','4 5 6')]
        with self.assertRaisesRegex(ValueError,'history gap'):
            measure(Mock(serial='test',adb='adb'))
