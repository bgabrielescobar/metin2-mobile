import unittest
from check_action_performance import intervals, STAGES


def frame(duration,objects):
    return 'M2Frame : frame=%d '%duration+' '.join(
        '%s=%d'%(k,objects if k=='objects' else 0) for k in STAGES)


class Timing(unittest.TestCase):
    def test_previous_frame(self):
        result=list(intervals([frame(12000,56000),frame(60000,1000)]))
        self.assertEqual(len(result),1)
        duration,work=result[0]
        self.assertEqual((duration,work['objects'],work['unattributed']),(60000,56000,4000))

    def test_skip_incomplete(self):
        self.assertFalse(list(intervals([frame(1000,800),'M2Frame : frame=1200',frame(60000,400)])))

    def test_impossible_overlap(self):
        self.assertFalse(list(intervals([frame(20000,27000),frame(15000,1000)])))


if __name__=='__main__':
    unittest.main()
