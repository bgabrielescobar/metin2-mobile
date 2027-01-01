import json,re,unittest
from unittest.mock import Mock,patch
import skills_live_smoke as live
from world_live_smoke import safe_probe,SmokeError
from skill_assets import PROJECT,GAME,root,files

class SkillFixtures(unittest.TestCase):
    def account(self):
        a=live.SkillAccount('m2qa6.'+'a'*32+'@local.invalid','ExamplePassword1','1234567',Mock())
        a.fresh_created_in_this_run=True;a.selection_attempted=False;a.player_id=101;a.account_id=202
        a.owned_record=Mock(return_value=('202',a.login,'*'+'A'*40,'1234567',a.marker))
        return a
    def test_owned_cold_seed_is_bounded(self):
        a=self.account()
        with patch.object(live.world.TemporaryWorldAccount,'place_actor_fixture'),patch.object(live.world.auth,'rows',return_value=[['1']]) as rows:
            a.place_actor_fixture('npc_vendor',{})
        sql=rows.call_args.args[0]
        for required in ('p.level=5,p.skill_group=1,p.skill_point=4','p.level=1','p.job=0','p.playtime=0','p.skill_group=0','p.skill_point=0','p.id=101','p.account_id=202','a.password=','a.social_id=','a.email=','pi.pid1=p.id','pi.pid2=0','pi.empire=1'):
            self.assertIn(required,sql)
        for forbidden in ('skill_level=','gmlevel','p.gold=','p.st=','p.ht='):self.assertNotIn(forbidden,sql)
        self.assertTrue(a.qa_skill_fixture)
    def test_selected_character_never_seeded(self):
        a=self.account();a.selection_attempted=True
        with patch.object(live.world.TemporaryWorldAccount,'place_actor_fixture'),patch.object(live.world.auth,'rows') as rows:
            with self.assertRaises(SmokeError):a.place_actor_fixture('npc_vendor',{})
            rows.assert_not_called()
    def test_changed_identity_never_seeded(self):
        a=self.account();a.owned_record.side_effect=SmokeError('changed')
        with patch.object(live.world.TemporaryWorldAccount,'place_actor_fixture'),patch.object(live.world.auth,'rows') as rows:
            with self.assertRaises(SmokeError):a.place_actor_fixture('npc_vendor',{})
            rows.assert_not_called()
    def test_failed_compare_and_swap_stays_recoverable(self):
        a=self.account()
        with patch.object(live.world.TemporaryWorldAccount,'place_actor_fixture'),patch.object(live.world.auth,'rows',return_value=[['0']]):
            with self.assertRaises(SmokeError):a.place_actor_fixture('enemy_dog',{})
        self.assertTrue(a.qa_skill_fixture);a.checkpoint.assert_called_once()
    def test_level_five_delete_requires_explicit_fixture(self):
        value=dict(success=True,secure=True,auth_secure=True,state='roster',code='CHARACTER_DELETED',deleted=True,level=5,qa_player_id=101)
        with self.assertRaises(SmokeError):safe_probe(value,'--qa-delete')
        self.assertEqual(safe_probe(value,'--qa-delete',5)['level'],5)
    def test_discovery_allows_level_five_only_for_owned_fixture(self):
        a=self.account();a.player_fingerprint=None
        rows=[['101',a.character_name,'5','0']]
        with patch.object(live.world.auth,'rows',return_value=rows):
            with self.assertRaises(SmokeError):a.discover_character()
        a.qa_skill_fixture=True
        with patch.object(live.world.auth,'rows',side_effect=[rows,[['101','0','0','0','1']]]):self.assertTrue(a.discover_character())
    def test_original_skill_assets_are_complete(self):
        m,entries=files(root());self.assertEqual(len(entries),13);self.assertEqual(len(m['files']),12)
        self.assertFalse(m['source_assets_modified'])
    def test_public_snapshot_contains_no_player_tables(self):
        m=json.loads((PROJECT/'dependencias/habilidades-guerrero/reglas-publicas.json').read_text(encoding='utf-8'))
        mapping=(GAME/'server-src/src/game/skill.cpp').read_text(encoding='utf-8-sig')
        points=(GAME/'server-src/src/game/char.h').read_text(encoding='utf-8-sig')
        rules=(PROJECT/'compartido/include/m2/net/Skills.h').read_text(encoding='utf-8-sig')
        for name,point,id,group in (('ATT_GRADE',95,4,1),('DEF_GRADE',96,19,2)):
            self.assertRegex(mapping,r'"'+name+r'"\s*,\s*POINT_'+name+r'_BONUS')
            self.assertRegex(points,r'POINT_'+name+r'_BONUS\s*,\s*//\s*'+str(point))
            self.assertIn('{%d,%d,%d,%d,'%(id,id,group,point),rules)
        item_source=(GAME/'server-src/src/game/char_item.cpp').read_text(encoding='utf-8-sig')
        wear=item_source[item_source.index('void CHARACTER::SetWear('):item_source.index('void CHARACTER::ClearItem(')]
        self.assertIn('!item && bCell == WEAR_WEAPON',wear)
        self.assertIn('RemoveAffect(SKILL_GEOMKYUNG)',wear)
        clear=item_source[item_source.index('void CHARACTER::ClearItem('):item_source.index('bool CHARACTER::IsEmptyItemGrid(')]
        self.assertIn('item->RemoveFromCharacter()',clear)
        self.assertIn('SetWear(GetCell() - INVENTORY_MAX_NUM, NULL)',(GAME/'server-src/src/game/item.cpp').read_text(encoding='utf-8-sig'))
        self.assertFalse(m['contains_account_data']);self.assertEqual([int(r[0]) for r in m['skills']],[3,4,19])
        self.assertEqual([r[3] for r in m['skills']],['50+140*k','100+200*k','80+220*k'])
        self.assertEqual([r[4] for r in m['skills']],['63+10*k','30+10*k','63+10*k'])
        for _,row in m['power']:
            self.assertEqual([int(v) for v in row.split()][:5],[0,5,6,8,10])

if __name__=='__main__':unittest.main()
