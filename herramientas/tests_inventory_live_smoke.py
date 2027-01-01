import copy,unittest
from unittest.mock import patch
import inventory_live_smoke as live
import tests_world_live_smoke as fixtures

class InventoryGuards(unittest.TestCase):
    def state(self):
        value=fixtures.TargetGuards().initial()
        value.update({k:False for k in live.npc.FLAGS});value.update({k:0 for k in live.npc.COUNTS});value['item_labels_sha256']='d'*64
        value.update(inventory_open=True,inventory_ready=True,inventory_action_pending=False,sale_quote_ready=False,
            inventory_page=0,inventory_selected=-1,item_confirmation=0,inventory_capacity=90,inventory_rank=0,inventory_yang=10000,
            inventory_stacks=1,inventory_revision=1,inventory_sets=1,inventory_updates=0,inventory_deletes=0,inventory_icons=1,
            inventory_action_kind=0,inventory_actions_sent=0,inventory_actions_completed=0,inventory_actions_rejected=0,inventory_action_timeouts=0,
            sale_quote_total=0,inventory_sent_by_kind=[0]*8,inventory_items=[dict(window=1,cell=0,vnum=19,count=1,sockets=[0]*6,attributes=[[0,0] for _ in range(7)])])
        return value
    def account(self):
        a=live.CoinAccount.new();a.fresh_created_in_this_run=a.fixture_applied=True;a.fixture_name='npc_vendor';a.player_id=121;a.account_id=120
        return a
    def record(self,a):return ('120',a.login,'*'+'A'*40,a.social,a.marker)
    def test_state_keeps_real_details_and_omits_identities(self):
        v=self.state();v.update(player_name='private',owner_id=123);out=live.safe_inventory(v)
        self.assertEqual(out['inventory_items'],v['inventory_items']);self.assertNotIn('player_name',out);self.assertNotIn('owner_id',out)
    def test_sale_mark_bounds(self):
        value=self.state()
        value.update(sale_marks=8,sale_stacks=8,sale_units=2040)
        self.assertEqual(live.safe_inventory(value)['sale_marks'],8)
        for key,bad in [('sale_marks',9),('sale_marks',True),('sale_stacks',46),('sale_units',-1)]:
            with self.assertRaises(live.world.SmokeError):
                live.safe_inventory(dict(value,**{key:bad}))

    def test_pc_contract(self):
        from commerce_parity import pc_contract
        self.assertIn("uimultisell.py",pc_contract())

    def test_rejects_duplicate_or_out_of_bounds_positions(self):
        for change in ('duplicate','window','cell'):
            v=self.state()
            if change=='duplicate':v['inventory_items']*=2
            if change=='window':v['inventory_items'][0]['window']=3
            if change=='cell':v['inventory_items'][0]['cell']=348
            with self.subTest(change=change),self.assertRaises(live.world.SmokeError):live.safe_inventory(v)
    def test_rejects_wrong_count_sockets_attributes_and_private_fields(self):
        for field,value in (('count',256),('sockets',[0]*3),('attributes',[[1,32768]]*7),('owner_id',1)):
            v=self.state();v['inventory_items'][0][field]=value
            with self.subTest(field=field),self.assertRaises(live.world.SmokeError):live.safe_inventory(v)
    def test_boolean_cannot_replace_integer_or_confirmation(self):
        for key in ('inventory_yang','inventory_capacity','inventory_action_kind','item_confirmation'):
            v=self.state();v[key]=True
            with self.subTest(key=key),self.assertRaises(live.world.SmokeError):live.safe_inventory(v)
    def test_funding_binds_full_owner_and_unused_fixture(self):
        a=self.account();queries=[]
        def rows(sql):
            queries.append(sql)
            if sql.startswith('SELECT gold'):return [['0']]
            for token in ('p.id=121','p.account_id=120','p.level=1','p.job=0','p.playtime=0','p.gold=0','p.x=477400','p.y=953100',
                "p.name='%s'"%a.character_name,"a.login='%s'"%a.login,"a.email='%s'"%a.marker,"a.password='%s'"%self.record(a)[2],
                "a.social_id='%s'"%a.social,'pi.pid1=p.id','pi.pid2=0','pi.pid3=0','pi.pid4=0','pi.empire=1'):self.assertIn(token,sql)
            return [['1']]
        with patch.object(a,'owned_record',return_value=self.record(a)),patch.object(live.world.auth,'rows',side_effect=rows):a.fund_inventory_qa()
        self.assertEqual(sum(q.startswith('UPDATE ') for q in queries),1)
        self.assertNotIn(a.password,str(a.metadata()));self.assertNotIn(a.social,str(a.metadata()))
    def test_selected_or_unowned_characters_cannot_be_funded(self):
        for flag,value in (('selection_attempted',True),('fresh_created_in_this_run',False),('fixture_applied',False),('fixture_name','enemy_dog'),('removed',True)):
            a=self.account();setattr(a,flag,value)
            with self.subTest(flag=flag),patch.object(live.world.auth,'rows') as query,self.assertRaises(live.world.SmokeError):a.fund_inventory_qa()
            query.assert_not_called()
    def test_funding_cas_failure_never_passes(self):
        a=self.account()
        with patch.object(a,'owned_record',return_value=self.record(a)),patch.object(live.world.auth,'rows',side_effect=[[['0']],[['0']]]),self.assertRaises(live.world.SmokeError):a.fund_inventory_qa()
    def test_unexpected_existing_funds_rejected_before_update(self):
        for value in ('10000','99999','-1','not-a-number'):
            a=self.account()
            with self.subTest(value=value),patch.object(a,'owned_record',return_value=self.record(a)),patch.object(live.world.auth,'rows',return_value=[[value]]) as query,self.assertRaises(live.world.SmokeError):a.fund_inventory_qa()
            self.assertEqual(query.call_count,1)
if __name__=='__main__':unittest.main()
