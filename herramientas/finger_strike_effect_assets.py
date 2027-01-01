"""Bake the four stationary point-emitter effects registered for Finger Strike."""
import json
import random
import re
import struct

from class_skill_assets import MASTER_SUFFIXES, pc_asset
from pulse_effect_assets import EMITTER_CURVES, PARTICLE_CURVES, block, curve, expect, groups, list_body, scalar, value, vector
from weapon_assets import GAME, PROJECT, canonical, prop, sha

ROOT = PROJECT / 'dependencias/efectos-golpe-de-dedo'
FPS = 60
FRAMES = 82
TEXTURES = ('fragment copy.dds', 'meonji.dds', 'gwi_geom_first_spark copy.dds', 'mine_edge copy.dds',
            'muyeong_red.dds', 'yelsunjablue.dds', 'cheonpajiryelwind.dds', 'cheonpajiryelmagen.dds')
FILES = {f'texture{i}.dds' for i in range(len(TEXTURES))} | {f'grade{i}.m2effect' for i in range(4)}


def read_emitters(path, offset):
    text = path.read_text(encoding='utf-8-sig')
    if groups(text, 'Mesh') or groups(text, 'Light'):
        raise ValueError(f'Unsupported Finger Strike effect: {path.name}')
    for group in groups(text, 'Particle'):
        emitter = block(group, 'EmitterProperty')
        particle = block(group, 'ParticleProperty')
        expect(emitter, dict(EmitterShape=0, CycleLoopEnable=0, LoopCount=0))
        expect(particle, dict(SrcBlendType=5, DestBlendType=2, BillboardType=1, AttachEnable=0,
                              TexAniType=0))
        if any(v for _, v in curve(emitter, 'TimeEventEmittingAngularVelocity')):
            raise ValueError('Angular motion is unsupported for this effect')
        position = list_body(group, 'TimeEventPosition').split()
        if position[:2] != ['0.000000', '"MOVING_TYPE_DIRECT"'] or len(position) != 5:
            raise ValueError('Finger Strike emitter must have a static position')
        center = tuple(a + b for a, b in zip(map(float, position[2:]), offset))
        texture, = re.findall(r'"([^"\n]+)"', list_body(particle, 'TextureFiles'))
        mode, rotation = (int(scalar(particle, key)) for key in ('ColorOperationType', 'RotationType'))
        advanced = int(scalar(emitter, 'EmitterAdvancedType'))
        if mode not in (4, 5) or rotation not in (0, 4) or advanced not in (0, 1):
            raise ValueError('Unsupported Finger Strike particle properties')
        facing = 2 if scalar(particle, 'StretchEnable') else 1
        flags = facing | (128 if mode == 5 else 0)
        yield dict(center=center, texture=TEXTURES.index(texture), flags=flags, outer=advanced==1,
                   angle=(scalar(particle,'RotationRandomStartingBegin'), scalar(particle,'RotationRandomStartingEnd')),
                   spin=scalar(particle, 'RotationSpeed') if rotation==4 else 0,
                   start=scalar(group, 'StartTime'), cycle=scalar(emitter, 'CycleLength'),
                   maximum=int(scalar(emitter, 'MaxEmissionCount')), jitter=vector(emitter, 'EmittingDirection'),
                   emission={k:curve(emitter,'TimeEvent'+k) for k in EMITTER_CURVES},
                   appearance=[curve(particle,'TimeEvent'+k) for k in PARTICLE_CURVES],
                   gravity=curve(particle,'TimeEventGravity'), drag=curve(particle,'TimeEventAirResistance'))


def bake(emitters, event):
    rng = random.Random(0x061)
    live = [[] for _ in emitters]
    residue = [0.] * len(emitters)
    next_id = 0
    coverage = set()
    payload = bytearray(struct.pack('<8sIIII', b'M2FXBAKE', 3, FRAMES, FPS, len(TEXTURES)))
    for frame in range(FRAMES):
        time = frame / FPS
        rows = []
        for i, emitter in enumerate(emitters):
            parts = live[i]
            parts[:] = [p for p in parts if time-p['birth'] <= p['life']]
            for part in parts:
                age = time - part['birth']
                life_fraction = age / part['life']
                velocity = part['velocity']
                velocity[2] -= value(emitter['gravity'], life_fraction) / FPS
                drag = 1 - value(emitter['drag'], life_fraction)
                part['delta'] = tuple(v * drag / FPS for v in velocity)
                part['velocity'] = [delta * FPS for delta in part['delta']]
                part['position'] = tuple(a + b for a, b in zip(part['position'], part['delta']))
            local = time - event - emitter['start']
            if 0 < local < emitter['cycle']:
                fields = {k:value(keys, local) for k,keys in emitter['emission'].items()}
                count = residue[i] + fields['EmissionCountPerSecond'] / FPS
                residue[i] = count - int(count)
                for _ in range(min(int(count), emitter['maximum'] - len(parts))):
                    if fields['LifeTime'] <= 0:
                        break
                    velocity = []
                    for axis, jitter in zip('XYZ', emitter['jitter']):
                        spread = rng.uniform(-100, 100) if emitter['outer'] else 0.
                        spread += rng.uniform(-jitter/2, jitter/2)*1000 if jitter > 0 else 0.
                        velocity.append((fields['EmittingDirection'+axis] + spread) * fields['EmittingVelocity'])
                    next_id += 1
                    parts.append(dict(id=next_id, birth=time, life=fields['LifeTime'], velocity=velocity,
                                      position=emitter['center'], delta=tuple(v/FPS for v in velocity),
                                      half_x=fields['SizeX'], half_y=fields['SizeY'],
                                      angle=rng.uniform(*emitter['angle']), spin=emitter['spin'] * (-1 if emitter['spin'] and rng.randrange(2) else 1)))
                    coverage.add(i)
            for p in parts:
                age = time - p['birth']
                sx, sy, r, g, b, a = (value(keys, age/p['life']) for keys in emitter['appearance'])
                rows.append((p['id'], emitter['texture'], emitter['flags'], *p['position'], p['half_x']*sx, p['half_y']*sy,
                             *p['delta'], r, g, b, a, p['angle']+p['spin']*age))
        if len(rows) > 160 or (frame in (0, FRAMES-1) and rows):
            raise ValueError('Finger Strike particle count or sequence extent is invalid')
        payload.extend(struct.pack('<H', len(rows)))
        for row in sorted(rows):
            payload.extend(struct.pack('<HBB13f', *row))
    if coverage != set(range(len(emitters))) or next_id > 512:
        raise ValueError('Finger Strike emitter coverage is incomplete')
    return payload


def generate():
    ROOT.mkdir(parents=True, exist_ok=True)
    sources = set()
    for grade, suffix in enumerate(('', *MASTER_SUFFIXES)):
        variants = set()
        for pack in ('pc', 'pc2'):
            msa = pc_asset(f'ymir work/{pack}/sura/skill/swaeryeong{suffix}.msa')
            sources.add(msa)
            event = block(msa.read_text(encoding='utf-8-sig'), 'Event00')
            expect(event, dict(MotionEventType=1, IndependentFlag=0, AttachingEnable=0, FollowingEnable=0))
            source = pc_asset(canonical(prop(event, 'EffectFileName')))
            variants.add((source, scalar(event, 'StartingTime'), vector(event, 'EffectPosition')))
        if len(variants) != 1:
            raise ValueError('The two Sura races have distinct Finger Strike effects')
        (source, event, offset), = variants
        sources.add(source)
        (ROOT/f'grade{grade}.m2effect').write_bytes(bake(list(read_emitters(source, offset)), event))
        for index, name in enumerate(TEXTURES):
            tex = source.parent/name
            sources.add(tex)
            (ROOT/f'texture{index}.dds').write_bytes(tex.read_bytes())
    data = dict(format='m2fingerfx-v1', sources={p.relative_to(GAME).as_posix():sha(p) for p in sorted(sources)},
                files={name:sha(ROOT/name) for name in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(data, indent=2)+'\n', encoding='utf-8')


def package_finger_strike_effects(archive):
    manifest = ROOT/'manifest.json'
    data = json.loads(manifest.read_bytes())
    if data['format'] != 'm2fingerfx-v1' or set(data['files']) != FILES:
        raise ValueError('Invalid Finger Strike effects catalog')
    for name, expected in data['files'].items():
        path = ROOT/name
        if path.is_symlink() or not 0 < path.stat().st_size <= 2*1024*1024 or sha(path) != expected:
            raise ValueError(f'Changed Finger Strike asset: {name}')
        archive.write(path, f'assets/effects/finger-strike/{name}')
    archive.write(manifest, 'assets/effects/finger-strike/manifest.json')
    return dict(files=len(FILES), manifest_sha256=sha(manifest))


if __name__ == '__main__':
    generate()
