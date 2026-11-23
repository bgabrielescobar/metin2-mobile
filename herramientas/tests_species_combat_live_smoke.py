import copy,json,sys,tempfile,unittest
from pathlib import Path
from unittest.mock import patch
import species_combat_live_smoke as species


class SpeciesEvidence(unittest.TestCase):
    def row(self):
        return dict(key='bear',race=110,selected=True,moving=False,walking=False,dead=False,stunned=False,
            attack_serial=2,hit_serial=1,attack_age_ms=120,move_function=2,move_argument=0,duration_ms=0,motion='attack')

    def test_bounded_typed_evidence_excludes_other_families(self):
        row=self.row();other=dict(row,key='wild_boar')
        self.assertEqual(len(species.samples(dict(actor_combat_samples=[row,other]),'bear')),1)
        for change in (dict(dead=1),dict(attack_serial=True),dict(duration_ms=-1),dict(motion='invented')):
            with self.subTest(change=change),self.assertRaises(species.world.SmokeError):
                species.samples(dict(actor_combat_samples=[dict(row,**change)]),'bear')
        with self.assertRaises(species.world.SmokeError):species.samples(dict(actor_combat_samples=[row]*17),'bear')

    def test_recovery_keeps_latest_cleanup_report(self):
        with tempfile.TemporaryDirectory(dir=species.world.PROJECT/'build') as directory:
            project=Path(directory);(project/'build').mkdir()
            source=project/'build/recover.json';source.write_text(json.dumps(dict(success=True,recovery_success=True,cleanup_results=[True,True])),encoding='utf-8')
            stale=project/'build/resultado-world-live-android.json';stale.write_text(json.dumps(dict(success=False,error_code='STALE')),encoding='utf-8')
            fixtures=copy.deepcopy(species.world.ACTOR_FIXTURES)
            with patch.object(species.world,'PROJECT',project),patch.object(species.world,'ACTOR_FIXTURES',fixtures),patch.object(species.world,'PhoneWorld'),patch.object(species.world,'TemporaryWorldAccount'),patch.object(species.world,'main',return_value=0),patch.object(sys,'argv',['species','--family','bear','--recover',str(source)]):
                self.assertEqual(species.main(),0)
            result=json.loads((project/'build/hito42-bear.json').read_bytes())
            self.assertTrue(result['recovery_success']);self.assertEqual(result['cleanup_results'],[True,True])
            self.assertFalse(json.loads(stale.read_bytes())['success'])

    def test_health_reserve_refuses_selected_or_unowned_fixtures_before_sql(self):
        base=dict(fresh_created_in_this_run=True,selection_attempted=False,fixture_applied=True,fixture_name='enemy_dog',qa_skill_fixture=True,removed=False,delete_confirmed=False)
        for change in (dict(fresh_created_in_this_run=False),dict(selection_attempted=True),dict(fixture_applied=False),dict(fixture_name='npc_vendor'),dict(qa_skill_fixture=False),dict(removed=True),dict(delete_confirmed=True)):
            account=object.__new__(species.SpeciesAccount);account.__dict__.update(base,**change)
            with self.subTest(change=change),patch.object(species.world.auth,'rows') as rows,self.assertRaises(species.world.SmokeError):
                account.prepare_combat_vitals()
            rows.assert_not_called()

    def test_combat_profile_refuses_unexpected_initial_stats_before_update(self):
        base=dict(fresh_created_in_this_run=True,selection_attempted=False,fixture_applied=True,fixture_name='enemy_dog',qa_skill_fixture=True,removed=False,delete_confirmed=False,player_id=1,account_id=2,character_name='QaFixture')
        for initial in ([['0','760','8']],[['1','760','6']],[['0','bad','6']],[['0','760']]):
            account=object.__new__(species.SpeciesAccount);account.__dict__.update(base)
            with self.subTest(initial=initial),patch.object(account,'owned_record',return_value=(None,'qa','stamp','0000000','marker')),patch.object(species.world.auth,'rows',return_value=initial) as rows,self.assertRaisesRegex(species.world.SmokeError,'SPECIES_INITIAL_VITALS_UNEXPECTED'):
                account.prepare_combat_vitals()
            self.assertEqual(rows.call_count,1);self.assertTrue(rows.call_args.args[0].startswith('SELECT '))
if __name__=='__main__':unittest.main()
