"""Bake the original looping PC ground smoke in contiguous sections."""
import json
import shutil
import struct

from flying_talisman_assets import read_emitter
from pulse_effect_assets import IDENTITY, bake, groups
from weapon_assets import GAME, PROJECT, sha

ROOT = PROJECT / 'dependencias/efectos-aura-oscura'
CLIENT = GAME / 'client/assets'
DIRECTORY = 'ymir work/effect/background'
TEXTURES = ('smoke01.dds', 'smoke04.dds')
FORMAT = 'm2dark-aura-v1'
FPS = 30
SECTION = 300
SECTIONS = 4
FILES = {*TEXTURES, *(f'smoke{i}.m2effect' for i in range(SECTIONS))}


def generate():
    root = CLIENT / 'metin2_patch_eu3' / DIRECTORY
    script = root / 'blackblue_loop.mse'
    if not script.is_file():
        script = CLIENT / 'Effect' / DIRECTORY / script.name
    source = script.read_text(encoding='utf-8-sig')
    emitters = [read_emitter(group, 0., 5, textures=TEXTURES, cycles=20, loop_enabled=True,
                             attach=1, projectile=True) for group in groups(source, 'Particle')]
    if len(emitters) != 2 or groups(source, 'Light') or groups(source, 'Mesh'):
        raise ValueError('Cambió el efecto original de Aura oscura.')
    frame_count = SECTION * SECTIONS + 1
    for emitter in emitters:
        emitter['stop'] = (frame_count - 1) / FPS
    payload, _ = bake(emitters, lambda _: IDENTITY, frames=frame_count + 3 * FPS, fps=FPS,
                      texture_count=len(TEXTURES), enhanced=True)
    offsets = [24]
    for _ in range(frame_count):
        count, = struct.unpack_from('<H', payload, offsets[-1])
        offsets.append(offsets[-1] + 2 + count * 56)
    if offsets[-1] > len(payload):
        raise ValueError('Secuencia de humo incompleta.')
    ROOT.mkdir(parents=True, exist_ok=True)
    for section in range(SECTIONS):
        start = section * SECTION
        header = struct.pack('<8sIIII', b'M2FXBAKE', 3, SECTION + 1, FPS, len(TEXTURES))
        (ROOT / f'smoke{section}.m2effect').write_bytes(header + payload[offsets[start]:offsets[start + SECTION + 1]])
    sources = [script]
    for name in TEXTURES:
        path = script.parent / name
        shutil.copyfile(path, ROOT / name)
        sources.append(path)
    data = dict(format=FORMAT, sources={p.relative_to(GAME).as_posix(): sha(p) for p in sources},
                files={name: sha(ROOT / name) for name in sorted(FILES)})
    (ROOT / 'manifest.json').write_text(json.dumps(data, indent=2) + '\n', encoding='utf-8')


def package_dark_aura(archive):
    manifest = ROOT / 'manifest.json'
    data = json.loads(manifest.read_bytes())
    if data['format'] != FORMAT or set(data['files']) != FILES:
        raise ValueError('Catálogo de Aura oscura incompatible.')
    prefix = 'assets/effects/dark-aura/'
    for name, digest in data['files'].items():
        path = ROOT / name
        if path.is_symlink() or not 0 < path.stat().st_size <= 2 * 1024 * 1024 or sha(path) != digest:
            raise ValueError(f'Recurso de Aura oscura modificado: {name}')
        archive.write(path, prefix + name)
    archive.write(manifest, prefix + 'manifest.json')
    return dict(files=len(FILES), manifest_sha256=sha(manifest))


if __name__ == '__main__':
    generate()
