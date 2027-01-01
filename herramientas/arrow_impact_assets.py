"""Bake the original four-layer impact selected by the Ninja arrow MSF."""
import json
import math
import re
import shutil

from class_skill_assets import pc_asset
from flying_talisman_assets import read_emitter
from pulse_effect_assets import IDENTITY, bake, block, groups, scalar
from weapon_assets import GAME, PROJECT, canonical, prop, sha

ROOT = PROJECT/'dependencias/impacto-flecha'
FORMAT = 'm2arrow-impact-v1'
PREFIX = 'assets/effects/arrow-impact/'
TEXTURES = ('half_ring_rainbow_line.dds','line_ring_copy.dds','yeongi.dds','7-2.dds')
FILES = {f'layer{i}.m2effect' for i in range(4)} | {f'texture{i}.dds' for i in range(4)}
SOURCE = GAME/'client/assets/Effect/ymir work/effect/hit/blow_1/blow_1_low_center.mse'


def emitters():
    text=SOURCE.read_text(encoding='utf-8-sig')
    particles=groups(text,'Particle')
    if len(particles)!=4 or groups(text,'Mesh') or groups(text,'Light'):
        raise ValueError('Original arrow impact layer catalog changed')
    return [read_emitter(group,0.,5,textures=TEXTURES,projectile=True,allow_gravity=True) for group in particles]


def layer_payload(emitter):
    end=emitter['start']+emitter['cycle']*emitter['cycles']+max(v for _,v in emitter['emission']['LifeTime'])
    return bake([emitter],lambda _:IDENTITY,frames=math.ceil(end*60)+2,fps=60,texture_count=4,enhanced=True)


def generate():
    ROOT.mkdir(parents=True,exist_ok=True)
    msf=pc_asset('ymir work/pc/assassin/effect/arrow_01.msf')
    if canonical(prop(msf.read_text(encoding='utf-8-sig'),'BombEffect'))!='ymir work/effect/hit/blow_1/blow_1_low_center.mse':
        raise ValueError('Ninja arrow uses another impact effect')
    sources={SOURCE,msf};stats=[]
    for i,emitter in enumerate(emitters()):
        payload,summary=layer_payload(emitter)
        (ROOT/f'layer{i}.m2effect').write_bytes(payload)
        stats.append(summary)
    for i,name in enumerate(TEXTURES):
        source=SOURCE.parent/name;sources.add(source);shutil.copyfile(source,ROOT/f'texture{i}.dds')
    data=dict(format=FORMAT,sources={p.relative_to(GAME).as_posix():sha(p) for p in sorted(sources)},
              files={name:sha(ROOT/name) for name in sorted(FILES)},stats=stats)
    (ROOT/'manifest.json').write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')


def package_repeated_impacts(archive):
    folder = 'ymir work/pc/assassin/effect/'
    texture_paths = tuple('ymir work/effect/hit/blow_1/'+name for name in TEXTURES)
    for grade in (2, 3, 4):
        msf = pc_asset(folder+f'gwangyeoksul_{grade}.msf').read_text(encoding='utf-8-sig')
        path = canonical(prop(msf, 'BombEffect'), folder.rstrip('/'))
        effect = pc_asset(path).read_text(encoding='utf-8-sig')
        layers = groups(effect, 'Particle')
        if len(layers)!=(4 if grade==2 else 5) or groups(effect,'Mesh') or groups(effect,'Light'):
            raise ValueError('Unsupported repeated shot impact: '+path)
        for i,layer in enumerate(layers):
            # The graded variants reference the same four textures by absolute PC paths.
            for name in re.findall(r'"([^"]+\.dds)"',layer,re.I):
                layer=layer.replace('"'+name+'"','"'+TEXTURES[texture_paths.index(canonical(name))]+'"')
            emitter=read_emitter(layer,0.,5,textures=TEXTURES,projectile=True,allow_gravity=True)
            payload,_=layer_payload(emitter)
            archive.writestr(PREFIX+f'yeonsa-{grade}-{i}.m2effect',payload)


FLIGHT_PREFIX = 'assets/effects/repeated-flight/'
FLIGHT_TEXTURES = ('9 copy.dds','9-1 copy.dds','cure.dds','banjjak3.dds',
                   'amseup.dds','guard2.dds','hwarin_3.dds')


def package_repeated_flight(archive):
    folder = 'ymir work/pc/assassin/effect/'
    stats = []
    for variant, name in enumerate(('gwangyeok','gwangyeoksul_2','gwangyeoksul_3','gwangyeoksul_4')):
        msf = pc_asset(folder+name+'.msf').read_text(encoding='utf-8-sig')
        path = canonical(prop(block(msf,'AttachData'),'AttachFile'),folder.rstrip('/'))
        effect = pc_asset(path).read_text(encoding='utf-8-sig')
        particles = groups(effect,'Particle')
        if len(particles)!=(6 if variant<2 else 8) or len(groups(effect,'Mesh'))!=1 or groups(effect,'Light'):
            raise ValueError('Changed repeated shot flight: '+path)
        channels = ([], [])
        for layer in particles:
            attached = int(scalar(layer,'AttachEnable'))
            loops = int(scalar(layer,'LoopCount'))
            if loops not in (1,2):
                raise ValueError('Unexpected flight loop count')
            emitter = read_emitter(layer,0.,5,textures=FLIGHT_TEXTURES,projectile=True,
                                   cycles=loops,loop_count=loops,attach=attached,allow_gravity=True)
            channels[attached].append(emitter)
        for channel, layers in enumerate(channels):
            end = max(e['start']+e['cycle']*e['cycles']+max(v for _,v in e['emission']['LifeTime']) for e in layers)
            payload, summary = bake(layers,lambda _:IDENTITY,frames=math.ceil(end*60)+2,
                                    fps=60,texture_count=len(FLIGHT_TEXTURES),enhanced=True)
            archive.writestr(FLIGHT_PREFIX+f'{variant}-{channel}.m2effect',payload)
            stats.append(dict(layers=len(layers),**summary))
    for i, name in enumerate(FLIGHT_TEXTURES):
        archive.write(pc_asset(folder+name),FLIGHT_PREFIX+f'{i}.dds')
    return stats


def package_arrow_impact(archive):
    manifest=ROOT/'manifest.json';data=json.loads(manifest.read_bytes())
    if data['format']!=FORMAT or set(data['files'])!=FILES:
        raise ValueError('Incomplete original arrow impact catalog')
    for name,digest in data['files'].items():
        source=ROOT/name
        if source.is_symlink() or not source.resolve().is_relative_to(ROOT.resolve()) or sha(source)!=digest:
            raise ValueError('Modified original arrow impact: '+name)
        archive.write(source,PREFIX+name)
    archive.write(manifest,PREFIX+'manifest.json')
    package_repeated_impacts(archive)
    flight = package_repeated_flight(archive)
    return dict(files=len(FILES)+14+len(flight)+len(FLIGHT_TEXTURES),flight=flight,manifest_sha256=sha(manifest))


if __name__=='__main__':generate()
