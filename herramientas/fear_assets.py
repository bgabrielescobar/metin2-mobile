"""Bake the original Sura Fear cast and persistent affect."""
import json
import math
import shutil

from class_skill_assets import MASTER_SUFFIXES, pc_asset
from flying_talisman_assets import read_emitter
from pulse_effect_assets import IDENTITY, bake, block, expect, groups, scalar, vector
from weapon_assets import GAME, PROJECT, canonical, prop, sha

ROOT = PROJECT / 'dependencias/efectos-miedo'
PREFIX = 'assets/effects/fear/'
FORMAT = 'm2fear-v1'
VIRTUAL_ROOT = 'ymir work/pc/sura/effect/'
EVENT = .053528
TEXTURES = ('2-star.dds', 'blueburn copy.dds', 'fear.dds', 'mine_edge copy.dds', 'feared.dds',
            'shwe_ryoung _ji_core_edge copy_1.dds', 'v_ball_core copy.dds')
CAST_LAYERS = (6, 6, 10, 12)
FILES = {*TEXTURES, *(f'aura{i}.m2effect' for i in range(5)),
         *(f'cast{grade}-{i}.m2effect' for grade, count in enumerate(CAST_LAYERS) for i in range(count))}


def bake_layers(path, name, count, sustained):
    data = path.read_text(encoding='utf-8-sig')
    layers = groups(data, 'Particle')
    if len(layers) != count or groups(data, 'Mesh') or groups(data, 'Light'):
        raise ValueError('Cambió la composición del efecto original de Miedo.')
    materials = []
    for i, layer in enumerate(layers):
        emitter, particle = (block(layer, kind+'Property') for kind in ('Emitter', 'Particle'))
        src, dst = (int(scalar(particle, key)) for key in ('SrcBlendType', 'DestBlendType'))
        if src not in (2,3,5) or dst not in (2,7):
            raise ValueError('Mezcla de partículas no admitida.')
        loops = int(scalar(emitter, 'LoopCount'))
        loop = bool(scalar(emitter, 'CycleLoopEnable'))
        if sustained and (not loop or loops):
            raise ValueError('El aura original debe repetirse.')
        cfg = read_emitter(layer, 0. if sustained else EVENT, src, textures=TEXTURES,
                           cycles=3 if sustained else max(1, loops), loop_count=loops, loop_enabled=loop,
                           attach=int(scalar(particle, 'AttachEnable')), projectile=True, dest_blend=dst,
                           allow_gravity=True)
        if sustained and (cfg['cycle'] != 1. or cfg['start'] != 0.):
            raise ValueError('Cambió el ciclo de Miedo.')
        lifetime = max(v for _, v in cfg['emission']['LifeTime'])
        end = cfg['event'] + cfg['start'] + cfg['cycle']*cfg['cycles'] + lifetime
        payload, _ = bake([cfg], lambda _: IDENTITY, frames=math.ceil(end*60)+2, fps=60,
                          texture_count=len(TEXTURES), enhanced=True)
        (ROOT / f'{name}{i}.m2effect').write_bytes(payload)
        materials.append([src, dst])
    return materials


def generate():
    ROOT.mkdir(parents=True, exist_ok=True)
    registration = GAME / 'client/assets/root/playersettingmodule.py'
    aura = pc_asset(VIRTUAL_ROOT+'fear_loop.mse')
    if f'EFFECT_AFFECT+20, "", "d:/{VIRTUAL_ROOT}fear_loop.mse")' not in registration.read_text(encoding='utf-8-sig'):
        raise ValueError('Cambió el registro del aura original de Miedo.')
    sources = {registration, aura}
    aura_materials = bake_layers(aura, 'aura', 5, True)
    cast_materials = []
    for grade, suffix in enumerate(('', *MASTER_SUFFIXES)):
        effect = VIRTUAL_ROOT+f'fear{suffix}_making.mse'
        for pack in ('pc', 'pc2'):
            motion = pc_asset(f'ymir work/{pack}/sura/skill/gongpo{suffix}.msa')
            sources.add(motion)
            script = motion.read_text(encoding='utf-8-sig')
            expect(script, dict(MotionDuration=2., MotionEventDataCount=1))
            event = block(script, 'Event00')
            expect(event, dict(MotionEventType=1, StartingTime=EVENT, IndependentFlag=0, AttachingEnable=0, FollowingEnable=0))
            if any(vector(event,'EffectPosition')) or canonical(prop(event,'EffectFileName')) != effect:
                raise ValueError('Cambió el lanzamiento original de Miedo.')
        source = pc_asset(effect)
        sources.add(source)
        cast_materials.append(bake_layers(source, f'cast{grade}-', CAST_LAYERS[grade], False))
    for name in TEXTURES:
        path = pc_asset(VIRTUAL_ROOT+name)
        sources.add(path)
        shutil.copyfile(path, ROOT/name)
    data = dict(format=FORMAT, cast_materials=cast_materials, aura_materials=aura_materials,
                sources={p.relative_to(GAME).as_posix():sha(p) for p in sorted(sources)},
                files={name:sha(ROOT/name) for name in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(data, indent=2)+'\n', encoding='utf-8')


def package_fear(archive):
    manifest = ROOT/'manifest.json'
    data = json.loads(manifest.read_bytes())
    if data['format'] != FORMAT or set(data['files']) != FILES:
        raise ValueError('Catálogo de Miedo incompatible.')
    for name, checksum in data['files'].items():
        path = ROOT/name
        if path.is_symlink() or not 0 < path.stat().st_size <= 2*1024*1024 or sha(path) != checksum:
            raise ValueError(f'Recurso de Miedo modificado: {name}')
        archive.write(path, PREFIX+name)
    archive.write(manifest, PREFIX+'manifest.json')
    return dict(files=len(FILES), manifest_sha256=sha(manifest))


if __name__ == '__main__':
    generate()
