"""Convert all three original amseup MSE phases without replacing their art."""
import json
import math
import shutil

from class_skill_assets import pc_asset
from flying_talisman_assets import read_emitter
from pulse_effect_assets import IDENTITY, bake, block, curve, expect, groups, list_body, scalar, vector
from strike_effect_assets import export_effect_bone
from weapon_assets import GAME, PROJECT, RACES, canonical, prop, sha

ROOT = PROJECT / 'dependencias/efectos-emboscada'
TIMES = (.026923, .299145, .448718)
LAYERS = ((4, 1, 4), (4, 1, 5), (7, 2, 6), (7, 2, 6))
TEXTURES = ('9-1 copy.dds', 'amseup.dds', 'half_ring_rainbow_line.dds', 'ls1_1 copy.dds', 'w_am_ring.dds')
FORMAT = 'm2ambush-effects-v1'
PREFIX = 'assets/effects/ambush/'
FILES = ({'layers.json', 'race1.m2attach', 'race5.m2attach'} |
         {f'texture{i}.dds' for i in range(len(TEXTURES))} |
         {f'grade{grade}-{phase}-{layer}.m2effect' for grade, phases in enumerate(LAYERS)
          for phase, count in enumerate(phases) for layer in range(count)})


def phase_sources(grade, record=lambda _: None):
    suffix = ('', '_2', '_3', '_4')[grade]
    variants = [set() for _ in TIMES]
    for race in (1, 5):
        _, pack, job = RACES[race]
        script = pc_asset(f'ymir work/{pack}/{job}/skill/amseup{suffix}.msa')
        record(script)
        text = script.read_text(encoding='utf-8-sig')
        expect(text, dict(MotionDuration=1.333333))
        for phase, time in enumerate(TIMES):
            event = block(text, f'Event{phase:02}')
            expect(event, dict(MotionEventType=1, StartingTime=time, IndependentFlag=0,
                               AttachingEnable=1, FollowingEnable=1))
            if prop(event, 'AttachingBoneName') != 'equip_right' or any(vector(event, 'EffectPosition')):
                raise ValueError('Original Ambush attachment changed')
            variants[phase].add(pc_asset(canonical(prop(event, 'EffectFileName'))))
    if any(len(paths) != 1 for paths in variants):
        raise ValueError('Ambush models disagree on their original effects')
    return [next(iter(paths)) for paths in variants]


def layer_data(group, event):
    # PC clamps a one-key position to that key on either side of its time.
    # amseup_fallow uses a single .088-second key; its position is constant.
    position = list_body(group, 'TimeEventPosition')
    fields = position.split()
    if len(fields) == 5 and fields[1] == '"MOVING_TYPE_DIRECT"' and float(fields[0]) > 0:
        group = group.replace(position, position.replace(fields[0], '0.000000', 1))
    emitter, particle = (block(group, name + 'Property') for name in ('Emitter', 'Particle'))
    attached = int(scalar(particle, 'AttachEnable'))
    source = int(scalar(particle, 'SrcBlendType'))
    if attached not in (0, 1) or source not in (3, 5):
        raise ValueError('Unsupported original Ambush attachment/blend')
    data = read_emitter(group, event, source, textures=TEXTURES, attach=attached,
                        projectile=True, allow_gravity=True)
    end = event + data['start'] + data['cycle'] + max(v for _, v in data['emission']['LifeTime'])
    return data, dict(attached=bool(attached), source=source, event=event), math.ceil(end * 60) + 2


def generate():
    ROOT.mkdir(parents=True, exist_ok=True)
    work = PROJECT / 'build/ambush-effects'
    work.mkdir(exist_ok=True)
    sources = {}

    def record(path):
        sources[path.relative_to(GAME).as_posix()] = sha(path)

    for race in (1, 5):
        track, _ = export_effect_bone(race, 'amseup', PROJECT / 'dependencias/ninja-shaman-skills',
                                      work, record, 'equip_right')
        shutil.copyfile(track, ROOT / f'race{race}.m2attach')
    metadata, stats = [], {}
    texture_paths = {name: set() for name in TEXTURES}
    for grade in range(4):
        phases = []
        for phase, effect in enumerate(phase_sources(grade, record)):
            record(effect)
            text = effect.read_text(encoding='utf-8-sig')
            particles = groups(text, 'Particle')
            if len(particles) != LAYERS[grade][phase] or groups(text, 'Mesh') or groups(text, 'Light'):
                raise ValueError('Original Ambush layer catalog changed')
            layers = []
            for layer, group in enumerate(particles):
                emitter, description, frames = layer_data(group, TIMES[phase])
                payload, counts = bake([emitter], lambda _: IDENTITY, frames=frames, fps=60,
                                       texture_count=len(TEXTURES), enhanced=True)
                name = f'grade{grade}-{phase}-{layer}.m2effect'
                (ROOT / name).write_bytes(payload)
                layers.append(description)
                stats[name] = counts
            phases.append(layers)
            for name in TEXTURES:
                path = effect.parent / name
                if path.is_file():
                    texture_paths[name].add(path)
        metadata.append(phases)
    for i, (name, paths) in enumerate(texture_paths.items()):
        if not paths or len({sha(path) for path in paths}) != 1:
            raise ValueError(f'Ambush texture variants disagree: {name}')
        for path in paths:
            record(path)
        shutil.copyfile(next(iter(paths)), ROOT / f'texture{i}.dds')
    (ROOT / 'layers.json').write_text(json.dumps(metadata, separators=(',', ':')) + '\n', encoding='utf-8')
    manifest = dict(format=FORMAT, sources=sources, stats=stats,
                    files={name: sha(ROOT / name) for name in sorted(FILES)})
    (ROOT / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    print(f'Ambush: {len(stats)} original particle layers, {len(FILES)} files')


def package_ambush(archive):
    manifest = ROOT / 'manifest.json'
    data = json.loads(manifest.read_bytes())
    if data['format'] != FORMAT or set(data['files']) != FILES:
        raise ValueError('Invalid original Ambush catalog')
    for name, digest in data['files'].items():
        path = ROOT / name
        if path.is_symlink() or not 0 < path.stat().st_size <= 2 * 1024 * 1024 or sha(path) != digest:
            raise ValueError(f'Changed Ambush effect asset: {name}')
        archive.write(path, PREFIX + name)
    archive.write(manifest, PREFIX + 'manifest.json')
    return dict(files=len(FILES), manifest_sha256=sha(manifest))


if __name__ == '__main__':
    generate()
