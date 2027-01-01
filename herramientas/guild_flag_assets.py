"""Convert fixed-topology guild banners to the mobile EffectData layout."""
from pathlib import Path
import struct
import zipfile

ROOT = Path(__file__).resolve().parents[2]/"client/assets/Effect/ymir work/effect/etc/guild_war_flag"
COLORS = ("red", "blue", "yellow")


def convert_banner(data):
    if data[:19] != b"MDEData002\0"+struct.pack("<II", 2, 81):
        raise ValueError("Unsupported guild banner")
    out = bytearray(b"EffectData\0"+data[11:19])
    pos = 19
    for _ in range(2):
        header = data[pos:pos+160]
        if not header[32:].split(b"\0")[0].lower().endswith(b"guild_flag.dds"):
            raise ValueError("Unexpected flag texture")
        pos += 160
        out.extend(header)
        for frame in range(81):
            if pos+17 > len(data):
                raise ValueError("Missing frame")
            changed, alpha, vertices, indices, uv = struct.unpack_from("<BfIII", data, pos)
            counts = data[pos+5:pos+17]
            if not frame:
                expected = counts
                out.extend(counts)
            if (counts != expected or changed != 1 or alpha != 1 or
                    not 0 < vertices <= 512 or not 0 < indices <= 2048 or indices%3 or not 0 < uv <= 2048):
                raise ValueError("Invalid banner topology")
            end = pos+17+vertices*12+indices*8+uv*8
            if end > len(data):
                raise ValueError("Truncated banner")
            out.extend(data[pos+1:pos+5])
            out.extend(data[pos+17:end])
            pos = end
    if pos != len(data):
        raise ValueError("Trailing banner data")
    return bytes(out)


def package_guild_flags(archive):
    prefix = "assets/effects/guild/"
    for color in COLORS:
        name = f"flag_{color}.mde"
        archive.writestr(prefix+name, convert_banner((ROOT/name).read_bytes()), zipfile.ZIP_DEFLATED)
    archive.write(ROOT/"guild_flag.dds", prefix+"guild_flag.dds")
    return dict(colors=COLORS, frames=81, parts=2, frame_ms=20)
