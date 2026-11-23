"""Consumable QA ownership, data bounds and deterministic reward contracts."""
import unittest
from unittest.mock import patch
import consumables_live_smoke as live
import tests_inventory_live_smoke as fixtures

class ConsumableGuards(unittest.TestCase):
    def account(self):
        a=live.ConsumableAccount.new();a.fresh_created_in_this_run=a.fixture_applied=a.qa_funded=True
        a.fixture_name='npc_vendor';a.player_id=121;a.account_id=120;return a
    def state(self):
        v=fixtures.InventoryGuards().state();v['inventory_sent_by_kind']=[0]*9
        v.update(inventory_hp=1,inventory_max_hp=600,inventory_sp=1,inventory_max_sp=200,inventory_move_speed=100)
        return v
    def test_vitals_update_binds_full_unused_owner(self):
        a=self.account();record=('120',a.login,'*'+'A'*40,a.social,a.marker)
        with patch.object(a,'owned_record',return_value=record),patch.object(live.world.auth,'rows',return_value=[['1']]) as query:
            a.prepare_vitals()
        sql=query.call_args.args[0]
        for text in ('SET p.hp=1,p.mp=1','p.id=121','p.account_id=120','p.level=1','p.job=0','p.playtime=0','p.gold=10000','p.hp>1','p.mp>1',
            'p.x=477400','p.y=953100','p.map_index=1','pi.pid1=p.id','pi.pid2=0','pi.pid3=0','pi.pid4=0','pi.empire=1',
            "p.name='%s'"%a.character_name,"a.login='%s'"%a.login,"a.password='%s'"%record[2],"a.social_id='%s'"%a.social,"a.email='%s'"%a.marker):self.assertIn(text,sql)
        self.assertTrue(a.qa_vitals);self.assertNotIn(a.password,str(a.metadata()))
    def test_selected_or_reused_fixture_cannot_be_modified(self):
        for field,value in (('selection_attempted',True),('qa_funded',False),('fresh_created_in_this_run',False),('fixture_applied',False),('removed',True),('delete_confirmed',True),('fixture_name','enemy_dog')):
            a=self.account();setattr(a,field,value)
            with self.subTest(field=field),patch.object(live.world.auth,'rows') as query,self.assertRaises(live.world.SmokeError):a.prepare_vitals()
            query.assert_not_called()
    def test_failed_vitals_cas_never_marked_success(self):
        a=self.account();record=('120',a.login,'*'+'A'*40,a.social,a.marker)
        with patch.object(a,'owned_record',return_value=record),patch.object(live.world.auth,'rows',return_value=[['0']]),self.assertRaises(live.world.SmokeError):a.prepare_vitals()
        self.assertFalse(getattr(a,'qa_vitals',False))
    def test_point_and_counter_bounds(self):
        live.safe_consumables(self.state())
        for key,value in (('inventory_hp',True),('inventory_sp',-1),('inventory_max_hp',10000001),('inventory_sent_by_kind',[0]*8)):
            v=self.state();v[key]=value
            with self.subTest(key=key),self.assertRaises(live.world.SmokeError):live.safe_consumables(v)
    def test_diagnostics_drop_private_fields(self):
        v=self.state();v.update(player_name='private',owner_id=999)
        result=live.safe_consumables(v);self.assertNotIn('player_name',result);self.assertNotIn('owner_id',result)
    def test_apprentice_rewards_include_original_plus_five_gear(self):
        self.assertEqual(live.expected_rewards(),{50188:1,27051:20,27052:10,27053:5,27054:5,15:1,11205:1})
if __name__=='__main__':unittest.main()
