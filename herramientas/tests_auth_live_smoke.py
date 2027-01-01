"""Guard destructive QA cleanup and keep credentials out of probe arguments."""
import json
import subprocess
import shlex
from pathlib import Path
import unittest
from unittest.mock import patch
import auth_live_smoke as live


class AuthLiveGuards(unittest.TestCase):
    def account(self):
        return live.TemporaryAccount('qatestonly', 'sampleTest123', '1234567', 120, True)

    def test_android_world_json_uses_utf8_on_windows(self):
        phone=object.__new__(live.PhoneAuth)
        phone.adb=Path('adb')
        phone.serial='emulator-test'
        body='{"name":"Árbol"}'
        with patch.object(live.subprocess,'run',return_value=subprocess.CompletedProcess([],0,body,'')) as run:
            self.assertEqual(phone.state('world-state.json')['name'],'Árbol')
            self.assertEqual(run.call_args.kwargs['encoding'],'utf-8')

    def test_id_change_prevents_any_delete(self):
        with patch.object(live, 'rows', side_effect=[[['121']], [['121']]]) as query:
            with self.assertRaises(live.SmokeError):
                self.account().remove()
        self.assertTrue(all(call.args[0].startswith('SELECT ') for call in query.call_args_list))

    def test_characters_prevent_any_delete(self):
        with patch.object(live, 'rows', side_effect=[[['120']], [['120']], [['1']]]) as query:
            with self.assertRaises(live.SmokeError):
                self.account().remove()
        self.assertTrue(all(call.args[0].startswith('SELECT ') for call in query.call_args_list))

    def test_changed_ownership_is_not_reported_as_removed(self):
        with patch.object(live,'rows',side_effect=[[],[['1']]]) as query:
            with self.assertRaises(live.SmokeError):self.account().remove()
        self.assertTrue(all(call.args[0].startswith('SELECT ') for call in query.call_args_list))

    def test_unattempted_insert_never_touches_database(self):
        account = self.account();account.insert_attempted = False
        with patch.object(live, 'rows') as query:
            self.assertTrue(account.remove())
        query.assert_not_called()

    def test_delete_requires_complete_ownership_and_no_characters(self):
        with patch.object(live, 'rows', side_effect=[[['120']], [['120']], [['0']], [['1']], [['0']]]) as query:
            self.assertTrue(self.account().remove())
        deletes = [call.args[0] for call in query.call_args_list if call.args[0].startswith('DELETE ')]
        self.assertEqual(len(deletes), 1)
        for required in ('id=120', "login='qatestonly'", "password=PASSWORD('sampleTest123')",
                         "social_id='1234567'", 'NOT EXISTS', 'account_id=120'):
            self.assertIn(required, deletes[0])

    def test_probe_keeps_credentials_in_stdin_and_filters_extra_fields(self):
        data = dict(state='authenticated', code='OK', success=True, secure=True, has_login_key=True,
                    password='never-write-this', login_key=12345678)
        completed = subprocess.CompletedProcess([], 0, stdout=json.dumps(data), stderr='')
        with patch.object(live.subprocess, 'run', return_value=completed) as run:
            result = live.probe_auth('probe.exe', '127.0.0.1', 11000, 'qatestonly', 'sampleTest123', 5)
        self.assertNotIn('password', result);self.assertNotIn('login_key', result)
        self.assertEqual(run.call_args.args[0], ['probe.exe', '127.0.0.1', '11000'])
        self.assertEqual(run.call_args.kwargs['input'], 'qatestonly\nsampleTest123\n')

    def test_existing_phone_qa_gate_is_never_adopted_or_removed(self):
        phone = live.PhoneAuth.__new__(live.PhoneAuth);phone.owns_flag = False
        completed = subprocess.CompletedProcess([], 0, stdout='', stderr='')
        with patch.object(phone,'require_visible'),patch.object(phone,'verify_apk_identity'),\
             patch.object(phone,'command',return_value=completed) as command:
            with self.assertRaises(live.SmokeError):phone.prepare()
            self.assertTrue(phone.close())
        self.assertEqual(command.call_count,1)
        self.assertIn('test -e files/enable-auth-qa',command.call_args.args[0])

    def test_adb_shell_preserves_complete_ownership_test_script(self):
        phone=live.PhoneAuth.__new__(live.PhoneAuth)
        phone.adb=Path('adb.exe');phone.serial='TEST-DEVICE'
        script='test -e files/enable-auth-qa'
        remote=['run-as',phone.package,'sh','-c',script]
        completed=subprocess.CompletedProcess([],1,stdout='',stderr='')
        with patch.object(live.subprocess,'run',return_value=completed) as run:
            phone.command(['shell']+remote,allow_failure=True)
        arguments=run.call_args.args[0]
        self.assertEqual(arguments[:4],['adb.exe','-s','TEST-DEVICE','shell'])
        self.assertEqual(len(arguments),5)
        self.assertEqual(shlex.split(arguments[-1]),remote)
        self.assertIn("sh -c 'test -e files/enable-auth-qa'",arguments[-1])

    def test_adb_fifo_script_is_quoted_and_no_pty_option_stays_local(self):
        phone=live.PhoneAuth.__new__(live.PhoneAuth)
        phone.adb=Path('adb.exe');phone.serial='TEST-DEVICE'
        script='test -p files/qa-auth-input && cat > files/qa-auth-input'
        remote=['run-as',phone.package,'sh','-c',script]
        completed=subprocess.CompletedProcess([],0,stdout='',stderr='')
        with patch.object(live.subprocess,'run',return_value=completed) as run:
            phone.command(['shell','-T']+remote,payload='qatestonly\nsampleTest123\n')
        arguments=run.call_args.args[0]
        self.assertEqual(arguments[:5],['adb.exe','-s','TEST-DEVICE','shell','-T'])
        self.assertEqual(len(arguments),6)
        self.assertEqual(shlex.split(arguments[-1]),remote)
        self.assertNotIn('sampleTest123',arguments[-1])
        self.assertEqual(run.call_args.kwargs['input'],'qatestonly\nsampleTest123\n')

    def test_phone_apk_identity_uses_opaque_quoted_installed_path(self):
        phone=live.PhoneAuth.__new__(live.PhoneAuth)
        phone.adb=Path('adb.exe');phone.serial='TEST-DEVICE';phone.apk_sha256=None
        digest='a'*64
        opaque='/data/app/~~opaque name;$(literal)/base.apk'
        results=[subprocess.CompletedProcess([],0,stdout='package:'+opaque+'\n',stderr=''),
                 subprocess.CompletedProcess([],0,stdout=digest+'  '+opaque+'\n',stderr='')]
        with patch.object(live,'sha256_file',return_value=digest),\
             patch.object(live.subprocess,'run',side_effect=results) as run:
            self.assertEqual(phone.verify_apk_identity(),digest)
        self.assertEqual(phone.apk_sha256,digest)
        remote=run.call_args_list[-1].args[0][-1]
        self.assertEqual(shlex.split(remote),['run-as',phone.package,'sha256sum',opaque])

    def test_phone_apk_mismatch_is_rejected_without_accepting_identity(self):
        phone=live.PhoneAuth.__new__(live.PhoneAuth);phone.apk_sha256=None
        results=[subprocess.CompletedProcess([],0,stdout='package:/data/app/opaque/base.apk\n',stderr=''),
                 subprocess.CompletedProcess([],0,stdout='b'*64+'  /data/app/opaque/base.apk\n',stderr='')]
        with patch.object(live,'sha256_file',return_value='a'*64),\
             patch.object(phone,'command',side_effect=results):
            with self.assertRaisesRegex(live.SmokeError,'ANDROID_APK_MISMATCH'):
                phone.verify_apk_identity()
        self.assertIsNone(phone.apk_sha256)

    def test_phone_credentials_use_fifo_stdin_and_result_is_sanitized(self):
        account = self.account();phone = live.PhoneAuth.__new__(live.PhoneAuth)
        states=[{'user_bytes':len(account.login),'password_bytes':len(account.password)},
                {'attempts':0},
                {'attempts':1,'state':'authenticated','code':'AUTHENTICATED','secure':True,
                 'password':'never-persist','login_key':12345678}]
        with patch.object(phone,'prepare'),patch.object(phone,'require_visible'),\
             patch.object(phone,'state',side_effect=states),patch.object(phone,'tap') as tap,\
             patch.object(phone,'command') as command:
            result=phone.authenticate(account,5)
        self.assertEqual(result,dict(state='authenticated',code='AUTHENTICATED',secure=True,success=True))
        arguments=command.call_args.args[0]
        self.assertIn('-T',arguments);self.assertIn('test -p files/qa-auth-input && cat > files/qa-auth-input',arguments)
        self.assertNotIn(account.login,arguments);self.assertNotIn(account.password,arguments)
        self.assertEqual(command.call_args.kwargs['payload'],account.login+'\n'+account.password+'\n')
        tap.assert_called_once_with('login_connect')


if __name__ == '__main__':unittest.main()
