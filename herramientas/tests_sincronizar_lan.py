import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import zipfile

import sincronizar_lan as sync


class SyncTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.before = {
            sync.NETWORK:b'{"mode":"lan","host":"192.168.0.8"}',
            sync.GAME:b'BIND_IP: 192.168.0.8\r\nADMINPAGE_IP: 192.168.0.8\r\n',
            sync.PC:b'SERVER_IP = "192.168.0.8"\r\n',
            sync.PACK:b'old',
            sync.NOTE:b'Servidor: 192.168.0.8\r\nuntouched\r\n'
        }
        for name, content in self.before.items():
            (self.root/name).parent.mkdir(parents=True, exist_ok=True)
            (self.root/name).write_bytes(content)
        self.old = '192.168.0.8'
        self.new = '192.168.0.6'
        self.after = sync.updated(self.before, self.old, self.new)
        self.after[sync.PACK] = b'new'
        self.apk = self.root/'test.apk'
        with zipfile.ZipFile(self.apk, 'w') as apk:
            apk.writestr('assets/connection.json', json.dumps(dict(host=self.new, auth_port=11000)))
        self.apk.with_suffix('.apk.sha256').write_text(sync.file_digest(self.apk))
        self.backup = self.root/'backup'

    def check(self, expected):
        for name, content in expected.items():
            self.assertEqual((self.root/name).read_bytes(), content)

    def run_sync(self, apply=True):
        with patch.object(sync, 'assigned', return_value=True), patch.object(sync, 'stopped'), \
                patch.object(sync, 'build_pack', return_value=b'new'), \
                patch('lan_android.assigned', return_value=True):
            sync.sync(self.root, self.apk, self.old, self.new, self.backup, apply)

    def test_apply_preserves_admin_and_note(self):
        self.run_sync()
        self.check(self.after)
        self.assertEqual(self.after[sync.GAME],b'BIND_IP: 192.168.0.6\r\nADMINPAGE_IP: 192.168.0.8\r\n')
        self.assertEqual(self.after[sync.NOTE],b'Servidor: 192.168.0.6\r\nuntouched\r\n')
        self.assertFalse((self.backup/sync.NOTE).exists())
        for name in sync.FILES:
            self.assertEqual((self.backup/name).read_bytes(),self.before[name])

    def test_readonly_default(self):
        self.run_sync(False)
        self.check(self.before)
        self.assertFalse(self.backup.exists())

    def test_rollback_on_verification_failure(self):
        with self.assertRaises(ValueError):
            sync.commit(self.root,self.before,self.after,lambda: int('wrong'))
        self.check(self.before)

    def test_concurrent_update(self):
        (self.root/sync.PC).write_bytes(b'external')
        with self.assertRaises(ValueError):
            sync.commit(self.root,self.before,self.after,lambda: None)
        self.check({**self.before,sync.PC:b'external'})

    def test_restore_keeps_other_note_edits(self):
        self.run_sync()
        (self.root/sync.NOTE).write_bytes(self.after[sync.NOTE]+b'extra')
        with patch.object(sync,'stopped'):
            sync.restore(self.root,self.backup,self.old,self.new,True)
        self.check({**self.before,sync.NOTE:self.before[sync.NOTE]+b'extra'})

    def test_restore_rejects_later_edits(self):
        self.run_sync()
        (self.root/sync.GAME).write_bytes(b'new administrator setting')
        with patch.object(sync,'stopped'), self.assertRaises(ValueError):
            sync.restore(self.root,self.backup,self.old,self.new,True)
        self.check({**self.after,sync.GAME:b'new administrator setting'})

    @patch.object(sync.subprocess, 'check_output')
    def test_reject_wrong_pack(self, command):
        command.return_value = b'{"ok":true,"resource_sha256":"wrong"}'
        with self.assertRaises(ValueError):
            sync.verify_pack('reader',self.root/sync.PACK,self.before[sync.PC])

    def test_bad_digest(self):
        self.apk.with_suffix('.apk.sha256').write_text('0'*64)
        with self.assertRaises(ValueError):
            self.run_sync()
        self.check(self.before)

    def test_duplicate_bind(self):
        with self.assertRaises(ValueError):
            sync.updated({**self.before, sync.GAME:self.before[sync.GAME]*2},self.old,self.new)

    def test_running_server(self):
        (self.root/'runtime-pids.json').write_text('[{}]')
        with self.assertRaises(ValueError):
            sync.stopped(self.root)

    def test_wrong_address(self):
        for new in (self.old,'127.0.0.1','0.0.0.0','8.8.8.8'):
            with self.assertRaises(ValueError):
                sync.updated(self.before,self.old,new)
