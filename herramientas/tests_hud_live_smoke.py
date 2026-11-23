import copy,json,math,sys,tempfile,unittest
from pathlib import Path
from unittest.mock import patch
import hud_live_smoke as live


class HudEvidence(unittest.TestCase):
    def fixture(self):
        return dict(hud_ready=True,hud_revision=2,hud_draws=10,hud_level=1,hud_exp=275,hud_next_exp=1000,
            hud_hp=50,hud_max_hp=100,hud_sp=10,hud_max_sp=100,inventory_hp=50,inventory_max_hp=100,inventory_sp=10,inventory_max_sp=100,
            hud_hp_fill=.5,hud_sp_fill=.1,hud_exp_fill=.275,hud_exp_orbs=[1,.1,0,0],hud_bounds=[12,12,263,47])

    def test_values_and_native_quarters_must_match_received_points(self):
        self.assertEqual(live.hud(self.fixture())['hud_exp_orbs'],[1,.1,0,0])
        for change in (dict(hud_ready=False),dict(hud_hp=49),dict(hud_hp_fill=.7),dict(hud_exp_orbs=[1,1,0,0]),dict(hud_sp_fill=math.nan),dict(hud_bounds=[0,0,-1,2])):
            with self.subTest(change=change),self.assertRaises(live.world.SmokeError):live.hud(dict(self.fixture(),**change))

    def test_unsigned_exp_and_zero_maximum_are_not_signed_or_divided(self):
        value=self.fixture();value.update(hud_exp=3000000000,hud_next_exp=4000000000,hud_exp_fill=.75,hud_exp_orbs=[1,1,1,0])
        self.assertEqual(live.hud(value)['hud_exp'],3000000000)
        value.update(hud_hp=0,inventory_hp=0,hud_max_hp=0,inventory_max_hp=0,hud_hp_fill=0,hud_next_exp=0,hud_exp_fill=0,hud_exp_orbs=[0,0,0,0])
        self.assertEqual(live.hud(value)['hud_hp_fill'],0)

    def test_recovery_reads_the_updated_owned_report(self):
        with tempfile.TemporaryDirectory(dir=live.world.PROJECT/'build') as directory:
            project=Path(directory);(project/'build').mkdir();source=project/'build/recover.json'
            source.write_text(json.dumps(dict(success=True,recovery_success=True,cleanup_results=[True,True])),encoding='utf-8')
            stale=project/'build/resultado-world-live-android.json';stale.write_text('{"success":false}',encoding='utf-8')
            with patch.object(live.world,'PROJECT',project),patch.object(live.world,'PhoneWorld'),patch.object(live.world,'TemporaryWorldAccount'),patch.object(live.world,'main',return_value=0),patch.object(sys,'argv',['hud','--potions','--recover',str(source)]):
                self.assertEqual(live.main(),0)
            result=json.loads((project/'build/hito43-hud-potions.json').read_bytes());self.assertTrue(result['recovery_success']);self.assertEqual(result['cleanup_results'],[True,True])
            self.assertFalse(json.loads(stale.read_bytes())['success'])
if __name__=='__main__':unittest.main()
