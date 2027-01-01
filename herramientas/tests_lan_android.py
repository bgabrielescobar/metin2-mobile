import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import zipfile

import lan_android as lan


class AndroidLan(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.apk = self.root/'test.apk'
        self.game = self.root/'server/share/conf/game.txt'
        self.pc = self.root/'client/assets/root/serverinfo.py'
        for file in (self.game, self.pc):
            file.parent.mkdir(parents=True)
        self.game.write_text('BIND_IP: 192.168.1.8\n')
        self.pc.write_text('SERVER_IP = "192.168.1.8"\n')
        (self.root/'network.json').write_text('{"mode":"lan","host":"192.168.1.8"}')
        self.package()

    def package(self, host='192.168.1.8', port=11000):
        with zipfile.ZipFile(self.apk, 'w') as apk:
            apk.writestr('assets/connection.json', json.dumps(dict(host=host, auth_port=port)))

    @patch.object(lan, 'assigned', return_value=True)
    def test_match(self, mock):
        self.assertEqual(lan.diagnose(self.root,self.apk), ('192.168.1.8', []))
        mock.assert_called_once_with('192.168.1.8')

    @patch.object(lan, 'assigned', return_value=False)
    def test_ip_changed(self, mock):
        self.assertEqual(len(lan.diagnose(self.root,self.apk)[1]), 1)

    @patch.object(lan, 'assigned', return_value=True)
    def test_mismatch_is_readonly(self, mock):
        self.package('10.1.1.2')
        files = {f:f.read_bytes() for f in self.root.rglob('*') if f.is_file()}
        self.assertEqual(len(lan.diagnose(self.root,self.apk)[1]), 3)
        for f, before in files.items():
            self.assertEqual(f.read_bytes(), before)

    def test_loopback_public_or_wrong_port(self):
        for ip in ['127.0.0.1', '0.0.0.0', '192.0.2.3', 'example.com', '172.32.1.3', None]:
            self.package(ip)
            with self.assertRaises(ValueError):
                lan.apk_config(self.apk)
        self.package(port=11001)
        with self.assertRaises(ValueError):
            lan.apk_config(self.apk)

    @patch.object(lan, 'assigned', return_value=True)
    def test_duplicate_bind(self, mock):
        self.game.write_text(self.game.read_text()*2)
        with self.assertRaises(ValueError):
            lan.diagnose(self.root,self.apk)
