import copy
import unittest
import json
from pathlib import Path
import tempfile

from compare_terrain_frames import window, hud_counts

from check_full_resolution import audit


class FrameLogTests(unittest.TestCase):
    def setUp(self):
        root=tempfile.TemporaryDirectory()
        self.addCleanup(root.cleanup)
        self.folder=Path(root.name)
        (self.folder/'world.jsonl').write_text(json.dumps({'pid':14}))
        self.log=self.folder/'frames.log'
        self.lines=[]
        for sec in range(301):
            t=(86340+sec)%86400
            stamp=f'12-27 {t//3600:02d}:{(t//60)%60:02d}:{t%60:02d}.000'
            self.lines.append(f'{stamp} 14 22 I M2Frame : frame=16000 terrain={sec} '
                              'shadows=1 actors=1 objects=1 trees=1 player=1 ui=1 update=1 prepare=1')

    def test_submission_counts(self):
        self.assertIsNone(hud_counts([{}]))
        row = dict(hud_calls=80,hud_batches=28)
        self.assertEqual(hud_counts([row,row])['saved_pct'],65)
        for bad in ({},{'hud_calls':80},{'hud_calls':1,'hud_batches':2}):
            with self.assertRaises(ValueError):
                hud_counts([row,bad])

    def test_window_midnight_and_foreign_pid(self):
        self.lines.insert(3,self.lines[3].replace(' 14 22',' 140 22'))
        self.log.write_text(chr(10).join(self.lines))
        result=window(self.folder)
        self.assertEqual(result['frames'],290)
        self.assertEqual(result['render_thread_us']['terrain']['p50'],154.5)

    def test_incomplete_or_discontinuous(self):
        for lines in (self.lines[:290],self.lines[:130]+self.lines[134:],self.lines[:130]+self.lines[128:]):
            self.log.write_text(chr(10).join(lines))
            with self.assertRaises(ValueError):
                window(self.folder)


class FullResolutionTests(unittest.TestCase):
    def setUp(self):
        self.rows=[]
        for n in range(12):
            self.rows.append(dict(
                seconds=n*30,pid=14,map='metin2_map_a1',surface=[2280,1080],cells=9,
                collision_shapes=1334,menu_checks=n//10,draws=5+n*1770,packets=21+n,
                render_intervals=5+n*1800,render_over33=4+n,render_over50=1+n,render_over100=0,
                render_stalls=0,render_stall_peak_us=0,read_retries=0,pss_kib=215040+n*1024,
                scene_indices_submitted=72*3072*(n+1),scene_indices_considered=9*98304*(n+1),
                scene_draws=3*(n+1),scene_cells_culled=6*(n+1),
                dynamic_shadow_errors=0,present_ns=[n*30_000_000_000+x*16_666_667 for x in range(1,5)]))
        self.report=dict(success=True,apk_sha256='local',android_qa_gate_removed=True,
                         temporary_accounts_characters_indexes_removed=True,cleanup_results=[True],
                         results=dict(android_world=dict(last_sample=copy.deepcopy(self.rows[-1]))))

    def check(self):
        return audit(self.rows,self.report,'local',330,True)

    def test_distinct_windows_and_units(self):
        result=self.check()
        self.assertEqual((result['present_samples'],result['present_windows']),(36,12))
        self.assertAlmostEqual(result['present_window_median_fps'],60)
        self.assertEqual(result['draws_per_s'],59)
        self.assertEqual(result['avoided_indices_pct'],75)
        self.assertEqual(result['terrain_draws_per_pass'],3)
        self.assertEqual(result['indices_per_pass'],221184)

    def test_cumulative_totals_can_hide_invalid_subintervals(self):
        self.rows[4]['render_over50']+=1
        with self.assertRaisesRegex(ValueError,'Invalid interval'):
            self.check()

    def test_overlap_and_missing_surface_data(self):
        self.rows[2]['present_ns']=self.rows[1]['present_ns']
        del self.rows[4]['present_ns']
        self.assertEqual(self.check()['present_windows'],10)

    def test_reject_partial_sessions(self):
        for field,value in [('pid',42),('map','elsewhere'),('cells',6),('surface',[1520,720]),
                            ('packets',0),('scene_indices_submitted',999999),
                            ('scene_indices_submitted',5*72*3072+1),('scene_cells_culled',31),('scene_draws',16),
                            ('render_over50',1000),('dynamic_shadow_errors',1),('seconds',300)]:
            with self.subTest(key=field):
                old=self.rows[4][field]
                self.rows[4][field]=value
                with self.assertRaises(ValueError):
                    self.check()
                self.rows[4][field]=old

    def test_reject_cleanup_error_and_wrong_build(self):
        for flag in ['success','apk_sha256','android_qa_gate_removed','temporary_accounts_characters_indexes_removed']:
            with self.subTest(key=flag):
                old=self.report[flag]
                self.report[flag]=False
                with self.assertRaises(ValueError):
                    self.check()
                self.report[flag]=old

    def test_reject_truncated_tail(self):
        self.rows.pop()
        with self.assertRaises(ValueError):
            self.check()
