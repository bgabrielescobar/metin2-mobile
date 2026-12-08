"""Bake charyun emitters at their authored times against the original Ninja skeletons."""
import math
import re
import tempfile
from pathlib import Path

from class_skill_assets import pc_asset
from flying_talisman_assets import read_emitter
from pulse_effect_assets import IDENTITY, bake, block, bone_sampler, expect, groups, list_body, scalar, vector
from strike_effect_assets import export_effect_bone
from weapon_assets import PROJECT, canonical, prop

PREFIX = 'assets/effects/rolling-dagger/'
BONES = ('Bip01 L Foot', 'Bip01 R Foot')


def read_grade(pack, suffix, textures):
    base = f'ymir work/{pack}/assassin'
    msa = pc_asset(f'{base}/skill/charyun{suffix}.msa').read_text(encoding='utf-8-sig')
    expect(msa, dict(MotionDuration=1.4))
    if canonical(prop(msa, 'MotionFileName')) != base+'/skill/charyun.gr2':
        raise ValueError('Changed Rolling Dagger motion')
    layers = [[] for _ in range(4)]  # Left foot, right foot, detached body particles, attached body particles.
    for i in range(int(scalar(msa, 'MotionEventDataCount'))):
        cue = block(msa, f'Event{i:02}')
        if scalar(cue, 'MotionEventType') != 1:
            continue
        foot = bool(scalar(cue, 'AttachingEnable'))
        expect(cue, dict(IndependentFlag=0, FollowingEnable=int(foot)))
        if any(vector(cue, 'EffectPosition')):
            raise ValueError('Changed Rolling Dagger attachment offset')
        path = canonical(prop(cue, 'EffectFileName'))
        mse = pc_asset(path).read_text(encoding='utf-8-sig')
        if groups(mse, 'Light') or groups(mse, 'Mesh'):
            raise ValueError('Unsupported Rolling Dagger geometry')
        for layer in groups(mse, 'Particle'):
            material = block(layer, 'ParticleProperty')
            attached = int(scalar(material, 'AttachEnable'))
            if attached not in (0, 1) or (foot and attached):
                raise ValueError('Changed Rolling Dagger particle attachment')
            channel = BONES.index(prop(cue, 'AttachingBoneName')) if foot else 2+attached
            names = re.findall(r'"([^"]+)"', list_body(material, 'TextureFiles'))
            indices = []
            for name in names:
                texture = canonical(name, path.rsplit('/', 1)[0])
                if texture not in textures:
                    textures.append(texture)
                indices.append(textures.index(texture))
            emitter = read_emitter(layer, scalar(cue, 'StartingTime'), 5, textures=names,
                                   projectile=True, allow_gravity=True, attach=attached)
            emitter['texture'] = indices[emitter['texture']]
            emitter['texture_options'] = tuple(indices[i] for i in emitter['texture_options'])
            emitter['bone'] = foot
            layers[channel].append(emitter)
    return layers


def package_rolling_dagger_effects(archive):
    textures = []
    with tempfile.TemporaryDirectory(dir=PROJECT/'build') as scratch:
        for model, (race, pack) in enumerate(((1, 'pc'), (5, 'pc2'))):
            samplers = []
            for bone in BONES:
                track, _ = export_effect_bone(race, 'charyun', None, Path(scratch), lambda _: None, bone)
                samplers.append(bone_sampler(track))
            for grade, suffix in enumerate(('', '_2', '_3', '_4')):
                for channel, emitters in enumerate(read_grade(pack, suffix, textures)):
                    end = max(e['event']+e['start']+e['cycle']+max(v for _,v in e['emission']['LifeTime']) for e in emitters)
                    sampler = samplers[channel] if channel<2 else lambda _: IDENTITY
                    data, _ = bake(emitters, sampler, frames=math.ceil(end*60)+3,
                                   fps=60, texture_count=len(textures), enhanced=True)
                    archive.writestr(PREFIX+f'{model}-{grade}-{channel}.m2effect', data)
    for i, path in enumerate(textures):
        archive.write(pc_asset(path), PREFIX+f'{i}.dds')
    if len(textures) != 9:
        raise ValueError('Changed Rolling Dagger texture catalog')
    return dict(textures=len(textures), tracks=32)
