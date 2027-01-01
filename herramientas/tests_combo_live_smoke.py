import unittest
from unittest.mock import patch
import combo_live_smoke as c
class ComboDispatch(unittest.TestCase):
    def test_disappearing_target_does_not_tap_underlying_hud(self):
        phone=object.__new__(c.ComboPhone)
        phone.state=lambda _:dict(target_selected=False)
        with patch.object(c.battle.BattlePhone,'tap',side_effect=c.world.SmokeError('ANDROID_CONTROL_INVALID')) as tap:
            phone.tap('world_target_close')
            self.assertEqual(tap.call_count,1)

    def test_retry_missing_geometry_but_never_repeat_dispatched_input(self):
        phone=object.__new__(c.ComboPhone)
        phone.state=lambda _:{}
        with patch.object(c.battle.BattlePhone,'tap',side_effect=[c.world.SmokeError('ANDROID_CONTROL_INVALID'),None]) as tap:
            phone.tap('world_back')
            self.assertEqual(tap.call_count,2)
        for control,reason in [('touch_attack','ANDROID_CONTROL_INVALID'),('world_back','ANDROID_OPERATION_FAILED')]:
            with patch.object(c.battle.BattlePhone,'tap',side_effect=c.world.SmokeError(reason)) as tap:
                with self.assertRaises(c.world.SmokeError):phone.tap(control)
                self.assertEqual(tap.call_count,1)

    def test_dead_target_is_distinct_from_missing_damage_and_unsent_hits(self):
        raw=dict(combat_active=False,combat_combo_motions_sent=4,combat_attacks_queued=3,
                 combat_selected_contacts=3,combat_other_contacts=0)
        v=dict(target_selected=False,combat_enemy_deaths=1,combat_attacks_sent=3,combat_target_damage_packets=2)
        self.assertFalse(c.completed(raw,v,15))
        self.assertEqual(c.incomplete_reason(raw,v,15),'COMBO_FEWER_CONTACTS_WITH_TARGET_DEAD')
        raw['combat_attacks_queued']=4
        self.assertEqual(c.incomplete_reason(raw,v,15),'COMBO_CHAIN_INCOMPLETE')
        v['combat_target_damage_packets']=0
        self.assertEqual(c.incomplete_reason(raw,v,15),'COMBO_LINKED_DAMAGE_NOT_OBSERVED')
    def test_contacts_are_diagnostics_and_cannot_replace_server_damage(self):
        raw=dict(combat_active=False,combat_combo_motions_sent=4,combat_selected_contacts=1,combat_other_contacts=3)
        samples=[]
        for t in (0,10,20):
            if t==20:raw.update(combat_selected_contacts=2,combat_other_contacts=2)
            c.record_touch_sample(samples,raw,t)
        self.assertEqual([(s['combat_selected_contacts'],s['combat_other_contacts']) for s in samples],[(1,3),(2,2)])
        v=dict(target_selected=True,combat_enemy_deaths=1,combat_attacks_sent=4,combat_target_damage_packets=0)
        self.assertFalse(c.completed(raw,v,15))
        v['combat_target_damage_packets']=1
        self.assertTrue(c.completed(raw,v,15))
    def test_original_dispatch_survives_world_binding(self):
        phone=c.ComboPhone.__new__(c.ComboPhone)
        with patch.object(c.world,'PhoneWorld',c.ComboPhone),patch.object(c.battle.BASE_WORLD_PHONE,'exercise_target',side_effect=c.world.SmokeError('ORIGINAL_CALLED')) as base:
            with self.assertRaisesRegex(c.world.SmokeError,'ORIGINAL_CALLED'):phone.exercise_target({},dict(expected_kind='enemy'),1)
            base.assert_called_once()
    def test_cleanup_only_on_device_used_for_combo_even_if_session_close_fails(self):
        phone=c.ComboPhone.__new__(c.ComboPhone)
        phone.touch_device=('adb','emulator-5584')
        with patch.object(c.battle.BattlePhone,'close',side_effect=RuntimeError('session')),patch.object(c.subprocess,'run') as run:
            with self.assertRaisesRegex(RuntimeError,'session'):
                phone.close()
            phone.close_combo_touch()
            run.assert_called_once_with(['adb','-s','emulator-5584','shell','rm','-f','/data/local/tmp/m2-combo-touches.jar'],
                                        capture_output=True,timeout=20,check=True)
    def test_no_device_cleanup_without_upload(self):
        phone=c.ComboPhone.__new__(c.ComboPhone)
        with patch.object(c.subprocess,'run') as run:
            phone.close_combo_touch()
            run.assert_not_called()
    def test_touch_samples_distinguish_clicks_from_accepted_inputs(self):
        rows=[]
        state=dict(touch_attack_clicks=1,combat_combo_inputs=0,name="ignored",combat_starts="invalid")
        c.record_touch_sample(rows,state,20)
        c.record_touch_sample(rows,state,30)
        c.record_touch_sample(rows,dict(state,touch_attack_clicks=2),40)
        self.assertEqual(rows,[dict(elapsed_ms=20,touch_attack_clicks=1,combat_combo_inputs=0),
                               dict(elapsed_ms=40,touch_attack_clicks=2,combat_combo_inputs=0)])
        for i in range(150):c.record_touch_sample(rows,dict(state,combat_combo_inputs=i),i+50)
        self.assertEqual(len(rows),100)
    def test_target_loss_is_recorded_even_if_no_attack_is_sent(self):
        rows=[]
        state=dict(combat_combo_motions_sent=4,combat_attacks_sent=3,combat_enemy_deaths=0,
                   target_selected=True,target_server_confirmed=True,target_vid=12345)
        c.record_touch_sample(rows,state,100)
        c.record_touch_sample(rows,dict(state,target_selected=False,combat_enemy_deaths=1),150)
        self.assertEqual(len(rows),2)
        self.assertNotIn('target_vid',rows[0])
        self.assertFalse(rows[1]['target_selected'])
        self.assertEqual(rows[1]['combat_enemy_deaths'],1)
        self.assertFalse(c.completed(dict(combat_active=False,combat_combo_motions_sent=4),
                                     dict(rows[1],combat_target_damage_packets=2),15))
    def test_retry_transfer_does_not_duplicate_touches(self):
        phone=c.ComboPhone.__new__(c.ComboPhone)
        phone.adb='adb'
        phone.serial='emulator-5584'
        with patch.object(c,'TOUCHES','test.jar',create=True),patch.object(phone,'command',side_effect=[c.subprocess.TimeoutExpired('push',20),None]) as upload,patch.object(c.subprocess,'Popen') as launch:
            phone.start_combo_touch(1,2)
            self.assertEqual(upload.call_count,2)
            self.assertEqual(upload.call_args_list[0].args,upload.call_args_list[1].args)
            launch.assert_called_once()
    def test_hold_requires_a_single_press_during_second_step_and_release(self):
        missed=[dict(touch_attack_held=True,combat_combo_step=1),
                dict(touch_attack_held=False,combat_combo_step=4)]
        self.assertFalse(c.observed_hold(missed))
        self.assertTrue(c.observed_hold(missed[:1]+[dict(touch_attack_held=True,combat_combo_step=2)]))
        raw=dict(combat_combo_inputs=0,touch_attack_held=False)
        samples=[dict(touch_attack_held=True,combat_combo_step=2)]
        event=dict(held=True,touches=1)
        self.assertTrue(c.input_verified(raw,samples,event,True))
        self.assertFalse(c.input_verified(raw,samples,event,False))
        self.assertFalse(c.input_verified(raw,[],event,True))
        self.assertFalse(c.input_verified(dict(raw,touch_attack_held=True),samples,event,True))
        self.assertFalse(c.input_verified(raw,samples,dict(event,touches=2),True))
    def test_invalid_touch_does_not_inject(self):
        phone=c.ComboPhone.__new__(c.ComboPhone);phone.command=lambda *a,**k:self.fail('invalid touch injected')
        with self.assertRaises(c.world.SmokeError):phone.attack_point(dict(world_attack=[-2,0,5,5],surface=[100,100]))
    def test_target_invalidation_finishes_only_after_linked_real_hits(self):
        raw=dict(combat_active=False,combat_combo_motions_sent=2);v=dict(target_selected=False,combat_enemy_deaths=0,combat_attacks_sent=2,combat_target_damage_packets=2)
        self.assertTrue(c.completed(raw,v,3));v['combat_attacks_sent']=1;self.assertFalse(c.completed(raw,v,3))
    def test_restarted_pair_does_not_count_as_four_distinct_steps(self):
        raw=dict(combat_active=False,combat_combo_motions_sent=4)
        v=dict(target_selected=False,combat_enemy_deaths=2,combat_attacks_sent=4,combat_target_damage_packets=2)
        self.assertFalse(c.completed(raw,v,3))
        self.assertFalse(c.completed(raw,v,7))
        self.assertTrue(c.completed(raw,v,15))
    def test_living_target_does_not_certify_an_interrupted_combo(self):
        raw=dict(combat_active=False,combat_combo_motions_sent=2);v=dict(target_selected=True,combat_enemy_deaths=0,combat_attacks_sent=2,combat_target_damage_packets=2)
        self.assertFalse(c.completed(raw,v,3))
if __name__=='__main__':unittest.main()
