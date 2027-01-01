import json,shutil,tempfile,unittest
from pathlib import Path
from offensive_assets import PROJECT,GAME,root,files,block,disk_path
from offensive_live_smoke import SpinAccount,SpinPhone
from unittest.mock import Mock
from skills_live_smoke import SkillAccount

class OffensiveAssets(unittest.TestCase):
    def changed(self,mutate):
        with tempfile.TemporaryDirectory(prefix='m2-spin-') as temporary:
            target=Path(temporary)/'assets';shutil.copytree(root(),target);mutate(target)
            with self.assertRaises(ValueError):files(target)
    def test_original_assets_and_source_event(self):
        m,entries=files(root());self.assertEqual(len(entries),5);self.assertEqual(len(m['files']),4)
        self.assertEqual(m['event'],dict(start=.992701,duration=.2,radius=200,max_victims=12))
        for pack in ('pc','pc2'):
            source=disk_path('ymir work/'+pack+'/warrior/skill/palbang.msa').read_text(encoding='utf-8-sig')
            event=block(source,'Event02')
            for line in ('StartingTime         0.992701','DuringTime           0.200000','Radius           200.000000'):self.assertIn(line,event)
    def test_modified_event_is_rejected(self):
        def mutate(target):
            p=target/'manifest.json';m=json.loads(p.read_text(encoding='utf-8'));m['event']['radius']=20000;p.write_text(json.dumps(m),encoding='utf-8')
        self.changed(mutate)
    def test_changed_clip_is_rejected(self):
        self.changed(lambda t:(t/'race0/palbang.m2bones').write_bytes(b'changed'))
    def test_escape_path_is_rejected(self):
        def mutate(target):
            p=target/'manifest.json';m=json.loads(p.read_text(encoding='utf-8'));m['files'][0]['file']='../escape';p.write_text(json.dumps(m),encoding='utf-8')
        self.changed(mutate)
    def test_missing_hand_track_is_rejected(self):
        self.changed(lambda t:(t/'race4/palbang.m2attach').unlink())
    def test_dead_target_never_clicks_stale_ground_coordinate(self):
        phone=object.__new__(SpinPhone);phone.state=Mock(return_value=dict(target_selected=False,target_clears=0));phone.tap_target=Mock()
        result=dict(offensive_test={},target_test={});phone.clear_target(result,10)
        phone.tap_target.assert_not_called();self.assertTrue(result['target_test']['deselection_verified'])
    def test_living_target_closes_its_visible_hud_once(self):
        phone=object.__new__(SpinPhone);phone.state=Mock(side_effect=[dict(target_selected=True),dict(target_selected=False),dict(target_clears=1)]);phone.tap_target=Mock()
        result=dict(offensive_test={},target_test={});phone.clear_target(result,10)
        phone.tap_target.assert_called_once_with('world_target_close');self.assertEqual(result['target_test']['clear_requests_sent'],1)
    def test_public_server_rules_and_owned_fixture_doctrines(self):
        m=json.loads((PROJECT/'dependencias/giros-android/reglas-publicas.json').read_text(encoding='utf-8'))
        row=m['skill'][0];self.assertEqual(len(m['skill']),1);self.assertFalse(m['contains_account_data'])
        self.assertEqual(row[:9],['2','1','0','50+130*k','15','ATTACK,USE_MELEE_DAMAGE','12','0','200'])
        damage_source=(GAME/'server-src/src/game/char_battle.cpp').read_text(encoding='utf-8-sig')
        self.assertRegex(damage_source,r'if\s*\(type == DAMAGE_TYPE_POISON\)\s*damageFlag = DAMAGE_POISON;\s*else\s*damageFlag = DAMAGE_NORMAL;')
        self.assertEqual(SpinAccount.fixture_skill_groups,{'npc_vendor':1,'enemy_dog':1})
        self.assertEqual(SkillAccount.fixture_skill_groups,{'npc_vendor':1,'enemy_dog':2})

if __name__=='__main__':unittest.main()
