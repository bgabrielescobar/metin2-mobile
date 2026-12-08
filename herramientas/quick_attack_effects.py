"""Bake the three original gungsin events for each PC skill grade."""
import json
import math
import re

from class_skill_assets import pc_asset
from flying_talisman_assets import read_emitter
from pulse_effect_assets import IDENTITY, bake, block, expect, groups, list_body, scalar, vector
from weapon_assets import canonical, prop

PREFIX = 'assets/effects/quick-attack/'


def events(pack, suffix):
    msa = pc_asset(f'ymir work/{pack}/assassin/skill/gungsin{suffix}.msa').read_text(encoding='utf-8-sig')
    cues = []
    for index in range(int(scalar(msa, 'MotionEventDataCount'))):
        row = block(msa, f'Event{index:02}')
        if scalar(row, 'MotionEventType') != 1:
            continue
        expect(row, dict(AttachingEnable=0, FollowingEnable=0, IndependentFlag=int(len(cues)==2)))
        cues.append((canonical(prop(row, 'EffectFileName')), scalar(row, 'StartingTime'), vector(row, 'EffectPosition')))
    if len(cues) != 3:
        raise ValueError('Changed Quick Attack event count')
    return cues


def package_quick_attack_effects(archive):
    textures = []
    grades = []
    for grade, suffix in enumerate(('', '_2', '_3', '_4')):
        cues = events('pc', suffix)
        other = events('pc2', suffix)
        if any((a[0], a[2]) != (b[0], b[2]) for a, b in zip(cues, other)):
            raise ValueError('Quick Attack art or offsets differ between models')
        rows = []
        for phase, (path, time, offset) in enumerate(cues):
            text = pc_asset(path).read_text(encoding='utf-8-sig')
            if groups(text, 'Light') or groups(text, 'Mesh'):
                raise ValueError('Unsupported Quick Attack light or mesh')
            layers = []
            for layer in groups(text, 'Particle'):
                material = block(layer, 'ParticleProperty')
                name, = set(re.findall(r'"([^"]+)"', list_body(material, 'TextureFiles')))
                texture = canonical(name, path.rsplit('/', 1)[0])
                if texture not in textures:
                    textures.append(texture)
                emitter = block(layer, 'EmitterProperty')
                loops = int(scalar(emitter, 'LoopCount'))
                looping = bool(scalar(emitter, 'CycleLoopEnable'))
                if looping and loops <= 0:
                    raise ValueError('Expected a finite Quick Attack effect')
                data = read_emitter(layer, 0., 5, textures=[name], projectile=True,
                                    dest_blend=2 if phase==2 else 7, attach=int(phase==2),
                                    allow_gravity=True, cycles=loops if looping else 1,
                                    loop_count=loops, loop_enabled=looping)
                data['texture'] = textures.index(texture)
                layers.append(data)
            end = max(e['start'] + e['cycle']*e['cycles'] + max(v for _, v in e['emission']['LifeTime']) for e in layers)
            payload, _ = bake(layers, lambda _: IDENTITY, frames=math.ceil(end*60)+3,
                              fps=60, texture_count=len(textures), enhanced=True)
            archive.writestr(PREFIX+f'{grade}-{phase}.m2effect', payload)
            rows.append([time, other[phase][1], *offset])
        grades.append(rows)
    for i, path in enumerate(textures):
        archive.write(pc_asset(path), PREFIX+f'{i}.dds')
    manifest = dict(grades=grades, textures=len(textures))
    archive.writestr(PREFIX+'manifest.json', json.dumps(manifest))
    return manifest
