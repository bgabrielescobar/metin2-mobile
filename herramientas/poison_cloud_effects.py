"""Bake Ninja poison casts and their shared beam flight and impact."""
import json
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


ARROW_PREFIX = 'assets/effects/poison-arrow/'
ARROW_TEXTURES = ('amseup.dds', 'ls1_1 copy.dds', '9_1 copy.dds', '5 copy.dds', '8-1 copy.dds')
ARROW_RELEASE = ((1.372263,1.304136,1.411192,1.304136), (1.236010,1.240876,1.318735,1.279805))


def package_poison_arrow(archive):
    folder = 'ymir work/pc/assassin/effect/'
    launch, stats = [], []
    with tempfile.TemporaryDirectory(dir=PROJECT/'build') as scratch:
        for model, (race, pack) in enumerate(((1,'pc'), (5,'pc2'))):
            hands = {}
            for bone in ('equip_left','equip_right'):
                track, _ = export_effect_bone(race,'dokgigung',None,Path(scratch),lambda _:None,bone)
                hands[bone] = bone_sampler(track)
            launch.append([])
            for grade, suffix in enumerate(('', '_2', '_3', '_4')):
                msa = pc_asset(f'ymir work/{pack}/assassin/skill/dokgigung{suffix}.msa').read_text(encoding='utf-8-sig')
                expect(msa,dict(MotionDuration=2,MotionEventDataCount=2))
                cue, fly = block(msa,'Event00'), block(msa,'Event01')
                release = ARROW_RELEASE[model][grade]
                expect(cue,dict(MotionEventType=1,FollowingEnable=1,AttachingEnable=1,IndependentFlag=0))
                expect(fly,dict(MotionEventType=6,StartingTime=release,AttachingEnable=1))
                if (prop(cue,'AttachingBoneName')!='equip_left' or any(vector(cue,'EffectPosition')) or
                    prop(fly,'AttachingBoneName')!='equip_right' or vector(fly,'FlyPosition')!=(0.,-30.,0.) or
                    canonical(prop(fly,'FlyFileName'))!=folder+f'beam{suffix}.msf'):
                    raise ValueError('Changed poison arrow attachments or flight')
                launch[-1].append(hands['equip_right'](release)[12:15])
                path = canonical(prop(cue,'EffectFileName'))
                text = pc_asset(path).read_text(encoding='utf-8-sig')
                particles = groups(text,'Particle')
                if len(particles)!=(3,4,4,6)[grade] or groups(text,'Mesh') or groups(text,'Light'):
                    raise ValueError('Changed poison arrow preparation: '+path)
                layers = []
                for layer in particles:
                    loops = int(scalar(layer,'LoopCount'))
                    if loops not in (0,2):
                        raise ValueError('Unexpected poison arrow loop count')
                    emitter = read_emitter(layer,scalar(cue,'StartingTime'),5,textures=ARROW_TEXTURES,
                                           cycles=max(1,loops),loop_count=loops,projectile=True,allow_gravity=True)
                    emitter['bone'] = True
                    layers.append(emitter)
                end = max(e['event']+e['start']+e['cycle']*e['cycles']+
                          max(v for _,v in e['emission']['LifeTime']) for e in layers)
                payload, summary = bake(layers,hands['equip_left'],frames=math.ceil(end*60)+3,
                                        fps=60,texture_count=len(ARROW_TEXTURES),enhanced=True)
                archive.writestr(ARROW_PREFIX+f'{model}-{grade}.m2effect',payload)
                stats.append(summary)
    for i,name in enumerate(ARROW_TEXTURES):
        archive.write(pc_asset(folder+name),ARROW_PREFIX+f'{i}.dds')
    archive.writestr(ARROW_PREFIX+'launch.json',json.dumps(launch))
    return dict(textures=len(ARROW_TEXTURES),tracks=len(stats),stats=stats)


def package_poison_cloud_cast(archive):
    textures = []
    launch = []
    with tempfile.TemporaryDirectory(dir=PROJECT/'build') as scratch:
        for model, (race, pack) in enumerate(((1, 'pc'), (5, 'pc2'))):
            track, _ = export_effect_bone(race, 'sangong', None, Path(scratch), lambda _: None, 'Bip01 Head')
            head = bone_sampler(track)
            launch.append([])
            for grade, suffix in enumerate(('', '_2', '_3', '_4')):
                msa = pc_asset(f'ymir work/{pack}/assassin/skill/sangong{suffix}.msa').read_text(encoding='utf-8-sig')
                fly = block(msa, 'Event01')
                expect(fly, dict(MotionEventType=6, AttachingEnable=1))
                if prop(fly, 'AttachingBoneName') != 'Bip01 Head':
                    raise ValueError('Changed Poison Cloud launch bone')
                msf = canonical(prop(fly, 'FlyFileName'))
                if msf != f'ymir work/pc/assassin/effect/beam{suffix}.msf':
                    raise ValueError('Changed Poison Cloud projectile')
                matrix = head(scalar(fly, 'StartingTime'))
                launch[-1].append([a+b for a,b in zip(matrix[12:15],vector(fly,'FlyPosition'))])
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
    flight = package_poison_cloud_flight(archive)
    archive.writestr(PREFIX+'launch.json', json.dumps(launch))
    return dict(textures=len(textures), tracks=8, flight=flight)


def package_poison_cloud_flight(archive):
    from pulse_effect_assets import IDENTITY
    root = 'ymir work/pc/assassin/effect/'
    textures = []
    colors = []
    for grade, suffix in enumerate(('', '_2', '_3', '_4')):
        msf = pc_asset(root+f'beam{suffix}.msf').read_text(encoding='utf-8-sig')
        expect(msf, dict(InitialVelocity=2000 if grade<2 else 3000, HomingFlag=1,
                         HomingMaxAngle=3, HomingStartTime=0, BombRange=10, Range=100000,
                         Gravity=0, HitOnBackground=0, HitOnAnotherMonster=0, PierceCount=0))
        if vector(msf, 'Acceleration') != (0.,-9000.,0.):
            raise ValueError('Changed Poison Cloud acceleration')
        attach = block(msf, 'AttachData')
        expect(attach, dict(Type=1, FlyType=1, TailFlag=1, TailLength=.15, TailSize=7, TailShapeRect=0))
        color, = re.findall(r'^\s*TailColor\s+(\d+)d\s*$', attach, re.M)
        colors.append(int(color))
        for impact, name in enumerate((prop(attach,'AttachFile'),prop(msf,'BombEffect'))):
            text = pc_asset(canonical(name,root.rstrip('/'))).read_text(encoding='utf-8-sig')
            if groups(text,'Mesh') or groups(text,'Light'):
                raise ValueError('Unsupported Poison Cloud projectile geometry')
            channels = [[] for _ in range(1 if impact else 2)]
            for layer in groups(text,'Particle'):
                material = block(layer,'ParticleProperty')
                emitter = block(layer,'EmitterProperty')
                names = re.findall(r'"([^"]+)"',list_body(material,'TextureFiles'))
                indices = []
                for name in names:
                    key = canonical(name,root.rstrip('/'))
                    if key not in textures:
                        textures.append(key)
                    indices.append(textures.index(key))
                attached = int(scalar(material,'AttachEnable'))
                looping = bool(scalar(emitter,'CycleLoopEnable'))
                if looping and impact:
                    raise ValueError('Expected a finite Poison Cloud impact')
                cycles = math.ceil(4.6/scalar(emitter,'CycleLength')) if looping else 1
                data = read_emitter(layer,0,5,textures=names,projectile=True,allow_gravity=True,
                                    attach=attached,loop_enabled=looping,cycles=cycles)
                data['texture'] = indices[data['texture']]
                data['texture_options'] = tuple(indices[i] for i in data['texture_options'])
                data['stop'] = float('inf') if impact else 4.6
                channels[0 if impact else attached].append(data)
            for channel, layers in enumerate(channels):
                end = max(min(e['stop'],e['start']+e['cycle']*e['cycles'])+max(v for _,v in e['emission']['LifeTime']) for e in layers)
                frames = math.ceil(end*60)+3
                payload, _ = bake(layers,lambda _: IDENTITY,frames=frames,fps=60,
                                  texture_count=len(textures),enhanced=True)
                archive.writestr(PREFIX+f'beam-{grade}-{2 if impact else channel}.m2effect',payload)
    for i,path in enumerate(textures):
        archive.write(pc_asset(path),PREFIX+f'beam-{i}.dds')
    manifest = dict(textures=len(textures), colors=colors)
    archive.writestr(PREFIX+'beam.json',json.dumps(manifest))
    return manifest
