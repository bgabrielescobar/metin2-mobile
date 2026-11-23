"""Game-channel QA guards; all database, subprocess and phone access is mocked."""
import json
import subprocess
import unittest
from unittest.mock import patch

import game_live_smoke as live


class FakeRows:
    """Small owned/unowned database model for cleanup behavior, without SQL I/O."""
    def __init__(self, *, present=True, owned=True, account_id=120, players=0, index=True, pids=None):
        self.present=present
        self.owned=owned
        self.account_id=account_id
        self.players=players
        self.index=index
        self.pids=pids or ['0','0','0','0']
        self.calls=[]

    def __call__(self, statement):
        self.calls.append(statement)
        if statement.startswith('USE player; '):
            statement=statement[len('USE player; '):]
        if statement.startswith('SELECT id FROM account.account WHERE '):
            return [[str(self.account_id)]] if self.present and self.owned else []
        if statement.startswith('SELECT COUNT(*) FROM account.account WHERE '):
            return [['1' if self.present else '0']]
        if statement.startswith('SELECT COUNT(*) FROM player.player WHERE '):
            return [[str(self.players)]]
        if statement.startswith('SELECT pid1,pid2,pid3,pid4 FROM player.player_index WHERE '):
            return [self.pids] if self.index else []
        if statement.startswith('DELETE pi FROM player.player_index '):
            removed=self.present and self.owned and not self.players and self.pids==['0']*4
            if removed:self.index=False
            return [['1' if removed else '0']]
        if statement.startswith('DELETE FROM account.account '):
            removed=self.present and self.owned and not self.players
            if removed:self.present=False
            return [['1' if removed else '0']]
        raise AssertionError('Unexpected mocked query kind')

    def deletes(self):
        return [statement for statement in self.calls
                if statement.startswith(('DELETE ','USE player; DELETE '))]


class GameLiveGuards(unittest.TestCase):
    def account(self):
        return live.TemporaryGameAccount('qatestonly','sampleTest123','1234567',120,True)

    def roster(self, **changes):
        value=dict(state='roster',code='ROSTER',success=True,secure=True,
                   slot_count=4,occupied_slots=0,empire=1)
        value.update(changes)
        return value

    def test_cleanup_requires_full_ownership_zero_pids_and_no_players_in_delete(self):
        fake=FakeRows()
        with patch.object(live.auth,'rows',side_effect=fake):
            self.assertTrue(self.account().remove())
        self.assertFalse(fake.present)
        self.assertFalse(fake.index)
        deletes=fake.deletes()
        self.assertEqual(len(deletes),2)
        index_delete=deletes[0]
        self.assertTrue(index_delete.startswith('USE player; DELETE pi '))
        for fragment in ('DELETE pi FROM player.player_index pi JOIN account.account a ON a.id=pi.id',
                         'a.id=120',"login='qatestonly'","password=PASSWORD('sampleTest123')",
                         "social_id='1234567'",'pi.pid1=0','pi.pid2=0','pi.pid3=0','pi.pid4=0',
                         'NOT EXISTS (SELECT 1 FROM player.player WHERE account_id=a.id)'):
            self.assertIn(fragment,index_delete)
        self.assertTrue(deletes[1].startswith('DELETE FROM account.account '))

    def test_any_character_prevents_index_and_account_deletes(self):
        fake=FakeRows(players=1)
        with patch.object(live.auth,'rows',side_effect=fake):
            with self.assertRaisesRegex(live.SmokeError,'TEMPORARY_ACCOUNT_HAS_CHARACTERS'):
                self.account().remove()
        self.assertEqual(fake.deletes(),[])

    def test_nonzero_pid_prevents_deletes_even_without_player_row(self):
        for slot in range(4):
            with self.subTest(slot=slot):
                pids=['0']*4;pids[slot]='712'
                fake=FakeRows(pids=pids)
                with patch.object(live.auth,'rows',side_effect=fake):
                    with self.assertRaisesRegex(live.SmokeError,'TEMPORARY_INDEX_HAS_CHARACTERS'):
                        self.account().remove()
                self.assertEqual(fake.deletes(),[])

    def test_changed_account_id_prevents_all_deletes(self):
        fake=FakeRows(account_id=121)
        with patch.object(live.auth,'rows',side_effect=fake):
            with self.assertRaisesRegex(live.SmokeError,'TEMPORARY_ACCOUNT_ID_MISMATCH'):
                self.account().remove()
        self.assertEqual(fake.deletes(),[])

    def test_changed_ownership_does_not_remove_existing_empty_index(self):
        fake=FakeRows(owned=False)
        with patch.object(live.auth,'rows',side_effect=fake):
            with self.assertRaises(live.SmokeError):self.account().remove()
        self.assertEqual(fake.deletes(),[])
        self.assertTrue(fake.present)
        self.assertTrue(fake.index)

    def test_absent_account_with_remaining_index_is_not_successful_cleanup(self):
        fake=FakeRows(present=False,index=True)
        with patch.object(live.auth,'rows',side_effect=fake):
            with self.assertRaisesRegex(live.SmokeError,'TEMPORARY_INDEX_OWNERSHIP_UNCONFIRMED'):
                self.account().remove()
        self.assertEqual(fake.deletes(),[])

    def test_absent_account_and_absent_index_need_no_delete(self):
        fake=FakeRows(present=False,index=False)
        with patch.object(live.auth,'rows',side_effect=fake):
            self.assertTrue(self.account().remove())
        self.assertEqual(fake.deletes(),[])

    def test_unattempted_insert_does_not_access_database(self):
        account=self.account();account.insert_attempted=False
        with patch.object(live.auth,'rows') as query:
            self.assertTrue(account.remove())
        query.assert_not_called()

    def test_create_rejects_missing_index(self):
        account=self.account()
        with patch.object(live.auth.TemporaryAccount,'create'),\
             patch.object(live.auth,'rows',side_effect=[[['0']],[]]):
            with self.assertRaisesRegex(live.SmokeError,'TEMPORARY_INDEX_NOT_CREATED'):
                account.create()

    def test_probe_uses_stdin_and_discards_character_identity_and_secrets(self):
        data=self.roster(auth_secure=True,name='PrivateCharacter',character_id=456,
                         login_key=12345678,password='never-persist-this')
        completed=subprocess.CompletedProcess([],0,stdout=json.dumps(data),stderr='')
        with patch.object(live.subprocess,'run',return_value=completed) as run:
            result=live.probe_roster('game-probe.exe','127.0.0.1',11000,11011,self.account(),5)
        self.assertEqual(run.call_args.args[0],['game-probe.exe','127.0.0.1','11000','11011'])
        self.assertEqual(run.call_args.kwargs['input'],'qatestonly\nsampleTest123\n')
        self.assertEqual(result,self.roster(auth_secure=True))
        self.assertNotIn('name',result)
        self.assertNotIn('character_id',result)
        self.assertNotIn('password',result)
        self.assertNotIn('login_key',result)

    def test_counts_reject_booleans_and_out_of_range_values(self):
        for field in ('slot_count','occupied_slots','empire'):
            for value in (True,False,-1,5,'1',None):
                with self.subTest(field=field,value=value):
                    with self.assertRaises(live.SmokeError):
                        live.safe_roster(self.roster(**{field:value}))

    def test_flags_require_actual_booleans(self):
        for field in ('success','secure'):
            for value in (0,1,'true',None):
                with self.subTest(field=field,value=value):
                    with self.assertRaisesRegex(live.SmokeError,'GAME_FLAGS_INVALID'):
                        live.safe_roster(self.roster(**{field:value}))

    def test_roster_requires_four_slots_and_nonzero_empire(self):
        for changes in ({'slot_count':3},{'empire':0}):
            with self.subTest(changes=changes):
                with self.assertRaisesRegex(live.SmokeError,'GAME_ROSTER_INVALID'):
                    live.safe_roster(self.roster(**changes))

    def test_probe_rejects_boolean_auth_flag_and_abnormal_exit(self):
        for flag,exit_code,code in ((1,0,'GAME_AUTH_FLAG_INVALID'),(True,2,'GAME_PROBE_EXIT_FAILED')):
            with self.subTest(flag=flag,exit_code=exit_code):
                data=self.roster(auth_secure=flag)
                completed=subprocess.CompletedProcess([],exit_code,stdout=json.dumps(data),stderr='')
                with patch.object(live.subprocess,'run',return_value=completed):
                    with self.assertRaisesRegex(live.SmokeError,code):
                        live.probe_roster('game-probe.exe','127.0.0.1',11000,11011,self.account(),5)

    def test_phone_roster_wrong_page_cannot_pass_visual_check(self):
        phone=live.PhoneRoster.__new__(live.PhoneRoster)
        with patch.object(phone,'authenticate',return_value=dict(success=True,secure=True)),\
             patch.object(phone,'state',side_effect=[self.roster(),{'page':2}]),\
             patch.object(phone,'require_visible') as visible:
            with self.assertRaisesRegex(live.SmokeError,'ANDROID_ROSTER_SCREEN_NOT_READY'):
                phone.roster(self.account(),1)
        visible.assert_not_called()

    def test_phone_roster_is_sanitized_and_requires_visible_selection_screen(self):
        phone=live.PhoneRoster.__new__(live.PhoneRoster)
        private=self.roster(name='PrivateCharacter',login_key=12345678)
        with patch.object(phone,'authenticate',return_value=dict(success=True,secure=True)),\
             patch.object(phone,'state',side_effect=[private,{'page':3}]),\
             patch.object(phone,'require_visible') as visible:
            result=phone.roster(self.account(),1)
        self.assertEqual(result,self.roster())
        visible.assert_called_once_with()

    def test_prepare_without_owned_gate_delegates_to_auth_guard(self):
        phone=live.PhoneRoster.__new__(live.PhoneRoster);phone.owns_flag=False
        with patch.object(live.auth.PhoneAuth,'prepare',return_value='guarded') as prepare,\
             patch.object(phone,'command') as command:
            self.assertEqual(phone.prepare(),'guarded')
        prepare.assert_called_once_with()
        command.assert_not_called()
        self.assertFalse(phone.owns_flag)

    def test_prepare_never_adopts_a_foreign_gate(self):
        phone=live.PhoneRoster.__new__(live.PhoneRoster);phone.owns_flag=False
        already_enabled=subprocess.CompletedProcess([],0,stdout='',stderr='')
        with patch.object(phone,'require_visible'),patch.object(phone,'verify_apk_identity'),\
             patch.object(phone,'command',return_value=already_enabled) as command:
            with self.assertRaisesRegex(live.SmokeError,'ANDROID_QA_ALREADY_ENABLED'):
                phone.prepare()
        self.assertFalse(phone.owns_flag)
        self.assertEqual(command.call_count,1)
        self.assertEqual(command.call_args.args[0][-1],'test -e files/enable-auth-qa')

    def test_owned_gate_reentry_requires_visible_same_apk_login_page_and_fifo(self):
        phone=live.PhoneRoster.__new__(live.PhoneRoster);phone.owns_flag=True
        phone.apk_sha256='a'*64
        ready=subprocess.CompletedProcess([],0,stdout='',stderr='')
        with patch.object(phone,'require_visible') as visible,\
             patch.object(phone,'verify_apk_identity',return_value='a'*64) as identity,\
             patch.object(phone,'state',return_value={'page':2}) as state,\
             patch.object(phone,'command',return_value=ready) as command:
            phone.prepare()
        visible.assert_called_once_with()
        identity.assert_called_once_with()
        state.assert_called_once_with()
        self.assertEqual(command.call_count,1)
        self.assertEqual(command.call_args.args[0],
                         ['shell','run-as',phone.package,'sh','-c','test -p files/qa-auth-input'])
        self.assertTrue(command.call_args.kwargs['allow_failure'])
        self.assertTrue(phone.owns_flag)

    def test_owned_gate_reentry_rejects_wrong_page_without_touching_fifo(self):
        phone=live.PhoneRoster.__new__(live.PhoneRoster);phone.owns_flag=True
        phone.apk_sha256='a'*64
        with patch.object(phone,'require_visible'),\
             patch.object(phone,'verify_apk_identity',return_value='a'*64),\
             patch.object(phone,'state',return_value={'page':3}),patch.object(phone,'command') as command:
            with self.assertRaisesRegex(live.SmokeError,'ANDROID_LOGIN_SCREEN_NOT_READY'):
                phone.prepare()
        command.assert_not_called()

    def test_owned_gate_reentry_rejects_missing_fifo_without_recreating_it(self):
        phone=live.PhoneRoster.__new__(live.PhoneRoster);phone.owns_flag=True
        phone.apk_sha256='a'*64
        missing=subprocess.CompletedProcess([],1,stdout='',stderr='')
        with patch.object(phone,'require_visible'),\
             patch.object(phone,'verify_apk_identity',return_value='a'*64),\
             patch.object(phone,'state',return_value={'page':2}),\
             patch.object(phone,'command',return_value=missing) as command:
            with self.assertRaisesRegex(live.SmokeError,'ANDROID_QA_FIFO_NOT_READY'):
                phone.prepare()
        self.assertEqual(command.call_count,1)
        self.assertEqual(command.call_args.args[0][-1],'test -p files/qa-auth-input')

    def test_owned_gate_reentry_rejects_changed_apk_before_reading_input_state(self):
        phone=live.PhoneRoster.__new__(live.PhoneRoster);phone.owns_flag=True
        phone.apk_sha256='a'*64
        def changed_identity():
            phone.apk_sha256='b'*64
            return phone.apk_sha256
        with patch.object(phone,'require_visible'),\
             patch.object(phone,'verify_apk_identity',side_effect=changed_identity),\
             patch.object(phone,'state') as state,patch.object(phone,'command') as command:
            with self.assertRaises(live.SmokeError):phone.prepare()
        state.assert_not_called()
        command.assert_not_called()

    def test_owned_gate_requires_previously_verified_apk_identity(self):
        phone=live.PhoneRoster.__new__(live.PhoneRoster);phone.owns_flag=True
        phone.apk_sha256=None
        def first_identity():
            phone.apk_sha256='a'*64
            return phone.apk_sha256
        with patch.object(phone,'require_visible'),\
             patch.object(phone,'verify_apk_identity',side_effect=first_identity),\
             patch.object(phone,'state') as state,patch.object(phone,'command') as command:
            with self.assertRaisesRegex(live.SmokeError,'ANDROID_APK_CHANGED_DURING_TEST'):
                phone.prepare()
        state.assert_not_called()
        command.assert_not_called()


if __name__=='__main__':unittest.main()
