"""Extract the four original Dragon Swirl effect graphs and their resources."""
import json
import math
import shutil
import struct

from class_skill_assets import MASTER_SUFFIXES, pc_asset
from flying_talisman_assets import emitter_position, read_emitter
from pulse_effect_assets import IDENTITY, bake, block, expect, groups, list_body, scalar, vector
from weapon_assets import GAME, PROJECT, canonical, prop, sha

ROOT = PROJECT / 'dependencias/efectos-remolino-de-dragon'
FORMAT = 'm2dragon-swirl-v1'
BASE = 'ymir work/pc/sura/effect/'
TEXTURES = ('14.dds', '2.dds', 'yong_gwon_pa copy.dds', 'gwangsinjugeomred.dds')
MESHES = ('yonggwonpa.mde', 'yonggwonpabig.mde')
MATERIALS = ('wind.tga', 'yong_gwon_pa_twist-1 copy.tga')
LAYER_COUNTS = (4, 6, 6, 8)
MESH_COUNTS = (1, 2, 3, 5)
FILES = {*TEXTURES, *MESHES, *MATERIALS,
         *(f'grade{grade}-{layer}.m2effect' for grade, count in enumerate(LAYER_COUNTS) for layer in range(count))}


def mesh_metadata(mesh, model, texture):
    data = model.read_bytes()
    if data[:11] != b'EffectData\0' or struct.unpack_from('<I', data, 11)[0] != 1:
        raise ValueError('Malla original de Remolino incompatible.')
    frames, = struct.unpack_from('<I', data, 15)
    positions, indices, uvs = struct.unpack_from('<III', data, 179)
    stride = 4 + 12 * positions + 8 * indices + 8 * uvs
    material = canonical(data[51:179].split(b'\0', 1)[0].decode('ascii'))
    if len(data) != 191 + stride * frames or material != BASE + texture:
        raise ValueError('Material o fotogramas originales incompatibles.')
    expect(mesh, dict(MeshAnimationLoopEnable=0, MeshAnimationLoopCount=0, MeshElementCount=1))
    element = block(mesh, 'MeshElement00')
    expect(element, dict(BillboardType=0, BlendingEnable=1, BlendingDestType=2))
    if list_body(element, 'TimeEventAlpha').strip():
        raise ValueError('Curva de opacidad original inesperada.')
    visibility = [struct.unpack_from('<f', data, 191 + frame * stride)[0] for frame in range(frames)]
    if any(value != 1. for value in visibility):
        raise ValueError('Opacidad de malla incompatible.')
    return dict(file=model.name, texture=texture, start=scalar(mesh, 'StartTime'),
                offset=emitter_position(mesh)(0), frame_delay=scalar(mesh, 'MeshAnimationFrameDelay'),
                blend_source=int(scalar(element, 'BlendingSrcType')),
                color_operation=int(scalar(element, 'ColorOperationType')),
                tint=(*vector(element, 'ColorFactor')[:3], 1.))


def cast_events(script):
    expect(script, dict(MotionDuration=1.333333))
    event, hit = (block(script, 'Event00'), block(script, 'Event01'))
    expect(event, dict(MotionEventType=1, IndependentFlag=0, AttachingEnable=0, FollowingEnable=0))
    expect(hit, dict(MotionEventType=4))
    if any(vector(event, 'EffectPosition')):
        raise ValueError('Cambió el origen de Remolino de Dragón.')
    camera = None
    if 'Group Event02' in script:
        cue = block(script, 'Event02')
        expect(cue, dict(MotionEventType=2))
        camera = {name: scalar(cue, key) for name, key in zip(
            ('start', 'duration', 'power', 'range'), ('StartingTime', 'DuringTime', 'Power', 'AffectingRange'))}
    return dict(effect=canonical(prop(event, 'EffectFileName')), start=scalar(event, 'StartingTime'),
                impact=scalar(hit, 'StartingTime'), camera=camera)


def generate():
    ROOT.mkdir(parents=True, exist_ok=True)
    sources = set()
    grades = []
    for grade, suffix in enumerate(('', *MASTER_SUFFIXES)):
        casts = []
        for pack in ('pc', 'pc2'):
            path = pc_asset(f'ymir work/{pack}/sura/skill/yonggwon{suffix}.msa')
            sources.add(path)
            casts.append(cast_events(path.read_text(encoding='utf-8-sig')))
        if casts[0] != casts[1]:
            raise ValueError(f'Los eventos del grado {grade} difieren entre los modelos.')
        cast = casts[0]
        source = pc_asset(cast['effect'])
        sources.add(source)
        text = source.read_text(encoding='utf-8-sig')
        particles, meshes = (groups(text, name) for name in ('Particle', 'Mesh'))
        if len(particles) != LAYER_COUNTS[grade] or len(meshes) != MESH_COUNTS[grade] or groups(text, 'Light'):
            raise ValueError('Cambió la composición del efecto original.')
        cast['meshes'] = []
        for layer, group in enumerate(particles):
            material = block(group, 'ParticleProperty')
            emitter = read_emitter(group, cast['start'], 5, textures=TEXTURES, attach=int(scalar(material, 'AttachEnable')),
                                   projectile=True, allow_gravity=True)
            lifetime = max(v for _, v in emitter['emission']['LifeTime'])
            last = cast['start'] + emitter['start'] + emitter['cycle'] + lifetime
            payload, _ = bake([emitter], lambda _: IDENTITY, frames=math.ceil(last * 60) + 3,
                              fps=60, texture_count=len(TEXTURES), enhanced=True)
            (ROOT / f'grade{grade}-{layer}.m2effect').write_bytes(payload)
        for mesh in meshes:
            name = prop(mesh, 'MeshFileName').lower()
            model = pc_asset(BASE + name)
            sources.add(model)
            cast['meshes'].append(mesh_metadata(mesh, model, MATERIALS[MESHES.index(name)]))
        cast['particle_layers'] = len(particles)
        grades.append(cast)
    for name in (*TEXTURES, *MATERIALS, *MESHES):
        path = pc_asset(BASE + name)
        sources.add(path)
        shutil.copyfile(path, ROOT / name)
    data = dict(format=FORMAT, grades=grades, sources={p.relative_to(GAME).as_posix(): sha(p) for p in sorted(sources)},
                files={name: sha(ROOT / name) for name in sorted(FILES)})
    (ROOT / 'manifest.json').write_text(json.dumps(data, indent=2) + '\n', encoding='utf-8')


def package_dragon_swirl(archive):
    manifest = ROOT / 'manifest.json'
    data = json.loads(manifest.read_bytes())
    if data['format'] != FORMAT or set(data['files']) != FILES:
        raise ValueError('Catálogo de Remolino de Dragón incompatible.')
    prefix = 'assets/effects/dragon-swirl/'
    for name, checksum in data['files'].items():
        path = ROOT / name
        if path.is_symlink() or not 0 < path.stat().st_size <= 2 * 1024 * 1024 or sha(path) != checksum:
            raise ValueError(f'Recurso de Remolino de Dragón modificado: {name}')
        archive.write(path, prefix + name)
    archive.write(manifest, prefix + 'manifest.json')
    return dict(files=len(data['files']), manifest_sha256=sha(manifest))


if __name__ == '__main__':
    generate()
