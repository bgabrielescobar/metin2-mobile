import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from compare_frame_pacing import measure, metrics


class FrameComparison(unittest.TestCase):
    def test_render_stages_are_disjoint(self):
        from compare_frame_pacing import render_profile
        row=dict(update=100,prepare=200,setup=300,shadows=400,terrain=500,
                 objects=600,trees=700,actors=800,player=900,water=1000,
                 probes=1100,ui=1200,controls=1000,sky=500,characters=300,
                 camera=180,hud_calls=52,hud_batches=1)
        p=render_profile([row,dict(row,update=10100,hud_batches=3)])
        self.assertEqual(p['work']['mean'],12800)
        self.assertEqual(p['work_over_60hz'],1)
        self.assertEqual(p['hud_batches']['mean'],2)
        self.assertEqual(p['ui']['p95'],1200)
        for sample in [[],[row,{}],[dict(row,hud_calls=0)],[dict(row,controls=1201)]]:
            with self.assertRaises(ValueError):
                render_profile(sample)

    def test_distribution(self):
        values=metrics([16.667]*94+[25,26,50,51,100,101])
        self.assertEqual((values['p95'],values['over25'],values['over50'],values['over100']), (25,5,3,1))

    def test_matching_window(self):
        with TemporaryDirectory() as tmp:
            path=Path(tmp)
            def write(name, value):
                (path/(name+'.json')).write_text(json.dumps(value))
            write('idle', dict(presentation=dict(mean_fps=60)))
            write('times',[1000000000,1016000000,1032000000])
            log=''.join(f'{t} 1 2 I M2Frame : frame={dt} update=0\n' for t,dt in
                        [(.9,80000),(1.001,16000),(1.016,17000),(1.04,60000)])
            data=measure(path,log)
            self.assertEqual(data['game']['worst'],17)
            with_clocks=measure(path,log.replace('update=0','update=0 visual_us=16300'))
            self.assertEqual(with_clocks['visual']['p95'],16.3)
            self.assertEqual(with_clocks['display']['p95'],16)
            with self.assertRaisesRegex(ValueError,'Partial animation'):
                measure(path,log.replace('update=0','update=0 visual_us=16500',2))
            self.assertEqual(data['display']['worst'],16)
            extra=measure(path,log+"1.023 1 2 I M2Frame : frame=7000 update=0\n")
            self.assertEqual((extra['game']['count'],extra['display']['count']),(3,2))
            with self.assertRaisesRegex(ValueError,'coverage'):
                measure(path,'')
            write('idle',dict(gap=True))
            with self.assertRaisesRegex(ValueError,'Incomplete'):
                measure(path,log)

    def test_reject_repeated_presentation(self):
        with TemporaryDirectory() as tmp:
            path=Path(tmp)
            (path/'idle.json').write_text('{}')
            (path/'times.json').write_text('[1,1,2]')
            with self.assertRaisesRegex(ValueError,'Incomplete'):
                measure(path,'')
