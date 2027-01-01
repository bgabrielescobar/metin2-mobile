"""Bake the four targeted Shaman Lightning Call effects from the PC client."""
import math

from class_skill_assets import pc_asset
from dragon_shot_effects import ROOT, SUFFIXES, visible_alpha
from flying_talisman_assets import read_emitter
from pulse_effect_assets import IDENTITY, bake, block, expect, groups, scalar, vector
from weapon_assets import canonical, prop

PREFIX = 'assets/effects/lightning-call/'
TEXTURES = ('noejeon_light copy.dds', 'ls1_1 copy.dds', 'sohwanland_splash.dds',
            'W_star.dds', 'shamandust.dds', 'chip.dds', 'splitlife_akkan_combat4.dds',
            '0001.dds', '0002.dds', '0003.dds', '0004.dds', '0005.dds', '0006.dds', 'bottom.dds')


def package_lightning_call(archive):
    tracks = []
    for name in TEXTURES:
        archive.write(pc_asset(ROOT+name.lower()), PREFIX+name.lower())
    for grade, suffix in enumerate(SUFFIXES):
        effect = ROOT+'byeorak'+suffix+'.mse'
        for pack in ('pc', 'pc2'):
            base = f'ymir work/{pack}/shaman/skill/'
            motion = pc_asset(base+'byeorak'+suffix+'.msa').read_text(encoding='utf-8-sig')
            expect(motion, dict(MotionDuration=1.666667))
            event = block(motion, 'Event00')
            expect(event, dict(MotionEventType=10, StartingTime=.321979 if grade else .326034,
                               FollowingEnable=0, FishingEffectFlag=0))
            if (canonical(prop(motion,'MotionFileName')) != base+'byeorak.gr2'
                    or canonical(prop(event,'EffectFileName')) != effect or any(vector(event,'EffectPosition'))):
                raise ValueError('Unexpected Lightning Call motion')
        text = pc_asset(effect).read_text(encoding='utf-8-sig')
        alpha, color = [], []
        for layer in groups(text, 'Particle'):
            loops = int(scalar(layer,'LoopCount'))
            looping = bool(scalar(layer,'CycleLoopEnable'))
            emitter = read_emitter(layer, 0., int(scalar(layer,'SrcBlendType')), textures=TEXTURES,
                                   modulate2x=scalar(layer,"ColorOperationType")==5, projectile=True, allow_gravity=True, cycles=loops if looping else 1,
                                   loop_count=loops, loop_enabled=looping, attach=int(scalar(layer,'AttachEnable')))
            emitter['appearance'][-1] = visible_alpha(emitter['appearance'][-1])
            blend = int(scalar(layer, 'SrcBlendType'))
            if blend not in (3, 5):
                raise ValueError('Unsupported Lightning Call blend')
            (color if blend == 3 else alpha).append(emitter)
        for index, batch in enumerate((alpha, color)):
            if not batch:
                continue
            end = max(e['start']+e['cycle']*e['cycles']+max(v for _,v in e['emission']['LifeTime']) for e in batch)
            payload, stats = bake(batch, lambda _: IDENTITY, frames=math.ceil(end*60)+3, fps=60,
                                  texture_count=len(TEXTURES), enhanced=True)
            archive.writestr(PREFIX+f'{grade}-{index}.m2effect', payload)
            tracks.append(dict(stats, layers=len(batch), end=end))
    return dict(tracks=tracks)
