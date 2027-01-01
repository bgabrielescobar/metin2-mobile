import hashlib
import io
from pathlib import Path
import unittest

from android_smoke import sha256_stream


class AndroidLoginTests(unittest.TestCase):
    def test_title_is_limited_to_intro_before_background(self):
        android = Path(__file__).resolve().parents[1] / "plataformas/android"
        resources = (android / "GameResources.cpp").read_text(encoding="utf-8")
        presentation = (android / "StartPresentationUi.inc").read_text(encoding="utf-8")
        intro, loading = presentation.split("void DrawIntro(", 1)[1].split("bool EntryBusy(", 1)
        self.assertNotIn("DrawLoginTitle(", resources)
        self.assertNotIn("DrawLogo(", loading)
        self.assertNotIn("DrawLoginTitle(", loading)
        self.assertLess(intro.index("if(background>0.f)return;"), intro.index("DrawLoginTitle("))

    def test_apk_hash_reads_bounded_blocks(self):
        class LimitedReader(io.BytesIO):
            def read(self, size=-1):
                if not 0 < size <= 1024 * 1024:
                    raise AssertionError("Unbounded APK read")
                return super().read(size)

        for data in (b"", b"abc", b"x" * (2 * 1024 * 1024 + 17)):
            self.assertEqual(sha256_stream(LimitedReader(data)), hashlib.sha256(data).hexdigest())
