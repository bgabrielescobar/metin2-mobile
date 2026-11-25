"""Convert the original Anular magia particle layers for Android."""
import json
import math
import shutil
import subprocess
import struct
import tempfile
import re
from pathlib import Path

from class_skill_assets import MASTER_SUFFIXES, dispel_grade_sources
from flying_talisman_assets import read_emitter
from pulse_effect_assets import IDENTITY, bake, block, bone_sampler, groups, scalar
from weapon_assets import GAME, PROJECT, RACES, canonical, disk_path, prop, sha

ROOT = PROJECT / 'dependencias/efectos-anular-magia'
PREFIX = 'assets/effects/dispel/'
FORMAT = 'm2dispel-effects-v1'
BASE = 'ymir work/pc/sura/effect/'
CHARGE_EVENT = .292308
FPS = 60
# Enough for the directed flight from the original 1800-unit cast range.
FLIGHT_WINDOW = 3.
AFFECT_WINDOW = 2.
AFFECT_CYCLE = .5
TEXTURES = ('16 copy.dds', 'black_energy copy.dds', 'lens_violet.dds', 'pa_beop_sul copy.dds',
            'pabeopwave copy.dds', 'shwe_ryoung _ji_core_edge copy.dds', 'v_ball_core copy.dds',
            'v_st.dds', 'yong_gwon_pa.dds', 'zigzag.dds')
PHASE_SOURCES = {
    'charge': ('making', (5, 6, 6, 6)),
    'flight': ('throw', (8, 8, 8, 8)),
    'impact': ('blow', (6, 6, 6, 7)),
}


def layers(path, count):
    text = path.read_text(encoding='utf-8-sig')
    particles = groups(text, 'Particle')
    if len(particles) != count or groups(text, 'Mesh') or groups(text, 'Light'):
        raise ValueError(f'Cambió la composición original de {path.name}')
    return particles


def export_layer(layer, name, phase, charge_bones, files):
    emitter, particle = (block(layer, kind + 'Property') for kind in ('Emitter', 'Particle'))
    src, dst, attached = (int(scalar(particle, key)) for key in ('SrcBlendType', 'DestBlendType', 'AttachEnable'))
    if src != 5 or dst not in (2, 6) or attached not in (0, 1):
        raise ValueError(f'Material original incompatible en {name}')
    loops = int(scalar(emitter, 'LoopCount'))
    looping = bool(scalar(emitter, 'CycleLoopEnable'))
    recurring = looping and loops == 0
    cycle = scalar(emitter, 'CycleLength')
    window = {'flight': FLIGHT_WINDOW, 'affect': AFFECT_WINDOW}.get(phase)
    if recurring and window is None:
        raise ValueError(f'Emisor continuo inesperado en {name}')
    event = CHARGE_EVENT if phase == 'charge' else 0.
    start = scalar(layer, 'StartTime')
    if phase == 'affect' and (not recurring or attached or start or cycle != AFFECT_CYCLE):
        raise ValueError(f'Cambió el ciclo de anulación en {name}')
    cycles = math.ceil((window - start) / cycle) if recurring else max(1, loops)
    cfg = read_emitter(layer, event, src, textures=TEXTURES, cycles=cycles, loop_count=loops,
                       loop_enabled=looping, attach=attached, projectile=True,
                       dest_blend=dst, allow_gravity=True)
    end = event + start + cycle * cycles
    if recurring:
        cfg['stop'] = window
        end = min(end, window)
    end += max(v for _, v in cfg['emission']['LifeTime'])
    frame_count = math.ceil(end * FPS) + 2

    # Detached cast particles keep the position of the finger at emission.
    # Attached cast particles remain in bone space for the renderer.
    detached_charge = phase == 'charge' and not attached
    cfg['bone'] = detached_charge
    tracks = charge_bones if detached_charge else {None: lambda _: IDENTITY}
    outputs = {}
    for race, sample in tracks.items():
        file = f'{name}-race{race}.m2effect' if race is not None else f'{name}.m2effect'
        payload, _ = bake([cfg], sample, frames=frame_count, fps=FPS,
                          texture_count=len(TEXTURES), enhanced=True)
        (ROOT / file).write_bytes(payload)
        files.add(file)
        outputs[str(race) if race is not None else 'shared'] = file
    return dict(source_blend=src, destination_blend=dst, attached=bool(attached), files=outputs)


def export_head_binds(sources):
    converter = PROJECT / 'build/dispel-head-export/Release/m2_head_bind_export.exe'
    heads = []
    for script, pack, job in RACES:
        settings = GAME / 'client/assets/root/msm' / f'{script}.msm'
        data = settings.read_text(encoding='utf-8-sig')
        body = disk_path(canonical(prop(block(data, 'ShapeData00'), 'Model', prop(data, 'BaseModelFileName')),
                                   f'ymir work/{pack}/{job}'))
        sources.update((settings, body))
        result = subprocess.run([converter, body], check=True, capture_output=True, timeout=30)
        heads.append(json.loads(result.stdout))
    (ROOT / 'heads.json').write_text(json.dumps(heads, indent=2) + '\n', encoding='utf-8')


def generate():
    ROOT.mkdir(parents=True, exist_ok=True)
    sources, files = set(), set()
    charge_bones = {}
    for race, pack in ((2, 'pc'), (6, 'pc2')):
        bone = PROJECT / f'dependencias/sura-skills/race{race}/pabeop-charge.m2attach'
        charge_bones[race] = bone_sampler(bone)
        sources.add(bone)
        for suffix in ('', *MASTER_SUFFIXES):
            motion = disk_path(f'ymir work/{pack}/sura/skill/pabeop{suffix}.msa')
            sources.add(motion)
            sources.update(dispel_grade_sources(motion, suffix))

    phases = {}
    for phase, (part, counts) in PHASE_SOURCES.items():
        phases[phase] = []
        for grade, (suffix, count) in enumerate(zip(('', *MASTER_SUFFIXES), counts)):
            path = disk_path(BASE + f'pabeopsul{suffix}_{part}.mse')
            phases[phase].append([export_layer(layer, f'{phase}{grade}-{i}', phase, charge_bones, files)
                                  for i, layer in enumerate(layers(path, count))])
    affect = disk_path(BASE + 'pabeop_loop.mse')
    sources.add(affect)
    phases['affect'] = [export_layer(layer, f'affect{i}', 'affect', charge_bones, files)
                        for i, layer in enumerate(layers(affect, 2))]
    export_head_binds(sources)
    files.add('heads.json')
    actor_heads = export_actor_heads(sources, files)
    for index, texture in enumerate(TEXTURES):
        path = disk_path(BASE + texture)
        name = f'texture{index}.dds'
        shutil.copyfile(path, ROOT / name)
        sources.add(path)
        files.add(name)

    data = dict(format=FORMAT, phases=phases, actor_heads=actor_heads, flight_window=FLIGHT_WINDOW, affect_window=AFFECT_WINDOW,
                sources={p.relative_to(GAME).as_posix(): sha(p) for p in sorted(sources)},
                files={name: sha(ROOT / name) for name in sorted(files)})
    (ROOT / 'manifest.json').write_text(json.dumps(data, indent=2) + '\n', encoding='utf-8')


def export_actor_heads(sources, files):
    from actor_models import actor_root
    root = actor_root(PROJECT)
    manifest = root / 'manifest.json'
    sources.add(manifest)
    models = json.loads(manifest.read_bytes())['models']
    result = {}
    sample = GAME / 'client/assets/item/ymir work/item/weapon/00010.gr2'
    sources.add(sample)
    with tempfile.TemporaryDirectory(dir=PROJECT / 'build', prefix='dispel-actors-') as work:
        for model in models:
            if model['category'] not in ('monster', 'stone'):
                continue
            animations = {}
            for clip, row in model['animations'].items():
                metadata = root / row['metadata']
                original = json.loads(metadata.read_bytes())
                body, motion = (GAME / original[key] for key in ('source_model', 'source_animation'))
                sources.update((metadata, body, motion))
                head = subprocess.run([PROJECT / 'build/dispel-head-export/Release/m2_head_bind_export.exe', body],
                                      capture_output=True, timeout=30)
                if head.returncode == 2:
                    animations = {}
                    break
                head.check_returncode()
                destination = Path(work) / 'head.m2model'
                subprocess.run([PROJECT / 'build/weapon-export15/Release/m2_weapon_export.exe',
                                destination, body, motion, '--attach', sample, 'Bip01 Head'],
                               check=True, capture_output=True, timeout=60)
                track = destination.with_suffix('.m2attach')
                payload = track.read_bytes()
                if struct.unpack_from('<I', payload, 12)[0] != original['frames']:
                    raise ValueError(f'Head track disagrees with actor frames: {model["key"]}/{clip}')
                name = f'actor-{model["key"]}-{clip}.m2attach'
                (ROOT / name).write_bytes(payload)
                animations[clip] = name
                files.add(name)
            result[model['key']] = animations
    return result


def package_dispel_effects(archive):
    manifest = ROOT / 'manifest.json'
    data = json.loads(manifest.read_bytes())
    phases = data['phases']
    if (data['format'] != FORMAT or set(phases) != {*PHASE_SOURCES, 'affect'}
            or any(tuple(map(len, phases[phase])) != counts for phase, (_, counts) in PHASE_SOURCES.items())
            or len(phases['affect']) != 2):
        raise ValueError('Catálogo de Anular magia incompatible')
    expected = {'heads.json', *(f'texture{i}.dds' for i in range(len(TEXTURES)))}
    actors = data['actor_heads']
    if not isinstance(actors, dict) or not 1 <= len(actors) <= 64:
        raise ValueError('Catálogo de anclajes de monstruos incompatible')
    for key, clips in actors.items():
        if not re.fullmatch(r'[a-z][a-z0-9_]{0,31}', key) or not isinstance(clips, dict):
            raise ValueError('Modelo de anclaje inválido')
        for clip, name in clips.items():
            if clip not in ('idle', 'walk', 'run', 'attack', 'attack2', 'attack3', 'damage', 'dead') or name != f'actor-{key}-{clip}.m2attach':
                raise ValueError('Pista de anclaje inválida')
            expected.add(name)
    for phase, grades in phases.items():
        for grade, parts in enumerate([grades] if phase == 'affect' else grades):
            for index, layer in enumerate(parts):
                name = f'affect{index}' if phase == 'affect' else f'{phase}{grade}-{index}'
                local_files = ({str(race): f'{name}-race{race}.m2effect' for race in (2, 6)}
                               if phase == 'charge' and not layer['attached']
                               else {'shared': f'{name}.m2effect'})
                if (layer['files'] != local_files or layer['source_blend'] != 5
                        or layer['destination_blend'] not in (2, 6)):
                    raise ValueError(f'Material incompatible en {name}')
                expected.update(local_files.values())
    if set(data['files']) != expected:
        raise ValueError('Recursos incompletos de Anular magia')
    for name, checksum in data['files'].items():
        path = ROOT / name
        if path.is_symlink() or not 0 < path.stat().st_size <= 2*1024*1024 or sha(path) != checksum:
            raise ValueError(f'Recurso de Anular magia modificado: {name}')
        archive.write(path, PREFIX + name)
    archive.write(manifest, PREFIX + 'manifest.json')
    return dict(files=len(expected), manifest_sha256=sha(manifest))


if __name__ == '__main__':
    generate()
