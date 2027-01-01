"""Ownership, recovery and cache-eviction QA guards; no database or ADB I/O."""
import json
import itertools
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch
import world_live_smoke as live


class CheckpointTests(unittest.TestCase):
    def test_windows_transient_lock(self):
        with patch.object(live.sys,'platform','win32'), patch.object(live.time,'sleep') as sleep, patch.object(Path,'replace',side_effect=[PermissionError(),None]) as move:
            live.replace_checkpoint(Path('new'),Path('report'))
            self.assertEqual(move.call_count,2)
            sleep.assert_called_once_with(.05)

    def test_persistent_lock_is_reported(self):
        with patch.object(live.sys,'platform','win32'), patch.object(live.time,'sleep'), patch.object(Path,'replace',side_effect=PermissionError()) as move:
            with self.assertRaises(PermissionError):
                live.replace_checkpoint(Path('new'),Path('report'))
            self.assertEqual(move.call_count,6)


class LoginScreenTests(unittest.TestCase):
    def phone(self, *pages):
        from unittest.mock import Mock
        phone=Mock()
        phone.state.side_effect=[dict(process_id=pid,page=page) for pid,page in pages]
        return phone

    def test_delayed_title_tap_is_sent_only_once(self):
        phone=self.phone((12,0),(12,0),(12,2))
        with patch.object(live.time,'sleep'):
            live.PhoneWorld.await_login_screen(phone,12)
        phone.tap.assert_called_once_with('python_button')
        phone.require_visible.assert_called_once()

    def test_other_process_or_page_does_not_proceed(self):
        for page in [(13,2),(12,4)]:
            phone=self.phone(page)
            with self.assertRaises(live.SmokeError):
                live.PhoneWorld.await_login_screen(phone,12)
            phone.tap.assert_not_called()

    def test_timeout_does_not_repeat_touch(self):
        phone=self.phone((12,0))
        with patch.object(live.time,'sleep'), patch.object(live.time,'monotonic',side_effect=[0,0,6]):
            with self.assertRaises(live.SmokeError):
                live.PhoneWorld.await_login_screen(phone,12)
        phone.tap.assert_called_once_with('python_button')


class LoadingDiagnosticsTests(unittest.TestCase):
    def test_only_known_counters_and_stages_are_kept(self):
        data=dict(terrain_entry_stage="actors",character_loaded=True,character_draws=4,
                  terrain_entry_cells_uploaded=-1,animation_changes=True,player_name="private")
        self.assertEqual(live.loading_diagnostics(data),
                         dict(stage="actors",character_loaded=True,character_draws=4))
        self.assertEqual(live.loading_diagnostics(dict(terrain_entry_stage="unknown")),{})


class WorldGuards(unittest.TestCase):
    def account(self):
        account=live.TemporaryWorldAccount('m2qa6.'+'a'*32+'@local.invalid','FixturePass12345','1234567')
        account.account_id=120;account.player_id=121;account.insert_attempted=True
        account.create_attempted=True
        account.player_fingerprint=live.character_stamp(121,120,account.character_name)
        return account

    def record(self,account):
        return ['120',account.login,live.password_hash(account.password),account.social,account.marker]

    def result(self,**overrides):
        value=dict(success=True,secure=True,auth_secure=True,state='roster',code='QA_DELETE_SUCCESS',
                   created=False,deleted=True,level=1,qa_player_id=121)
        value.update(overrides);return value

    def test_metadata_contains_no_credentials_or_character_name(self):
        account=self.account();text=json.dumps(account.metadata())
        for secret in (account.login,account.password,account.social,account.character_name,live.password_hash(account.password)):
            self.assertNotIn(secret,text)
        self.assertIn(account.marker,text)
        self.assertEqual(account.metadata()['qa_account_id'],120)

    def test_account_fingerprint_rejects_changed_password_or_social(self):
        account=self.account();record=self.record(account)
        for index,replacement in ((2,live.password_hash('OtherPass12345')),(3,'7654321')):
            changed=list(record);changed[index]=replacement
            with patch.object(live.auth,'rows',return_value=[changed]) as rows:
                with self.assertRaisesRegex(live.SmokeError,'OWNERSHIP_CHANGED'):account.owned_record()
            self.assertTrue(all(call.args[0].startswith('SELECT ') for call in rows.call_args_list))

    def test_owned_record_requires_unique_marker_and_exact_id(self):
        account=self.account();record=self.record(account)
        for records in ([],[record,record],[['999']+record[1:]]):
            with patch.object(live.auth,'rows',return_value=records):
                with self.assertRaises(live.SmokeError):account.owned_record()

    def test_recovery_roundtrip_keeps_only_metadata(self):
        account=self.account();restored=live.recover_account(account.metadata(),lambda:None)
        self.assertEqual(restored.marker,account.marker)
        self.assertEqual(restored.character_name,account.character_name)
        self.assertEqual(restored.player_id,121)
        self.assertEqual(restored.fingerprints,account.fingerprints)
        self.assertNotEqual(restored.password,account.password)

    def test_recovery_rejects_untrusted_ids_flags_and_markers(self):
        for field,value in (('qa_account_id',True),('qa_player_id',-1),('create_attempted',1),
                            ('ownership_marker',"anything' OR1=1"),('account_fingerprints',['not-a-stamp'])):
            metadata=self.account().metadata();metadata[field]=value
            with self.assertRaises(live.SmokeError):live.recover_account(metadata,lambda:None)

    def test_password_reset_checkpoints_both_stamps_before_guarded_update(self):
        account=self.account();snapshots=[];account.checkpoint=lambda:snapshots.append(list(account.fingerprints))
        record=self.record(account)
        def sql(statement):
            self.assertEqual(len(snapshots[-1]),2)
            for condition in ('id=120',"login='%s'"%account.login,"password='%s'"%record[2],
                              "social_id='1234567'","email='%s'"%account.marker):
                self.assertIn(condition,statement)
            return [['1']]
        with patch.object(account,'owned_record',return_value=record),patch.object(live.auth,'rows',side_effect=sql):
            account.reset_password_for_recovery()
        self.assertEqual(len(snapshots[0]),2);self.assertEqual(len(snapshots[-1]),1)
        self.assertNotEqual(account.password,'FixturePass12345')

    def test_missing_known_character_does_not_assume_cache_eviction(self):
        account=self.account()
        with patch.object(account,'absence_confirmed',return_value=False),patch.object(account,'owned_record'),\
             patch.object(account,'discover_character',return_value=False),patch.object(live,'run_probe') as probe,\
             patch.object(live.auth,'rows',return_value=[]) as rows:
            with self.assertRaisesRegex(live.SmokeError,'CACHE_EVICTION_UNCONFIRMED'):
                account.remove_after_disconnect('probe','127.0.0.1',11000,11011,2)
        probe.assert_not_called()
        self.assertTrue(all(call.args[0].startswith('SELECT ') for call in rows.call_args_list))

    def test_parent_cleanup_keeps_marker_in_atomic_ownership_condition(self):
        account=self.account()
        self.assertIn("email='%s'"%account.marker,account.ownership_where())

    def test_rejected_delete_never_reaches_sql_cleanup(self):
        account=self.account()
        with patch.object(account,'absence_confirmed',return_value=False),patch.object(account,'owned_record'),\
             patch.object(account,'discover_character',return_value=True),\
             patch.object(live,'run_probe',return_value=self.result(success=False,code='QA_NOT_OWNED')),\
             patch.object(account,'finish_deleted_character') as finish,patch.object(live.auth,'rows') as rows:
            with self.assertRaisesRegex(live.SmokeError,'PROTOCOL_DELETE_NOT_CONFIRMED'):
                account.remove_after_disconnect('probe','127.0.0.1',11000,11011,2)
        finish.assert_not_called();rows.assert_not_called();self.assertFalse(account.delete_confirmed)

    def test_delete_ack_for_another_id_never_reaches_sql_cleanup(self):
        account=self.account()
        with patch.object(account,'absence_confirmed',return_value=False),patch.object(account,'owned_record'),\
             patch.object(account,'discover_character',return_value=True),\
             patch.object(live,'run_probe',return_value=self.result(qa_player_id=999)),\
             patch.object(account,'finish_deleted_character') as finish:
            with self.assertRaises(live.SmokeError):account.remove_after_disconnect('probe','127.0.0.1',11000,11011,2)
        finish.assert_not_called()

    def test_confirmed_protocol_delete_is_checkpointed_before_sql_cleanup(self):
        account=self.account();snapshots=[];account.checkpoint=lambda:snapshots.append(account.metadata())
        with patch.object(account,'absence_confirmed',return_value=False),patch.object(account,'owned_record'),\
             patch.object(account,'discover_character',return_value=True),patch.object(live,'run_probe',return_value=self.result()),\
             patch.object(account,'finish_deleted_character') as finish,\
             patch.object(live.game.TemporaryGameAccount,'remove',return_value=True):
            self.assertTrue(account.remove_after_disconnect('probe','127.0.0.1',11000,11011,2))
        self.assertTrue(snapshots[0]['protocol_delete_confirmed']);finish.assert_called_once()
        self.assertTrue(account.removed)

    def test_sql_archive_cleanup_requires_confirmed_eviction(self):
        account=self.account()
        with patch.object(live.auth,'rows') as rows:
            with self.assertRaisesRegex(live.SmokeError,'CACHE_EVICTION_UNCONFIRMED'):account.finish_deleted_character()
        rows.assert_not_called()

    def test_interrupted_empty_index_cleanup(self):
        account=self.account();account.delete_confirmed=True
        def rows(sql):
            self.assertTrue(sql.startswith('SELECT '))
            return [] if sql.startswith('SELECT id,account_id,name') else [['0']]
        with patch.object(account,'owned_record'),patch.object(account,'verify_empty_index',return_value=[]),patch.object(live.auth,'rows',side_effect=rows):
            account.finish_deleted_character()
        with patch.object(account,'owned_record'),patch.object(account,'verify_empty_index',return_value=[]),patch.object(live.auth,'rows',side_effect=[[['0']],[['1']]]):
            with self.assertRaisesRegex(live.SmokeError,'ARCHIVE_WITHOUT_INDEX'):
                account.finish_deleted_character()

    def test_foreign_archive_blocks_delete_and_item_scope_excludes_account_warehouses(self):
        account=self.account();account.delete_confirmed=True;statements=[]
        def rows(statement):
            statements.append(statement)
            if statement.startswith('SELECT id,account_id,name'):return [['121','999',account.character_name]]
            return [['0']]
        with patch.object(account,'owned_record'),patch.object(account,'verify_empty_index',return_value=[['0']*4]),\
             patch.object(live.auth,'rows',side_effect=rows):
            with self.assertRaisesRegex(live.SmokeError,'ARCHIVE_OWNERSHIP_CHANGED'):account.finish_deleted_character()
        self.assertTrue(all(s.startswith('SELECT ') for s in statements))
        item_query=next(s for s in statements if 'player.item ' in s)
        self.assertIn('owner_id=121 AND (window<3 OR window=5 OR window=6)',item_query)
        self.assertNotIn('window=3',item_query);self.assertNotIn('window=4',item_query)

    def test_probe_uses_stdin_and_filters_identity_and_secrets(self):
        account=self.account();value=self.result(name='never-export',login_key=123,password='never-export')
        completed=subprocess.CompletedProcess([],0,stdout=json.dumps(value),stderr='')
        with patch.object(live.subprocess,'run',return_value=completed) as run:
            result=live.run_probe('probe','--qa-delete','127.0.0.1',11000,11011,account,2)
        self.assertEqual(run.call_args.args[0],['probe','--qa-delete','127.0.0.1','11000','11011'])
        self.assertEqual(run.call_args.kwargs['input'],account.login+'\n'+account.password+'\n'+account.social+'\n'+account.character_name+'\n')
        self.assertNotIn('name',result);self.assertNotIn('password',result);self.assertNotIn('login_key',result)

    def test_probe_and_world_state_reject_boolean_ids_and_path_traversal(self):
        for changes in ({'qa_player_id':True},{'level':True},{'secure':1},{'code':'bad;code'}):
            with self.assertRaises(live.SmokeError):live.safe_probe(self.result(**changes),'--qa-delete')
        value=dict(state='world',secure=True,main_character_ready=True,points_ready=True,terrain_loaded=True,
                   world_entered=True,map_name='../../other',cell_x=0,cell_y=0,vertices=9,indices=24)
        with self.assertRaises(live.SmokeError):live.safe_world_state(value)

    def phone(self):
        phone=live.PhoneWorld.__new__(live.PhoneWorld)
        phone.owns_flag=False;phone.gate_nonce='a'*32;phone.checkpoint=lambda:None
        return phone

    def test_foreign_android_gate_is_never_adopted_or_removed(self):
        phone=self.phone()
        done=subprocess.CompletedProcess([],0,stdout='',stderr='')
        foreign=subprocess.CompletedProcess([],0,stdout='different-nonce\n',stderr='')
        with patch.object(phone,'command',side_effect=[done,done,foreign]) as command:
            with self.assertRaisesRegex(live.SmokeError,'GATE_OWNERSHIP_CHANGED'):phone.recover_gate()
        self.assertFalse(phone.owns_flag)
        self.assertTrue(all('rm' not in call.args[0] for call in command.call_args_list))

    def test_owned_android_gate_can_be_recovered_by_exact_nonce(self):
        phone=self.phone();done=subprocess.CompletedProcess([],0,stdout='',stderr='')
        own=subprocess.CompletedProcess([],0,stdout=phone.gate_nonce+'\n',stderr='')
        with patch.object(phone,'command',side_effect=[done,done,own]):phone.recover_gate()
        self.assertTrue(phone.owns_flag)

    def test_prepare_rejects_existing_gate_without_overwrite(self):
        phone=self.phone();done=subprocess.CompletedProcess([],0,stdout='',stderr='')
        with patch.object(phone,'require_visible'),patch.object(phone,'verify_apk_identity'),\
             patch.object(phone,'command',return_value=done) as command:
            with self.assertRaisesRegex(live.SmokeError,'ALREADY_ENABLED'):phone.prepare()
        self.assertEqual(command.call_count,1);self.assertFalse(phone.owns_flag)

    def test_prepare_uses_exclusive_nonce_creation(self):
        phone=self.phone();calls=[]
        def command(arguments,**kwargs):
            calls.append((arguments,kwargs))
            return subprocess.CompletedProcess([],1 if arguments[-1]=='test -e files/enable-auth-qa' else 0,
                stdout='123' if 'pidof' in arguments else '',stderr='')
        with patch.object(phone,'require_visible'),patch.object(phone,'verify_apk_identity'),\
             patch.object(phone,'command',side_effect=command),patch.object(phone,'visible',return_value=True),\
             patch.object(phone,'state',return_value={'page':2,'process_id':123,'resources_loaded':True,'surface':[2340,1080]}):phone.prepare()
        writes=[call for call in calls if 'payload' in call[1]]
        self.assertEqual(len(writes),1);self.assertIn('set -C',writes[0][0][-1])
        self.assertEqual(writes[0][1]['payload'],phone.gate_nonce+'\n');self.assertTrue(phone.owns_flag)

    def test_prepare_waits_for_current_process_and_finished_resource_loading(self):
        phone=self.phone();observed=[]
        ready=dict(page=2,process_id=123,resources_loaded=True,surface=[2340,1080])
        states=iter([dict(ready,process_id=122),dict(ready,resources_loaded=False),ready])
        def state(*args):
            value=next(states,ready);observed.append(value);return value
        def command(arguments,**kwargs):
            return subprocess.CompletedProcess([],1 if arguments[-1]=='test -e files/enable-auth-qa' else 0,
                stdout='123' if 'pidof' in arguments else '',stderr='')
        with patch.object(phone,'require_visible'),patch.object(phone,'verify_apk_identity'),patch.object(phone,'command',side_effect=command),\
             patch.object(phone,'visible',return_value=True),patch.object(phone,'state',side_effect=state),patch.object(phone,'tap') as tap,patch.object(live.time,'sleep') as sleep:
            phone.prepare()
        self.assertGreaterEqual(sleep.call_count,2);self.assertGreaterEqual(len(observed),3);tap.assert_not_called()


class MovementGuards(unittest.TestCase):
    def world(self,**changes):
        value=dict(state='world',secure=True,main_character_ready=True,points_ready=True,terrain_loaded=True,
            world_entered=True,map_name='metin2_map_a1',cell_x=0,cell_y=0,vertices=9,indices=24,
            walking=False,local_x=1000,local_y=2000,requested_x=1000,requested_y=2000,last_target_x=1000,last_target_y=2000,
            movement_packets_sent=0,stop_packets_sent=0,motion_changes=0,movement_arrivals=0,predicted_distance=0.0,movement_motion='idle')
        value.update(changes);return value

    def position(self,**changes):
        value=dict(success=True,secure=True,auth_secure=True,state='loading',code='WORLD_LOADING',
            main_character_ready=True,points_ready=True,world_entered=False,position_read=True,
            observed_x=1300,observed_y=2000,server_position_updates=1,server_position_confirmed=False)
        value.update(changes);return value

    def walk(self):
        return self.world(walking=True,local_x=1120,movement_motion='walk',motion_changes=1,predicted_distance=120.0,movement_packets_sent=2)

    def arrived(self,**changes):
        value=dict(local_x=1300,requested_x=1300,last_target_x=1300,predicted_distance=300.0,
            movement_packets_sent=4,stop_packets_sent=1,movement_arrivals=1,motion_changes=2)
        value.update(changes);return self.world(**value)

    def test_world_movement_rejects_boolean_coordinates_nonfinite_distance_and_missing_counters(self):
        for field,value in (('local_x',True),('requested_y',0x80000000),('walking',1),('movement_motion','run;cmd'),
                            ('predicted_distance',float('nan')),('predicted_distance',float('inf')),
                            ('predicted_distance',True),('predicted_distance',-1),('movement_packets_sent',True)):
            with self.assertRaises(live.SmokeError):live.safe_world_state(self.world(**{field:value}),require_movement=True)
        value=self.world();del value['stop_packets_sent']
        with self.assertRaises(live.SmokeError):live.safe_world_state(value,require_movement=True)

    def test_pc_region_identifiers_keep_case_and_reject_paths(self):
        for name in ('Metin2_map_CapeDragonHead','metin2_map_Mt_Thunder','metin2_map_BayBlackSand'):
            self.assertEqual(live.safe_world_state(self.world(map_name=name))['map_name'],name)
        for name in ('../A1','A1/B2','A1 map','x'*97,'','A1'+chr(0)):
            with self.assertRaises(live.SmokeError):
                live.safe_world_state(self.world(map_name=name))

    def test_walk_requires_motion_prediction_transport_stop_and_arrival(self):
        phone=live.PhoneWorld.__new__(live.PhoneWorld)
        with patch.object(phone,'tap') as tap,patch.object(phone,'state',side_effect=[self.walk(),self.arrived()]),patch.object(live.time,'sleep'):
            value=phone.exercise_movement(self.world(),1)
        tap.assert_called_once_with('world_walk_test')
        test=value['movement_test']
        self.assertTrue(test['prediction_verified']);self.assertTrue(test['transport_verified'])
        self.assertTrue(test['walk_animation_observed']);self.assertTrue(test['idle_after_arrival'])
        self.assertFalse(test['server_position_verified']) # No server read has happened.
        self.assertEqual((test['expected_x'],test['expected_y']),(1300,2000))
        self.assertEqual(test['movement_packets_sent'],4)

    def test_idle_animation_or_socket_writes_alone_never_pass_movement(self):
        for sample in (self.arrived(),self.arrived(stop_packets_sent=0),self.arrived(movement_packets_sent=1),
                       self.arrived(movement_arrivals=0),self.arrived(predicted_distance=99)):
            phone=live.PhoneWorld.__new__(live.PhoneWorld);clock=itertools.count(0,.1)
            with patch.object(phone,'tap'),patch.object(phone,'state',return_value=sample),\
                 patch.object(live.time,'sleep'),patch.object(live.time,'monotonic',side_effect=lambda:next(clock)):
                with self.assertRaisesRegex(live.SmokeError,'MOVEMENT_TIMEOUT'):phone.exercise_movement(self.world(),.5)

    def test_stop_and_arrival_are_required_even_after_observed_walk(self):
        for changes in ({'stop_packets_sent':0},{'movement_arrivals':0},{'movement_packets_sent':1}):
            phone=live.PhoneWorld.__new__(live.PhoneWorld);clock=itertools.count(0,.1)
            samples=iter([self.walk()])
            def state(*args):return next(samples,self.arrived(**changes))
            with patch.object(phone,'tap'),patch.object(phone,'state',side_effect=state),\
                 patch.object(live.time,'sleep'),patch.object(live.time,'monotonic',side_effect=lambda:next(clock)):
                with self.assertRaisesRegex(live.SmokeError,'MOVEMENT_TIMEOUT'):phone.exercise_movement(self.world(),.5)

    def test_counter_reset_during_walk_is_rejected(self):
        phone=live.PhoneWorld.__new__(live.PhoneWorld)
        with patch.object(phone,'tap'),patch.object(phone,'state',return_value=self.walk()):
            with self.assertRaisesRegex(live.SmokeError,'COUNTERS_RESET'):
                phone.exercise_movement(self.world(movement_packets_sent=10),1)

    def test_prediction_that_returns_to_origin_cannot_pass(self):
        phone=live.PhoneWorld.__new__(live.PhoneWorld)
        with patch.object(phone,'tap'),patch.object(phone,'state',side_effect=[self.walk(),self.arrived(local_x=1010)]),patch.object(live.time,'sleep'):
            with self.assertRaisesRegex(live.SmokeError,'ENDPOINT_TOO_CLOSE'):phone.exercise_movement(self.world(),1)

    def test_fresh_position_read_uses_stdin_slot_zero_and_exports_no_identity(self):
        account=WorldGuards().account();value=self.position(name='never-export',login_key=123,password='never-export')
        done=subprocess.CompletedProcess([],0,stdout=json.dumps(value),stderr='')
        with patch.object(live.subprocess,'run',return_value=done) as run:
            result=live.run_probe('probe','--position-read','127.0.0.1',11000,11011,account,2)
        self.assertEqual(run.call_args.args[0],['probe','--position-read','127.0.0.1','11000','11011','0'])
        self.assertEqual(run.call_args.kwargs['input'],account.login+'\n'+account.password+'\n')
        self.assertNotIn('name',result);self.assertNotIn('login_key',result);self.assertNotIn('password',result)

    def test_matching_fresh_main_confirms_endpoint_with_three_unit_tolerance(self):
        account=WorldGuards().account()
        with patch.object(live,'run_probe',return_value=self.position(observed_x=1303,observed_y=1997)) as probe,patch.object(live.auth,'rows') as rows:
            result=live.confirm_movement_position('probe','127.0.0.1',11000,11011,account,1,(1000,2000),(1300,2000))
        self.assertTrue(result['server_position_verified']);self.assertEqual(result['confirmation_source'],'fresh_loading_main')
        self.assertFalse(result['position_read']['server_position_confirmed']) # Probe itself never labels transport as ACK.
        self.assertEqual(probe.call_args.args[1],'--position-read');rows.assert_not_called()

    def test_stale_main_or_entered_world_or_no_new_main_never_confirms(self):
        for changes in ({'observed_x':1000},{'observed_x':1304},{'world_entered':True},
                        {'server_position_updates':0},{'position_read':False},{'state':'world'}):
            clock=itertools.count(0,.01)
            with patch.object(live,'run_probe',return_value=self.position(**changes)),patch.object(live.auth,'rows') as rows,\
                 patch.object(live.time,'sleep'),patch.object(live.time,'monotonic',side_effect=lambda:next(clock)):
                with self.assertRaises(live.SmokeError):
                    live.confirm_movement_position('probe','127.0.0.1',11000,11011,WorldGuards().account(),.05,(1000,2000),(1300,2000))
            rows.assert_not_called()

    def test_unchanged_endpoint_is_not_confirmation_even_if_server_matches(self):
        with patch.object(live,'run_probe') as probe:
            with self.assertRaisesRegex(live.SmokeError,'ENDPOINT_TOO_CLOSE'):
                live.confirm_movement_position('probe','127.0.0.1',11000,11011,WorldGuards().account(),1,(1000,2000),(1000,2000))
        probe.assert_not_called()

    def test_probe_rejects_false_ack_flags_boolean_positions_and_counter_overflow(self):
        for changes in ({'server_position_confirmed':True},{'observed_x':True},{'position_read':1},{'server_position_updates':10000001}):
            with self.assertRaises(live.SmokeError):live.safe_probe(self.position(**changes),'--position-read')

    def test_verify_movement_also_requires_original_character(self):
        with patch.object(live.game.PhoneRoster,'__init__',return_value=None):
            phone=live.PhoneWorld('unused-sdk',gate_nonce='a'*32,verify_movement=True)
        self.assertTrue(phone.verify_character);self.assertTrue(phone.verify_movement)

    def test_capture_and_back_follow_arrival_before_any_server_confirmation(self):
        phone=live.PhoneWorld.__new__(live.PhoneWorld)
        phone.verify_character=True;phone.verify_movement=True;phone.adb=Path('unused-adb');phone.serial='mock'
        appearance=dict(character_loaded=True,model_race=0,model_vertices=2634,model_frames=41,character_draws=12,
            animation_frame=0,model_sha256='a'*64)
        values=[self.world(**appearance,animation_changes=0),self.world(**appearance,animation_changes=9)]
        for sample in (self.walk(),self.arrived()):sample.update(appearance,animation_changes=10);values.append(sample)
        snapshots=iter(values+[values[-1]])
        def state(name=None):return next(snapshots) if name=='world-state.json' else {'page':4}
        image=subprocess.CompletedProcess([],0,stdout=b'\x89PNG\r\n\x1a\n',stderr=b'')
        with tempfile.TemporaryDirectory() as directory,patch.object(live,'PROJECT',Path(directory)),\
             patch.object(phone,'roster',return_value={'success':True,'occupied_slots':1}),\
             patch.object(phone,'state',side_effect=state),patch.object(phone,'tap') as tap,\
             patch.object(phone,'wait_game',return_value={'state':'cancelled','page':2}),\
             patch.object(phone,'require_visible'),patch.object(live.subprocess,'run',return_value=image),patch.object(live.time,'sleep'):
            result=phone.enter_world(object(),1)
            self.assertTrue((Path(directory)/'build/telefono/movimiento-mundo.png').is_file())
            self.assertEqual([call.args[0] for call in tap.call_args_list],['select_start','world_walk_test','world_back'])
        self.assertTrue(result['back_cancels_session'])
        self.assertFalse(result['movement_test']['server_position_verified'])


class SceneGuards(unittest.TestCase):
    def sample(self,**changes):
        value=MovementGuards().world(cell_x=1,cell_y=2,vertices=16641,indices=98304,
            scene_cells=9,scene_gpu_cells=9,scene_revision=2,scene_cell_changes=0,
            scene_vertices=9*16641,scene_indices=9*98304,scene_draws=90,scene_uploads=9,scene_evictions=0,
            scene_texture_bytes=9*256*256*4,scene_geometry_bytes=9*(16641*32+98304*2),
            scene_loaded_cells=[dict(x=x,y=y) for y in range(1,4) for x in range(3)])
        value.update(changes);return value

    def arrival(self,**changes):
        value=self.sample(cell_x=2,scene_revision=3,scene_cell_changes=1,scene_uploads=12,scene_evictions=3,
            scene_loaded_cells=[dict(x=x,y=y) for y in range(1,4) for x in range(1,4)],
            local_x=2500,requested_x=2500,last_target_x=2500,predicted_distance=1500.0,movement_packets_sent=12,
            stop_packets_sent=1,movement_arrivals=1,motion_changes=2)
        value.update(changes);return value

    def exercise(self,arrival):
        phone=live.PhoneWorld.__new__(live.PhoneWorld);phone.verify_streaming=True
        walk=self.sample(walking=True,local_x=1200,movement_motion='walk',motion_changes=1,predicted_distance=200.0,movement_packets_sent=2)
        with patch.object(phone,'tap') as tap,patch.object(phone,'state',side_effect=[walk,arrival]),patch.object(live.time,'sleep'):
            value=phone.exercise_movement(self.sample(),1)
        tap.assert_called_once_with('world_seam_test');return value

    def test_crossing_requires_new_center_revision_and_cache_activity(self):
        result=self.exercise(self.arrival())
        self.assertTrue(result['streaming_test']['boundary_crossed']);self.assertTrue(result['streaming_test']['gpu_cache_reused'])
        self.assertEqual(result['streaming_test']['uploaded_cells'],3)
        self.assertFalse(result['movement_test']['server_position_verified'])

    def test_arrival_without_boundary_change_is_not_streaming(self):
        for changes in ({'cell_x':1},{'scene_revision':2},{'scene_cell_changes':0}):
            with self.assertRaisesRegex(live.SmokeError,'BOUNDARY_NOT_CROSSED'):self.exercise(self.arrival(**changes))

    def test_reuploading_entire_window_is_not_cache_reuse(self):
        for changes in ({'scene_uploads':18},{'scene_uploads':9},{'scene_evictions':0}):
            with self.assertRaisesRegex(live.SmokeError,'CACHE_NOT_VERIFIED'):self.exercise(self.arrival(**changes))

    def test_geometry_mismatch_and_unbounded_cells_are_rejected(self):
        for changes in ({'scene_gpu_cells':8},{'scene_cells':10},{'scene_vertices':1},{'scene_indices':1},
                        {'scene_loaded_cells':[]},{'scene_loaded_cells':[dict(x=1,y=2)]*9}):
            with self.assertRaises(live.SmokeError):live.safe_scene_state(self.sample(**changes))

    def test_nonfinite_counters_and_gpu_budget_are_rejected(self):
        for changes in ({'scene_revision':True},{'scene_draws':float('nan')},{'scene_geometry_bytes':64*1024*1024}):
            with self.assertRaises(live.SmokeError):live.safe_scene_state(self.sample(**changes))

    def test_streaming_implies_character_and_movement_checks(self):
        with patch.object(live.game.PhoneRoster,'__init__',return_value=None):
            phone=live.PhoneWorld('unused-sdk',gate_nonce='a'*32,verify_streaming=True)
        self.assertTrue(phone.verify_character);self.assertTrue(phone.verify_movement);self.assertTrue(phone.verify_streaming)


class ActorGuards(unittest.TestCase):
    def state(self,**changes):
        value=SceneGuards().sample(actors_announced=3,actors_added=3,actors_removed=0,actor_moves=1,actor_unknown_updates=0,
            actor_models_loaded=5,actor_animations=9,actors_visible=2,npcs_visible=1,enemies_visible=1,actor_draws=20,
            actor_npc_draws=10,actor_enemy_draws=10,actor_idle_draws=15,actor_walk_draws=5,actor_run_draws=0,
            actor_enemy_walk_draws=5,actor_enemy_run_draws=0,
            actor_animation_changes=10,actor_gpu_bytes=100000,actor_manifest_sha256='a'*64,actor_error='',
            actor_catalog_draws=[dict(key='goods',clip='idle',draws=10,frame_changes=5),dict(key='stray_dog',clip='walk',draws=10,frame_changes=5)])
        value.update(changes);return value

    def account(self):
        account=WorldGuards().account();account.fresh_created_in_this_run=True;return account

    def audit(self):
        return dict(create_does_not_load_player=True,qa_create_does_not_select=True,fixtures={name:dict(x=f['x'],y=f['y'],map_index=1,walkable=True,map_name='metin2_map_a1') for name,f in live.ACTOR_FIXTURES.items()})

    def test_streaming_catalog_survives_second_validation(self):
        import hashlib
        manifest=json.dumps(dict(format='m2actors-v6',companions=True,
            rosters={'default':['goods','stray_dog','arms']},
            models=[dict(key=k,animations=[clip]) for k,clip in
                    [('goods','idle'),('stray_dog','walk'),('arms','idle')]])).encode()
        state=self.state(actor_streaming=True,actor_models_loaded=2,actor_animations=2,
                         actor_catalog_models=3,actor_manifest_sha256=hashlib.sha256(manifest).hexdigest())
        with tempfile.TemporaryDirectory() as tmp, patch.object(live,'actor_root',return_value=Path(tmp)):
            (Path(tmp)/'manifest.json').write_bytes(manifest)
            safe=live.safe_actor_state(state)
            self.assertEqual(live.safe_actor_state(safe),safe)
            with self.assertRaisesRegex(live.SmokeError,'CATALOG'):
                live.safe_actor_state(dict(safe,actor_catalog_models=2))

    def test_actor_state_drops_identity_and_requires_original_catalog(self):
        value=live.safe_actor_state(self.state(name='private',vid=123,password='private'))
        self.assertNotIn('name',value);self.assertNotIn('vid',value);self.assertNotIn('password',value)
        for changes in ({'actor_models_loaded':0},{'actor_animations':8},{'actors_announced':4097},{'actor_gpu_bytes':64*1024*1024+1},
                        {'npcs_visible':10},{'actor_error':'failed'},{'actor_manifest_sha256':'bad'},{'actor_moves':True}):
            with self.assertRaises(live.SmokeError):live.safe_actor_state(self.state(**changes))

    def test_actor_clip_records_reject_identity_and_invented_motion(self):
        for row in (dict(key='goods',clip='walk',draws=1,frame_changes=1),dict(key='fake',clip='idle',draws=1,frame_changes=1),
                    dict(key='wolf',clip='idle',draws=True,frame_changes=1),dict(key='wolf',clip='idle',draws=1,frame_changes=1,vid=123)):
            with self.assertRaises(live.SmokeError):live.safe_actor_state(self.state(actor_catalog_draws=[row]))
    def test_expanded_actor_state_accepts_only_declared_species_clips(self):
        base=dict(actor_models_loaded=10,actor_animations=38)
        for key,clip in (('blacksmith','idle'),('alchemist','idle'),('bear','attack'),('tiger','run'),('wild_boar','attack2')):
            row=dict(key=key,clip=clip,draws=10,frame_changes=5)
            self.assertEqual(live.safe_actor_state(self.state(**base,actor_catalog_draws=[row]))['actor_models_loaded'],10)
        for key,clip in (('bear','attack2'),('tiger','walk'),('blacksmith','run')):
            row=dict(key=key,clip=clip,draws=10,frame_changes=5)
            with self.assertRaises(live.SmokeError):live.safe_actor_state(self.state(**base,actor_catalog_draws=[row]))

    def test_fixture_rejects_existing_selected_or_recovered_character_before_sql(self):
        for change in ('fresh_created_in_this_run','selection_attempted','fixture_update_attempted'):
            account=self.account();setattr(account,change,False if change=='fresh_created_in_this_run' else True)
            with patch.object(live.auth,'rows') as rows:
                with self.assertRaises(live.SmokeError):account.place_actor_fixture('npc_vendor',self.audit())
            rows.assert_not_called()

    def test_fixture_requires_named_allowlist_and_geometry_audit(self):
        account=self.account()
        with patch.object(live.auth,'rows') as rows:
            for name,audit in (('anywhere',self.audit()),('npc_vendor',{}),('npc_vendor',dict(self.audit(),create_does_not_load_player=False))):
                with self.assertRaises(live.SmokeError):account.place_actor_fixture(name,audit)
        rows.assert_not_called()

    def test_fixture_compare_and_set_binds_full_identity_and_original_position(self):
        account=self.account();record=WorldGuards().record(account);calls=[];snapshots=[];account.checkpoint=lambda:snapshots.append(account.metadata())
        def query(sql):
            calls.append(sql)
            if sql.startswith('SELECT x,y,z,map_index,playtime'):return [['459800','953900','0','1','0']]
            if sql.startswith('UPDATE '):
                for part in ("p.id=121","p.account_id=120","p.name='%s'"%account.character_name,'p.level=1','p.job=0','p.playtime=0',
                             'p.x=459800','p.y=953900',"a.login='%s'"%account.login,"a.password='%s'"%record[2],
                             "a.social_id='1234567'","a.email='%s'"%account.marker,'pi.pid1=p.id','pi.pid2=0','pi.empire=1'):
                    self.assertIn(part,sql)
                self.assertTrue(snapshots[-1]['fixture_update_attempted']);return [['1']]
            return [['477400','953100','0','1']]
        with patch.object(account,'owned_record',return_value=record),patch.object(account,'discover_character',return_value=True),patch.object(live.auth,'rows',side_effect=query):
            account.place_actor_fixture('npc_vendor',self.audit())
        self.assertTrue(account.fixture_applied);self.assertEqual(len([q for q in calls if q.startswith('UPDATE ')]),1)
        text=json.dumps(account.metadata());self.assertNotIn(account.password,text);self.assertNotIn(account.social,text)

    def test_fixture_zero_affected_rows_or_used_character_never_passes(self):
        for old,rowcount in (([['459800','953900','0','1','1']],[['1']]),([['459800','953900','0','1','0']],[['0']])):
            account=self.account();record=WorldGuards().record(account)
            with patch.object(account,'owned_record',return_value=record),patch.object(account,'discover_character',return_value=True),patch.object(live.auth,'rows',side_effect=[old,rowcount]) as rows:
                with self.assertRaises(live.SmokeError):account.place_actor_fixture('npc_vendor',self.audit())
            self.assertFalse(account.fixture_applied)
            if old[0][-1]=='1':self.assertEqual(rows.call_count,1)

    def test_recovery_keeps_fixture_identity_without_granting_fresh_placement(self):
        account=self.account();account.fixture_name='npc_vendor';account.fixture_update_attempted=account.fixture_applied=True
        restored=live.recover_account(account.metadata(),lambda:None)
        self.assertEqual(restored.fixture_name,'npc_vendor');self.assertFalse(restored.fresh_created_in_this_run)
        record=account.metadata();record['fixture_x']+=1
        with self.assertRaises(live.SmokeError):live.recover_account(record,lambda:None)

    def test_actor_verification_requires_character_without_sending_player_movement(self):
        with patch.object(live.game.PhoneRoster,'__init__',return_value=None):
            phone=live.PhoneWorld('unused-sdk',gate_nonce='a'*32,verify_actors=True)
        self.assertTrue(phone.verify_character);self.assertFalse(phone.verify_movement)


class TargetGuards(unittest.TestCase):
    def initial(self,**changes):
        value=ActorGuards().state(target_selected=False,target_server_confirmed=False,target_kind='none',target_name_present=False,
            target_hp_known=False,target_hp_percent=0,target_bar_visible=False,target_hp_bar_visible=False,
            target_requests=0,target_updates=0,target_clears=0,target_pick_successes=0,
            target_labels_count=23,target_labels_sha256='c'*64,
            animation_verified=True,actor_test={'animation_verified':True})
        value.update(changes);return value

    def selected(self,kind='enemy',**changes):
        value=self.initial(target_selected=True,target_server_confirmed=True,target_kind=kind,target_name_present=True,
            target_hp_known=kind=='enemy',target_hp_percent=67 if kind=='enemy' else 0,
            target_bar_visible=True,target_hp_bar_visible=kind=='enemy',target_requests=1,target_updates=1,target_pick_successes=1)
        value.update(changes);return value

    def fixture(self,kind='enemy'):
        return live.ACTOR_FIXTURES['npc_vendor' if kind=='npc' else 'enemy_dog']

    def exercise(self,sample,kind='enemy',initial=None,probe=None):
        phone=live.PhoneWorld.__new__(live.PhoneWorld);clock=itertools.count(0,.01)
        def state(name=None):
            return sample if name=='world-state.json' else probe if probe is not None else dict(target_probe_available=True,target_probe_kind=kind)
        with patch.object(phone,'tap') as tap,patch.object(phone,'state',side_effect=state),\
             patch.object(live.time,'sleep'),patch.object(live.time,'monotonic',side_effect=lambda:next(clock)):
            result=phone.exercise_target(initial or self.initial(),self.fixture(kind),.1)
        tap.assert_called_once_with('world_target_test');return result

    def test_target_state_keeps_only_bounded_facts_without_identity(self):
        value=live.safe_target_state(self.selected(target_vid=123,target_name='private-display-text',password='secret'))
        self.assertNotIn('target_vid',value);self.assertNotIn('target_name',value);self.assertNotIn('password',value)
        self.assertEqual(value['target_hp_percent'],67)
        for changes in ({'target_selected':1},{'target_hp_percent':True},{'target_hp_percent':101},
                        {'target_requests':-1},{'target_updates':10000001},{'target_kind':'player'},
                        {'target_clears':2},{'target_pick_successes':float('nan')},{'target_labels_count':0},
                        {'target_labels_count':513},{'target_labels_sha256':'invalid'}):
            with self.assertRaises(live.SmokeError):live.safe_target_state(self.selected(**changes))

    def test_target_flags_reject_fabricated_health_or_orphan_hud(self):
        for value in (self.initial(target_bar_visible=True),self.initial(target_server_confirmed=True),
                      self.initial(target_name_present=True),self.selected('npc',target_hp_known=True,target_hp_percent=50),
                      self.selected(target_server_confirmed=False),self.selected(target_hp_known=False),
                      self.selected(target_hp_known=False,target_hp_percent=0,target_hp_bar_visible=True)):
            with self.assertRaisesRegex(live.SmokeError,'STATE_INCOHERENT'):live.safe_target_state(value)

    def test_pending_local_selection_is_valid_but_does_not_claim_server_health(self):
        pending=self.selected(target_server_confirmed=False,target_hp_known=False,target_hp_percent=0,target_hp_bar_visible=False,target_updates=0)
        value=live.safe_target_state(pending)
        self.assertTrue(value['target_selected']);self.assertFalse(value['target_server_confirmed'])
        self.assertFalse(value['target_hp_known']);self.assertEqual(value['target_hp_percent'],0)

    def test_enemy_requires_touch_server_ack_and_real_hp_and_keeps_actor_evidence(self):
        result=self.exercise(self.selected())
        test=result['target_test']
        self.assertTrue(test['selection_by_touch_verified']);self.assertTrue(test['server_response_verified'])
        self.assertTrue(test['hp_from_server_verified']);self.assertEqual(test['hp_percent'],67)
        self.assertFalse(test['player_movement_sent']);self.assertFalse(test['deselection_verified'])
        self.assertTrue(result['animation_verified']);self.assertEqual(result['actor_test'],{'animation_verified':True})

    def test_npc_selection_requires_ack_and_hides_hp(self):
        result=self.exercise(self.selected('npc'),kind='npc')
        self.assertTrue(result['target_test']['npc_hp_hidden_verified'])
        self.assertFalse(result['target_test']['hp_from_server_verified']);self.assertEqual(result['target_test']['hp_percent'],0)

    def test_local_hud_without_ack_or_pick_or_request_is_not_selection_proof(self):
        for changes in ({'target_server_confirmed':False,'target_hp_known':False,'target_hp_percent':0,'target_hp_bar_visible':False},
                        {'target_requests':0},{'target_updates':0},{'target_pick_successes':0},
                        {'target_name_present':False},{'target_bar_visible':False},
                        {'target_hp_known':False,'target_hp_percent':0,'target_hp_bar_visible':False}):
            with self.assertRaisesRegex(live.SmokeError,'SELECTION_TIMEOUT'):self.exercise(self.selected(**changes))

    def test_wrong_probe_kind_or_unavailable_actor_never_taps(self):
        phone=live.PhoneWorld.__new__(live.PhoneWorld)
        for probe in ({'target_probe_available':False,'target_probe_kind':'enemy'},
                      {'target_probe_available':True,'target_probe_kind':'npc'},
                      {'target_probe_available':1,'target_probe_kind':'enemy'}):
            clock=itertools.count(0,.6);initial=self.initial()
            def state(name=None):return initial if name=='world-state.json' else probe
            with patch.object(phone,'tap') as tap,patch.object(phone,'state',side_effect=state),\
                 patch.object(live.time,'sleep'),patch.object(live.time,'monotonic',side_effect=lambda:next(clock)):
                with self.assertRaisesRegex(live.SmokeError,'PROBE_UNAVAILABLE'):
                    phone.exercise_target(initial,self.fixture(),1)
            tap.assert_not_called()

    def test_target_waits_for_real_visible_actor_without_player_movement(self):
        phone=live.PhoneWorld.__new__(live.PhoneWorld);clock=itertools.count(0,.01)
        probes=iter([{'target_probe_available':False,'target_probe_kind':'none'},
                     {'target_probe_available':True,'target_probe_kind':'enemy'}])
        initial=self.initial();selected=self.selected();touched=False
        def state(name=None):return (selected if touched else initial) if name=='world-state.json' else next(probes)
        def touch(control):
            nonlocal touched
            touched=True
        with patch.object(phone,'tap',side_effect=touch) as tap,patch.object(phone,'state',side_effect=state),\
             patch.object(live.time,'sleep'),patch.object(live.time,'monotonic',side_effect=lambda:next(clock)):
            result=phone.exercise_target(initial,self.fixture(),1)
        tap.assert_called_once_with('world_target_test');self.assertTrue(result['target_test']['selection_by_touch_verified'])

    def test_selection_rejects_wrong_actor_kind_movement_position_change_and_counter_reset(self):
        for sample,error in ((self.selected('npc'),'WRONG_ACTOR_KIND'),
                             (self.selected(movement_packets_sent=1),'SENT_PLAYER_MOVEMENT'),
                             (self.selected(stop_packets_sent=1),'SENT_PLAYER_MOVEMENT'),
                             (self.selected(predicted_distance=1),'SENT_PLAYER_MOVEMENT'),
                             (self.selected(local_x=2000),'CHANGED_PLAYER_POSITION'),
                             (self.selected(state='failed',world_entered=False),'SESSION_LOST')):
            with self.assertRaisesRegex(live.SmokeError,error):self.exercise(sample)
        with self.assertRaisesRegex(live.SmokeError,'COUNTERS_RESET'):
            self.exercise(self.selected(target_updates=1),initial=self.initial(target_updates=2))

    def test_close_requires_clear_packet_and_hidden_hud_without_player_motion(self):
        phone=live.PhoneWorld.__new__(live.PhoneWorld);selected=self.selected();selected['target_test']={}
        cleared=self.initial(target_requests=2,target_updates=1,target_clears=1,target_pick_successes=1)
        with patch.object(phone,'tap') as tap,patch.object(phone,'state',return_value=cleared):
            phone.clear_target(selected,1)
        tap.assert_called_once_with('world_target_close')
        self.assertTrue(selected['target_test']['deselection_verified']);self.assertEqual(selected['target_test']['clear_requests_sent'],1)
        self.assertTrue(selected['target_selected']) # Preserve the selected capture, not the later closed state.
        self.assertNotIn('target',phone.failure_diagnostics)

    def test_failed_close_preserves_only_bounded_state_geometry_and_actual_tap_arguments(self):
        phone=live.PhoneWorld.__new__(live.PhoneWorld);selected=self.selected();selected['target_test']={}
        native=dict(surface=[2340,1080],origin=[450,0],scale=1.40625,world_target_close=[1375.31,25.3125,56.25,56.25],
            target_probe_available=True,target_probe_kind='enemy',target_name='private-name',password='private-password',serial='private-device')
        moved=self.selected(movement_packets_sent=1,last_target_x=2000,target_name='private-name',target_vid=123)
        def state(name=None):return moved if name=='world-state.json' else native
        def tap(control):phone.command(['shell','input','tap','1403','53'])
        result=subprocess.CompletedProcess([],0,stdout='',stderr='')
        with patch.object(phone,'state',side_effect=state),patch.object(phone,'tap',side_effect=tap),\
             patch.object(live.game.PhoneRoster,'command',return_value=result) as command:
            with self.assertRaisesRegex(live.SmokeError,'SENT_PLAYER_MOVEMENT'):phone.clear_target(selected,1)
        diagnostic=phone.failure_diagnostics['target']
        self.assertEqual(diagnostic['phase'],'close');self.assertEqual(diagnostic['adb_tap_arguments'],[1403,53])
        self.assertEqual(diagnostic['before_touch']['surface_tap_center'],[1403,53])
        self.assertEqual(diagnostic['state']['movement_packets_sent'],1)
        self.assertEqual(diagnostic['state']['last_target_x'],2000)
        self.assertIsNone(phone._target_touch_control)
        text=json.dumps(phone.failure_diagnostics)
        for secret in ('private-name','private-password','private-device','target_vid'):self.assertNotIn(secret,text)
        command.assert_called_once_with(['shell','input','tap','1403','53'],payload=None,allow_failure=False,timeout=20)
        phone.note_target_diagnostics(dict(target_requests=True,target_hp_percent=101,predicted_distance=float('nan'),
            target_kind='player',target_name='private-name'),'close',dict(native,origin=[float('inf'),0]),'world_target_close')
        bad=phone.failure_diagnostics['target']
        for field in ('target_requests','target_hp_percent','predicted_distance','target_kind','target_name'):self.assertNotIn(field,bad['state'])
        self.assertNotIn('origin',bad['before_touch'])

    def test_hidden_local_hud_without_sent_clear_never_passes(self):
        for changes in ({'target_requests':1,'target_clears':0},{'target_requests':2,'target_clears':0}):
            phone=live.PhoneWorld.__new__(live.PhoneWorld);clock=itertools.count(0,.01)
            selected=self.selected();selected['target_test']={}
            cleared=self.initial(target_requests=2,target_updates=1,target_clears=1,target_pick_successes=1);cleared.update(changes)
            with patch.object(phone,'tap'),patch.object(phone,'state',return_value=cleared),\
                 patch.object(live.time,'sleep'),patch.object(live.time,'monotonic',side_effect=lambda:next(clock)):
                with self.assertRaisesRegex(live.SmokeError,'DESELECTION_TIMEOUT'):phone.clear_target(selected,.1)
            self.assertNotIn('deselection_verified',selected['target_test'])

    def test_target_mode_implies_original_actor_and_character_checks(self):
        with patch.object(live.game.PhoneRoster,'__init__',return_value=None):
            phone=live.PhoneWorld('unused-sdk',gate_nonce='a'*32,verify_target=True)
        self.assertTrue(phone.verify_character);self.assertTrue(phone.verify_actors);self.assertTrue(phone.verify_target)
        self.assertFalse(phone.verify_movement);self.assertFalse(phone.verify_streaming)

    def run_world_target(self,bad_back=False,entry_movement=False,dead_exit=False):
        fixture=self.fixture('npc');account=ActorGuards().account()
        account.fixture_name='npc_vendor';account.fixture_applied=True
        phone=live.PhoneWorld.__new__(live.PhoneWorld);self.last_phone=phone
        phone.verify_character=phone.verify_actors=phone.verify_target=True;phone.verify_movement=False
        phone.adb=Path('unused-adb');phone.serial='mock'
        common=dict(local_x=fixture['x'],local_y=fixture['y'],character_loaded=True,model_race=0,model_vertices=2634,
            model_frames=41,character_draws=12,animation_frame=0,model_sha256='a'*64)
        first=self.initial(**common,animation_changes=0)
        baseline=self.initial(**common,animation_changes=9)
        if entry_movement:
            baseline.update(walking=True,movement_packets_sent=2,predicted_distance=116.186,local_x=455137,local_y=948309,
                requested_x=455145,requested_y=948360,last_target_x=455145,last_target_y=948360,
                stick_held=False,stick_driving=False,stick_axis=[0.0,0.0],stick_gestures=0,touch_invalid_sequences=0,
                camera_drags=0,camera_pinches=0,password='private-must-not-export')
        observed=self.initial(**common,animation_changes=10,actor_draws=60,actor_animation_changes=30,
            actor_catalog_draws=[dict(key='goods',clip='idle',draws=50,frame_changes=25),dict(key='stray_dog',clip='walk',draws=10,frame_changes=5)])
        selected=self.selected('npc',**common,animation_changes=11,target_name='private-must-not-export',target_vid=123)
        closed=self.initial(**common,animation_changes=12,target_requests=2,target_updates=1,target_clears=1,target_pick_successes=1)
        back=dict(target_selected=False,target_server_confirmed=False,target_name_present=False,target_hp_known=False,
            target_bar_visible=False,target_hp_bar_visible=False,target_kind='none',target_hp_percent=0,
            target_requests=0,target_updates=0,target_clears=0,target_pick_successes=1 if bad_back else 0,
            actors_announced=0,actors_added=0,actors_removed=0,actor_moves=0,actors_visible=0,actor_draws=0)
        exit_state=dict(closed,death_modal=dead_exit)
        snapshots=iter([first,baseline,observed,selected,closed,exit_state,back]);events=[];taps=12
        def state(name=None):
            return next(snapshots) if name=='world-state.json' else dict(page=4,taps=taps,target_probe_available=True,target_probe_kind='npc')
        def tap(control):
            nonlocal taps
            taps+=1;events.append(control)
        def capture(*args,**kwargs):
            events.append('capture');return subprocess.CompletedProcess([],0,stdout=b'\x89PNG\r\n\x1a\n',stderr=b'')
        clock=itertools.count(0,.3)
        with tempfile.TemporaryDirectory() as directory,patch.object(live,'PROJECT',Path(directory)),\
             patch.object(phone,'roster',return_value={'success':True,'occupied_slots':1}),\
             patch.object(phone,'state',side_effect=state),patch.object(phone,'tap',side_effect=tap),\
             patch.object(phone,'wait_game',return_value={'state':'cancelled','page':2}),patch.object(phone,'require_visible'),\
             patch.object(live.subprocess,'run',side_effect=capture),patch.object(live.time,'sleep'),\
             patch.object(live.time,'monotonic',side_effect=lambda:next(clock)):
            result=phone.enter_world(account,10)
            saved=json.loads((Path(directory)/'build/telefono/world-state-npc.json').read_text())
            self.assertTrue((Path(directory)/'build/telefono/objetivo-npc.png').is_file())
            self.assertTrue((Path(directory)/'build/telefono/world-recursos-npc.json').is_file())
        return result,saved,events

    def test_world_capture_precedes_close_and_back_and_preserves_selected_evidence(self):
        result,saved,events=self.run_world_target()
        self.assertEqual(events,['select_start','world_target_test','capture','world_target_close','world_back'])
        for value in (result,saved):
            self.assertTrue(value['target_selected']);self.assertTrue(value['target_server_confirmed'])
            self.assertTrue(value['target_test']['deselection_verified']);self.assertTrue(value['target_test']['session_cleared_after_back'])
            self.assertTrue(value['actor_test']['session_cleared_after_back']);self.assertTrue(value['back_cancels_session'])
            self.assertNotIn('target_name',value);self.assertNotIn('target_vid',value)
    def test_natural_death_uses_modal_exit_and_still_requires_cleared_session(self):
        result,saved,events=self.run_world_target(dead_exit=True)
        self.assertEqual(events[-1],'revive_exit')
        self.assertTrue(result['back_cancels_session']);self.assertTrue(saved['actor_test']['session_cleared_after_back'])

    def test_world_back_requires_target_pick_counter_and_all_target_flags_cleared(self):
        with self.assertRaisesRegex(live.SmokeError,'ANDROID_TARGET_SESSION_NOT_CLEARED'):self.run_world_target(bad_back=True)

    def test_actor_entry_failure_retains_bounded_touch_and_route_diagnostics(self):
        with self.assertRaisesRegex(live.SmokeError,'ANDROID_ACTOR_TEST_SENT_PLAYER_MOVEMENT'):
            self.run_world_target(entry_movement=True)
        entry=self.last_phone.failure_diagnostics['actor_entry']
        self.assertEqual(entry['last_target_x'],455145);self.assertEqual(entry['last_target_y'],948360)
        self.assertEqual(entry['taps_since_select_start'],1);self.assertEqual(entry['stick_gestures'],0)
        self.assertFalse(entry['stick_held']);self.assertFalse(entry['stick_driving']);self.assertEqual(entry['stick_axis'],[0.0,0.0])
        self.assertEqual(entry['camera_drags'],0);self.assertEqual(entry['camera_pinches'],0)
        self.assertNotIn('password',json.dumps(self.last_phone.failure_diagnostics))


if __name__=='__main__':unittest.main()
