import copy,json,sys,tempfile,unittest
from pathlib import Path
from unittest.mock import patch
import expanded_actors_live_smoke as expanded

class ExpandedRecovery(unittest.TestCase):
    def test_recovery_keeps_updated_source_report_instead_of_stale_global_report(self):
        with tempfile.TemporaryDirectory(dir=expanded.world.PROJECT/'build') as directory:
            project=Path(directory);(project/'build').mkdir()
            source=project/'build/recover.json';source.write_text(json.dumps(dict(success=True,recovery_success=True,cleanup_results=[True,True])),encoding='utf-8')
            stale=project/'build/resultado-world-live-android.json';stale.write_text(json.dumps(dict(success=False,error_code='STALE')),encoding='utf-8')
            fixtures=copy.deepcopy(expanded.world.ACTOR_FIXTURES)
            with patch.object(expanded.world,'PROJECT',project),patch.object(expanded.world,'ACTOR_FIXTURES',fixtures),patch.object(expanded.world,'main',return_value=0) as main,patch.object(sys,'argv',['expanded','--family','boar','--recover',str(source)]):
                self.assertEqual(expanded.main(),0)
            result=json.loads((project/'build/hito41-boar.json').read_bytes())
            self.assertTrue(result['recovery_success']);self.assertEqual(result['cleanup_results'],[True,True]);self.assertEqual(result['expanded_family'],'boar')
            self.assertFalse(json.loads(stale.read_bytes())['success']);main.assert_called_once()
if __name__=='__main__':unittest.main()
