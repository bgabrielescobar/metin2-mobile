"""Package the particle timelines referenced by the two warrior motion sets."""
import json
import math
import re
import struct

from class_skill_assets import pc_asset
from flying_talisman_assets import emitter_position, read_emitter
from pulse_effect_assets import IDENTITY, bake, block, expect, groups, list_body, scalar, vector
from weapon_assets import canonical, prop

ROOT = 'ymir work/pc/warrior/effect'
PREFIX = 'assets/effects/body-warrior/'


def read_events(pack, clip, suffix):
    msa = pc_asset(f'ymir work/{pack}/warrior/skill/{clip}{suffix}.msa').read_text(encoding='utf-8-sig')
    events = []
    for index in range(int(scalar(msa, 'MotionEventDataCount'))):
        row = block(msa, f'Event{index:02}')
        if scalar(row, 'MotionEventType') == 1:
            expect(row, dict(IndependentFlag=0, AttachingEnable=0, FollowingEnable=0))
            events.append((canonical(prop(row, 'EffectFileName')), scalar(row, 'StartingTime'), vector(row, 'EffectPosition')))
    return events


def package_body_warrior_effects(archive):
    effects = {}
    textures = []
    grades = []
    for clip in ('samyeon', 'tanhwan'):
        for suffix in ('', '_2', '_3', '_4'):
            events = read_events('pc', clip, suffix)
            if events != read_events('pc2', clip, suffix):
                raise ValueError('Warrior motion events differ between models')
            grade = []
            for path, start, position in events:
                if path not in effects:
                    effects[path] = len(effects)
                grade.append([effects[path], start, *position])
            grades.append(grade)

    timelines = []
    mesh_cues = []
    for path in effects:
        text = pc_asset(path).read_text(encoding='utf-8-sig')
        meshes = groups(text, 'Mesh')
        if meshes:
            mesh, = meshes
            expect(mesh, dict(MeshElementCount=24, MeshAnimationLoopEnable=0, MeshAnimationLoopCount=0))
            if prop(mesh, 'MeshFileName').lower() != 'gitu.mde':
                raise ValueError('Unexpected warrior charge mesh')
            tints = []
            for i in range(24):
                material = block(mesh, f'MeshElement{i:02}')
                expect(material, dict(BillboardType=0, BlendingSrcType=3, BlendingDestType=2, ColorOperationType=4))
                if list_body(material, 'TimeEventAlpha').strip():
                    raise ValueError('Unexpected animated mesh alpha')
                tints.append(vector(material,'ColorFactor'))
            mesh_cues.append(dict(track=effects[path], start=scalar(mesh,'StartTime'),
                                  delay=scalar(mesh,'MeshAnimationFrameDelay'), offset=emitter_position(mesh)(0), tints=tints))
        if groups(text, 'Light'):
            raise ValueError(f'Unsupported mesh or light in {path}')
        emitters = []
        for layer in groups(text, 'Particle'):
            material = block(layer, 'ParticleProperty')
            name, = re.findall(r'"([^"]+)"', list_body(material, 'TextureFiles'))
            texture = canonical(name, path.rsplit('/', 1)[0])
            if texture not in textures:
                textures.append(texture)
            op = scalar(material, 'ColorOperationType')
            source = block(layer, 'EmitterProperty')
            loops = int(scalar(source, 'LoopCount'))
            looping = bool(scalar(source, 'CycleLoopEnable'))
            if looping and loops <= 0:
                raise ValueError('Warrior strike effect must end')
            emitter = read_emitter(layer, 0., 5, textures=[name], projectile=True,
                                   attach=int(scalar(material, 'AttachEnable')),
                                   modulate2x=op==5, allow_gravity=True, cycles=loops if looping else 1,
                                   loop_count=loops, loop_enabled=looping)
            emitter['texture'] = textures.index(texture)
            emitters.append(emitter)
        timelines.append(emitters)

    for index, path in enumerate(textures):
        archive.write(pc_asset(path), PREFIX+f'{index}.dds')
    for index, emitters in enumerate(timelines):
        end = max(e['start']+e['cycle']*e['cycles']+max(v for _, v in e['emission']['LifeTime']) for e in emitters)
        data, _ = bake(emitters, lambda _: IDENTITY, frames=math.ceil(end*60)+3,
                       fps=60, texture_count=len(textures), enhanced=True)
        archive.writestr(PREFIX+f'{index}.m2effect', data)
    mesh_data = pc_asset(ROOT+'/gitu.mde').read_bytes()
    parts, frames = struct.unpack_from('<II', mesh_data, 11)
    cursor = 19
    if parts != 24 or frames != 6:
        raise ValueError('Unexpected warrior charge mesh dimensions')
    for _ in range(parts):
        diffuse = mesh_data[cursor+32:cursor+160].split(b'\0',1)[0].decode('ascii')
        if canonical(diffuse) != ROOT+'/attackbeam01.tga':
            raise ValueError('Unexpected warrior charge mesh material')
        vertices, indices, uvs = struct.unpack_from('<III', mesh_data, cursor+160)
        cursor += 172+frames*(4+12*vertices+8*indices+8*uvs)
    if cursor != len(mesh_data):
        raise ValueError('Incomplete warrior charge mesh')
    archive.writestr(PREFIX+'charge.mde', mesh_data)
    archive.write(pc_asset(ROOT+'/attackbeam01.tga'), PREFIX+'beam.tga')
    manifest = dict(meshes=mesh_cues, textures=len(textures), tracks=len(timelines), grades=grades)
    archive.writestr(PREFIX+'manifest.json', json.dumps(manifest))
    return manifest