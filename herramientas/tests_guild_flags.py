import io
import struct
import unittest
import zipfile

from guild_flag_assets import ROOT, COLORS, convert_banner, package_guild_flags


class GuildFlags(unittest.TestCase):
    def test_original_frames_and_sheet(self):
        buf = io.BytesIO()
        with zipfile.ZipFile(buf, "w") as archive:
            package_guild_flags(archive)
        with zipfile.ZipFile(buf) as archive:
            self.assertEqual(len(archive.namelist()), 4)
            self.assertEqual(archive.read("assets/effects/guild/guild_flag.dds")[:4], b"DDS ")
            meshes = set()
            for color in COLORS:
                data = archive.read(f"assets/effects/guild/flag_{color}.mde")
                meshes.add(data)
                self.assertEqual(data[:19], b"EffectData\0"+struct.pack("<II", 2, 81))
                pos = 19
                for _ in range(2):
                    v, n, t = struct.unpack_from("<III", data, pos+160)
                    pos += 172
                    for _ in range(81):
                        pos += 4+12*v
                        self.assertLess(max(struct.unpack_from(f"<{n}I", data, pos)), v)
                        pos += 4*n+8*t
                        self.assertLess(max(struct.unpack_from(f"<{n}I", data, pos)), t)
                        pos += 4*n
                self.assertEqual(pos, len(data))
            self.assertEqual(len(meshes), 3)

    def test_invalid_frames(self):
        data = (ROOT/"flag_blue.mde").read_bytes()
        for corrupt in (b"", data[:-1], data+b"x", data[:184]+b"xxxx"+data[188:]):
            with self.assertRaises(ValueError):
                convert_banner(corrupt)
