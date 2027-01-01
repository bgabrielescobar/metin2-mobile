import unittest
from unittest.mock import Mock,patch
import doctrine_live_smoke as live
from doctrine_parity import pc_slots


class DoctrineTests(unittest.TestCase):
    def test_pc_registry(self):
        lengths=(5,5,5,5,6,8,6,6)
        for slot,count in enumerate(lengths):
            with self.subTest(slot=slot):
                first=15*slot+1
                self.assertEqual(pc_slots(slot//2,slot%2+1),list(range(first,first+count)))

    def test_invalid_class_or_branch(self):
        for job,group in [(-1,1),(4,1),(0,0),(3,3)]:
            with self.assertRaises(ValueError):
                pc_slots(job,group)
        for slot in (-1,8):
            with self.assertRaises(ValueError):
                live.teacher_start(slot)

    def test_start_points(self):
        self.assertEqual(live.teacher_start(0),(471800,952300))
        self.assertEqual(live.teacher_start(7),(475000,950950))
        self.assertEqual(len(set(live.teacher_start(i) for i in range(8))),8)

    def account(self):
        a=live.Apprentice('m2qa6.'+'a'*32+'@local.invalid','ExamplePassword1','1234567',Mock())
        a.fresh_created_in_this_run=True
        a.selection_attempted=False
        a.player_id=101
        a.account_id=202
        a.fixture_job=2
        a.owned_record=Mock(return_value=('202',a.login,'*'+'A'*40,'1234567',a.marker))
        a.discover_character=Mock(return_value=True)
        return a

    def test_fixture_never_grants_training(self):
        a=self.account()
        with patch.object(live.world.TemporaryWorldAccount,'create_character'), \
                patch.object(live,'slot',5,create=True), \
                patch.object(live.world.auth,'rows',return_value=[['1']]) as rows:
            a.create_character()
        sql=rows.call_args.args[0]
        self.assertEqual(sql.split(' SET ')[1].split(' WHERE ')[0],
                         'p.level=5,p.x=474300,p.y=951150,p.map_index=1')
        for cond in ('p.id=101','p.account_id=202','p.job=2','p.level=1','p.playtime=0',
                     'p.skill_group=0','p.skill_point=0','a.login=','a.email=','a.social_id=','a.password=',
                     'pi.pid1=p.id','pi.pid2=0','pi.pid3=0','pi.pid4=0','pi.empire=1'):
            self.assertIn(cond,sql)
        self.assertTrue(a.qa_skill_fixture)

    def test_previously_selected_or_not_fresh(self):
        for fresh,selected in [(False,False),(True,True)]:
            a=self.account()
            a.selection_attempted=selected
            a.fresh_created_in_this_run=fresh
            with patch.object(live.world.TemporaryWorldAccount,'create_character'), \
                    patch.object(live.world.auth,'rows') as rows:
                with self.assertRaises(live.world.SmokeError):
                    a.create_character()
                rows.assert_not_called()
