"""Bake the Ninja's head-attached sangong cast effect from the PC motion events."""
import math
import re
import tempfile
from pathlib import Path

from class_skill_assets import pc_asset
from flying_talisman_assets import read_emitter
from pulse_effect_assets import bake, block, bone_sampler, expect, groups, list_body, scalar, transform, vector
from strike_effect_assets import export_effect_bone
from weapon_assets import PROJECT, canonical, prop

PREFIX = 'assets/effects/poison-cloud/'


def package_poison_cloud_cast(archive):
    textures = []
    with tempfile.TemporaryDirectory(dir=PROJECT/'build') as scratch:
        for model, (race, pack) in enumerate(((1, 'pc'), (5, 'pc2'))):
            track, _ = export_effect_bone(race, 'sangong', None, Path(scratch), lambda _: None, 'Bip01 Head')
            head = bone_sampler(track)
            for grade, suffix in enumerate(('', '_2', '_3', '_4')):
                msa = pc_asset(f'ymir work/{pack}/assassin/skill/sangong{suffix}.msa').read_text(encoding='utf-8-sig')
                cue = block(msa, 'Event00')
                expect(cue, dict(MotionEventType=1, FollowingEnable=1, AttachingEnable=1, IndependentFlag=0))
                if prop(cue, 'AttachingBoneName') != 'Bip01 Head':
                    raise ValueError('Changed Poison Cloud attachment')
                offset = vector(cue, 'EffectPosition')
                def sample(t):
                    matrix = head(t)
                    return (*matrix[:12], *transform(matrix, offset, point=True), matrix[15])
                path = canonical(prop(cue, 'EffectFileName'))
                text = pc_asset(path).read_text(encoding='utf-8-sig')
                if groups(text, 'Mesh') or groups(text, 'Light'):
                    raise ValueError('Unsupported Poison Cloud geometry')
                layers = []
                for layer in groups(text, 'Particle'):
                    material = block(layer, 'ParticleProperty')
                    name, = re.findall(r'"([^"]+)"', list_body(material, 'TextureFiles'))
                    key = canonical(name, path.rsplit('/', 1)[0])
                    if key not in textures:
                        textures.append(key)
                    emitter = read_emitter(layer, scalar(cue, 'StartingTime'), 5, textures=[name],
                                           projectile=True, allow_gravity=True)
                    emitter['texture'] = textures.index(key)
                    emitter['bone'] = True
                    layers.append(emitter)
                end = max(e['event']+e['start']+e['cycle']+max(v for _, v in e['emission']['LifeTime']) for e in layers)
                data, _ = bake(layers, sample, frames=math.ceil(end*60)+3,
                               fps=60, texture_count=len(textures), enhanced=True)
                archive.writestr(PREFIX+f'{model}-{grade}.m2effect', data)
    if len(textures) != 2:
        raise ValueError('Changed Poison Cloud cast textures')
    for i, path in enumerate(textures):
        archive.write(pc_asset(path), PREFIX+f'{i}.dds')
    return dict(textures=len(textures), tracks=8)
