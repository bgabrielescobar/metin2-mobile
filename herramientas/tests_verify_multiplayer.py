import hashlib
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from verify_multiplayer import verify


class MultiplayerReportTests(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        self.apk = self.folder/'test.apk'
        self.apk.write_bytes(b'test')
        (self.folder/'party').mkdir()
        self.report = dict(success=True, android_used=True, credentials_persisted=False,
                           android_qa_gate_removed=True, temporary_accounts_characters_indexes_removed=True,
                           apk_sha256=hashlib.sha256(b'test').hexdigest(),
                           results={'android_world': {'party_events': ['READY']}})

    def rejected(self, why):
        (self.folder/'party'/'resultado-world-live.json').write_text(json.dumps(self.report))
        with self.assertRaisesRegex(ValueError, 'party/' + why):
            verify(self.folder, self.apk)

    def test_rejects_mixed_builds(self):
        self.apk.write_bytes(b'other')
        self.rejected('apk')

    def test_rejects_unfinished_session(self):
        self.rejected('events')

    def test_rejects_unverified_cleanup(self):
        for flag in ('android_qa_gate_removed', 'temporary_accounts_characters_indexes_removed'):
            with self.subTest(flag=flag):
                self.report[flag] = False
                self.rejected(flag)
                self.report[flag] = True

    def test_rejects_saved_credentials(self):
        self.report['credentials_persisted'] = True
        self.rejected('credentials')
