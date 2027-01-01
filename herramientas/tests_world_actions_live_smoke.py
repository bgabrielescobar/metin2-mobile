import unittest
from unittest.mock import patch
import world_actions_live_smoke as w
class WorldActionEvidence(unittest.TestCase):
    def test_enemy_dying_before_last_swing_only_permits_loot_checks(self):
        raw=dict(combat_active=False,combat_combo_motions_sent=4,combat_attacks_queued=3,
                 combat_selected_contacts=3,combat_other_contacts=0)
        v=dict(combat_attacks_sent=3,target_selected=False,combat_enemy_deaths=1,combat_target_damage_packets=2)
        complete=w.WorldActionsPhone.encounter_complete
        self.assertTrue(complete(raw,v,15))
        self.assertFalse(w.combo.ComboPhone.encounter_complete(raw,v,15))
        for field,value in [('combat_enemy_deaths',0),('combat_target_damage_packets',0),('target_selected',True)]:
            self.assertFalse(complete(raw,dict(v,**{field:value}),15))
        for field,value in [('combat_other_contacts',1),('combat_active',True),('combat_attacks_queued',4)]:
            self.assertFalse(complete(dict(raw,**{field:value}),v,15))

    def state(self):return dict({k:False for k in w.FLAGS},**{k:0 for k in w.COUNTS})
    def test_deleted_ground_alone_cannot_certify_reward(self):
        before=dict(pickup_rewards_observed=0,ground_removed=0,pickup_sent=0,inventory_yang=0)
        after=dict(before,pickup_sent=1,ground_removed=1,pickup_pending=False)
        self.assertFalse(w.receipt(before,after))
    def test_unrelated_gold_alone_cannot_certify_pickup(self):
        before=dict(pickup_rewards_observed=0,ground_removed=0,pickup_sent=0,inventory_yang=0)
        after=dict(before,pickup_sent=1,inventory_yang=10,pickup_pending=False)
        self.assertFalse(w.receipt(before,after))
    def test_paired_gold_receipt_is_accepted(self):
        before=dict(pickup_rewards_observed=0,ground_removed=0,pickup_sent=0,inventory_yang=0)
        after=dict(before,pickup_rewards_observed=1,pickup_sent=1,ground_removed=1,inventory_yang=10,pickup_pending=False)
        self.assertTrue(w.receipt(before,after))
    def test_pending_pickup_is_not_complete(self):
        before=dict(pickup_rewards_observed=0,ground_removed=0,pickup_sent=0,inventory_yang=0)
        after=dict(before,pickup_rewards_observed=1,pickup_sent=1,ground_removed=1,inventory_yang=10,pickup_pending=True)
        self.assertFalse(w.receipt(before,after))
    def test_invalid_boolean_rejected(self):
        raw=self.state();raw['revival_pending']=1
        with self.assertRaises(w.world.SmokeError):w.actions(raw)
    def test_unbounded_ground_roster_rejected(self):
        raw=self.state();raw['ground_items']=2049
        with self.assertRaises(w.world.SmokeError):w.actions(raw)
    def test_only_explicit_diagnostics_are_retained(self):
        raw=dict(self.state(),owner='sensitive',vid=123,password='sensitive')
        self.assertEqual(w.actions(raw),self.state())
    def test_dispatch_survives_world_binding(self):
        phone=w.WorldActionsPhone.__new__(w.WorldActionsPhone)
        with patch.object(w.world,'PhoneWorld',w.WorldActionsPhone),patch.object(w.battle.BASE_WORLD_PHONE,'exercise_target',side_effect=w.world.SmokeError('ORIGINAL_CALLED')) as base:
            with self.assertRaisesRegex(w.world.SmokeError,'ORIGINAL_CALLED'):phone.exercise_target({},dict(expected_kind='enemy'),1)
            base.assert_called_once()
    def test_provocation_timeout_retains_bounded_combat_observation(self):
        phone=w.WorldActionsPhone.__new__(w.WorldActionsPhone);phone.failure_diagnostics={}
        raw=dict(self.state(),state='world',combat_hp=756,inventory_yang=0,combat_combo_step=2,combat_combo_buffered=False,
                 password='sensitive',owner='sensitive')
        validated={key:0 for key in w.COMBAT_DIAGNOSTICS}
        validated.update(target_selected=True,target_server_confirmed=True,target_kind='enemy',
                         combat_approaching=True,combat_attacks_sent=0)
        with patch.object(phone,'state',return_value=raw),patch.object(w.battle,'combat',return_value=validated),\
             patch.object(w.time,'monotonic',side_effect=(0,0,26)),patch.object(w.time,'sleep'),\
             self.assertRaisesRegex(w.world.SmokeError,'WORLD_ACTION_PROVOCATION_FAILED'):
            phone.wait_actions(lambda r:False,'WORLD_ACTION_PROVOCATION_FAILED',25,attack_before=0)
        evidence=phone.failure_diagnostics['world_actions']
        self.assertEqual(evidence['combat']['attacks_before'],0)
        self.assertEqual(evidence['combat']['combat_attacks_sent'],0)
        self.assertTrue(evidence['combat']['combat_approaching'])
        self.assertEqual(evidence['combat']['combat_combo_step'],2)
        self.assertFalse(evidence['combat']['combat_combo_buffered'])
        self.assertNotIn('password',str(phone.failure_diagnostics))
        self.assertNotIn("'owner'",str(phone.failure_diagnostics))
    def test_reentry_allows_live_world_observation_counters(self):
        phone=w.WorldActionsPhone.__new__(w.WorldActionsPhone);phone.cycle_test=dict(yang_after=0,final_items=[])
        raw=dict(self.state(),inventory_yang=0)
        for key in ('actor_attack_approaches','actors_replaced','actors_synced','ground_models_loaded','ground_visible',
                    'ground_draws','ground_culled','ground_budget_culls','ground_gpu_bytes'):raw[key]=3
        with patch.object(phone,'state',return_value=raw),patch.object(w.inv,'safe_inventory',return_value={'inventory_items':[]}),\
             patch.object(w.combo.ComboPhone,'capture_npc',return_value=None):
            phone.capture_npc('combate-reentrada')
        self.assertTrue(phone.cycle_test['reentry_verified'])
    def test_reentry_rejection_retains_only_changed_counter_diagnostics(self):
        phone=w.WorldActionsPhone.__new__(w.WorldActionsPhone);phone.cycle_test=dict(yang_after=0,final_items=[]);phone.failure_diagnostics={}
        raw=dict(self.state(),inventory_yang=0,pickup_pending=True)
        with patch.object(phone,'state',return_value=raw),patch.object(w.inv,'safe_inventory',return_value={'inventory_items':[]}),\
             self.assertRaisesRegex(w.world.SmokeError,'WORLD_ACTION_REENTRY_NOT_PERSISTED_OR_CLEARED'):
            phone.capture_npc('combate-reentrada')
        self.assertEqual(phone.failure_diagnostics['world_action_reentry']['unexpected'],{'pickup_pending':True})
        self.assertNotIn('final_items',str(phone.failure_diagnostics))
if __name__=='__main__':unittest.main()
