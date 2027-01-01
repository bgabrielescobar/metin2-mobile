"""Package the original Golpe mesh, three waves and twelve MSE emitters."""
import json
import re
import shutil
import struct
import subprocess

from pulse_effect_assets import (EMITTER_CURVES, PARTICLE_CURVES, bake, block,
                                 bone_sampler, curve, expect, groups, list_body,
                                 scalar, vector)
from weapon_assets import GAME, PROJECT, RACES, canonical, disk_path, prop, sha

ROOT = PROJECT/'dependencias/efectos-golpe'
EFFECT = 'gyeoksantau_triple.mse'
MESH = 'gyeoksantau.mde'
DIFFUSE = 'levelupenuri4 copy_red.jpg'
TEXTURES = ('bottom_under.dds', 'spark copy.dds', 'sparkred.dds')
EVENT = .943590
BONE = 'Bip01 Footsteps'
WAVES = [(0., (0., 0., 0.)), (.044, (0., -209.577682, 0.)), (.100, (0., -407.930389, 0.))]
FILES = {MESH, 'wave.tga', *TEXTURES} | {f'race{race}/{name}' for race in (0, 4)
                                        for name in ('particles.m2effect', 'footsteps.m2attach')}


def position(group):
    fields = list_body(group, 'TimeEventPosition').split()
    if fields[:2] == ['0.000000', '"MOVING_TYPE_DIRECT"'] and len(fields) == 5:
        return tuple(map(float, fields[2:5]))
    # For a single Bezier key the original position sampler returns the
    # key position directly. Its tangent matters only between two keys.
    if fields[:2] == ['0.000000', '"MOVING_TYPE_BEZIER_CURVE"'] and len(fields) == 8:
        return tuple(map(float, fields[2:5]))
    raise ValueError('El emisor de Golpe tiene una trayectoria no compatible')


def verify_mesh(text, path):
    data = groups(text, 'Mesh')
    offsets = [(scalar(g, 'StartTime'), position(g)) for g in data]
    if offsets != WAVES:
        raise ValueError('Cambió la secuencia de las ondas originales')
    for g in data:
        if prop(g, 'MeshFileName').lower() != MESH:
            raise ValueError('La malla de Golpe no coincide')
        expect(g, dict(MeshAnimationLoopEnable=0, MeshAnimationLoopCount=0,
                       MeshAnimationFrameDelay=.007, MeshElementCount=1))
        m = block(g, 'MeshElement00')
        expect(m, dict(BillboardType=0, BlendingEnable=1, BlendingSrcType=3,
                       BlendingDestType=2, TextureAnimationLoopEnable=1,
                       TextureAnimationFrameDelay=.020, TextureAnimationStartFrame=0,
                       ColorOperationType=4))
        if list_body(m, 'TimeEventAlpha').strip() or vector(m, 'ColorFactor') != (1.,)*4:
            raise ValueError('El color de la malla original cambió')
    data = path.read_bytes()
    if (data[:11] != b'EffectData\0' or struct.unpack_from('<II', data, 11) != (1, 31)
            or data[51:179].split(b'\0', 1)[0].decode('ascii').lower().split(chr(92))[-1] != DIFFUSE):
        raise ValueError('MDE o textura original incompatible')


def load_emitters(text):
    result = []
    if groups(text, 'Light'):
        raise ValueError('Golpe contiene luces imprevistas')
    for group in groups(text, 'Particle'):
        e = block(group, 'EmitterProperty')
        p = block(group, 'ParticleProperty')
        expect(e, dict(CycleLoopEnable=0, LoopCount=0, EmitterEmitFromEdgeFlag=0,
                       EmitterAdvancedType=0))
        expect(p, dict(SrcBlendType=5, DestBlendType=2, ColorOperationType=4, AttachEnable=0,
                       RotationType=0, RotationSpeed=0, RotationRandomStartingBegin=0, RotationRandomStartingEnd=0))
        for base, key in ((p, 'Gravity'), (p, 'AirResistance'), (p, 'Rotation')):
            if any(v for _, v in curve(base, 'TimeEvent'+key)):
                raise ValueError('Propiedad no compatible del emisor: '+key)
        shape = int(scalar(e, 'EmitterShape'))
        kinds = {(3, 0): 0, (1, 1): 2}
        facing = kinds.get((scalar(p, 'BillboardType'), scalar(p, 'StretchEnable')))
        texture = re.findall(r'"([^"\n]+)"', list_body(p, 'TextureFiles'))
        if shape not in (0, 1, 3) or facing is None or len(texture)!=1 or texture[0] not in TEXTURES:
            raise ValueError('Emisor de Golpe incompatible')
        result.append(dict(event=EVENT, start=scalar(group, 'StartTime'), cycle=scalar(e, 'CycleLength'),
                           maximum=int(scalar(e, 'MaxEmissionCount')), shape=shape, edge=False, inner=False,
                           radius=scalar(e, 'EmittingRadius') if shape else 0.,
                           jitter=vector(e, 'EmittingDirection'), center=position(group),
                           angular=curve(e, 'TimeEventEmittingAngularVelocity'),
                           texture=TEXTURES.index(texture[0]), facing=facing, bone=True,
                           emission={k:curve(e, 'TimeEvent'+k) for k in EMITTER_CURVES},
                           appearance=[curve(p, 'TimeEvent'+k) for k in PARTICLE_CURVES]))
    if len(result)!=12:
        raise ValueError('Cantidad de emisores de Golpe incompatible')
    return result


def export_effect_bone(race, clip, motion_root, work, record, bone=BONE, *, fallback_to_actor=False):
    converter=PROJECT/'build/weapon-export15/Release/m2_weapon_export.exe'
    weapon=GAME/'client/assets/item/ymir work/item/weapon/00010.gr2'
    script,pack,job=RACES[race]
    base=f'ymir work/{pack}/{job}'
    msa=disk_path(base+f'/skill/{clip}.msa')
    motion_script=msa.read_text(encoding='utf-8-sig')
    msm=GAME/'client/assets/root/msm'/(script+'.msm')
    config=msm.read_text(encoding='utf-8-sig')
    body=disk_path(canonical(prop(block(config,'ShapeData00'),'Model',prop(config,'BaseModelFileName')),base))
    motion=disk_path(canonical(prop(motion_script,'MotionFileName'),base))
    for path in (msa,msm,body,motion):
        record(path)
    target=work/f'race{race}.m2model'
    export=subprocess.run([converter,target,body,motion,'--attach',weapon,bone],capture_output=True,timeout=60)
    track=target.with_suffix('.m2attach')
    if export.returncode:
        if not (fallback_to_actor or (bone==BONE and race==4)) or b'Original attachment bone not found' not in export.stderr:
            export.check_returncode()
        # The desktop effect falls back to the actor matrix when this
        # bone is missing on the original woman's skeleton.
        timing=motion_root/f'race{race}/{clip}.m2bones'
        record(timing)
        frames=struct.unpack_from('<I',timing.read_bytes(),12)[0]
        fps,duration=struct.unpack_from('<2f',timing.read_bytes(),20)
        identity=struct.pack('<16f',1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1)
        track.write_bytes(struct.pack('<8sIIIffI',b'M2ATTACH',1,frames,1,fps,duration,0)+identity*frames)
        return track,'actor'
    return track,'footsteps'


def generate():
    from PIL import Image

    ROOT.mkdir(exist_ok=True)
    work=PROJECT/'build/strike-effects67'
    work.mkdir(exist_ok=True)
    source=disk_path('ymir work/pc/warrior/effect/'+EFFECT).parent
    text=(source/EFFECT).read_text(encoding='utf-8-sig')
    verify_mesh(text, source/MESH)
    emitters=load_emitters(text)
    inputs={}
    def record(path):
        inputs[path.relative_to(GAME).as_posix()]=sha(path)
    for name in (EFFECT, DIFFUSE, MESH, *TEXTURES):
        record(source/name)
    for name in (MESH, *TEXTURES):
        shutil.copyfile(source/name, ROOT/name)
    # The Android texture decoder consumes TGA/DDS. Preserve the original
    # JPEG's decoded RGB pixels without a second lossy encoding.
    with Image.open(source/DIFFUSE) as image:
        image.convert('RGB').save(ROOT/'wave.tga')
    stats={}
    attachments={}
    for race in (0,4):
        script,pack,job=RACES[race]
        base=f'ymir work/{pack}/{job}'
        msa=disk_path(base+'/skill/gyeoksan.msa')
        motion_script=msa.read_text(encoding='utf-8-sig')
        event=block(motion_script, 'Event00')
        expect(event, dict(MotionEventType=1, StartingTime=EVENT, IndependentFlag=0, AttachingEnable=1, FollowingEnable=1))
        if prop(event, 'AttachingBoneName')!=BONE or vector(event, 'EffectPosition')!=(0.,-100.,0.) or \
                prop(event, 'EffectFileName').lower()!='d:/ymir work/pc/warrior/effect/'+EFFECT:
            raise ValueError('Cambió el evento de Golpe en el MSA')
        track,attachments[str(race)]=export_effect_bone(
            race,'gyeoksan',PROJECT/'dependencias/golpe',work,record)
        sample=bone_sampler(track)
        def origin(time):
            matrix=list(sample(time))
            matrix[13]-=100.
            return matrix
        race_root=ROOT/f'race{race}'
        race_root.mkdir(exist_ok=True)
        payload,stats[str(race)]=bake(emitters,origin,frames=121,fps=60,texture_count=len(TEXTURES),ground=True)
        (race_root/'particles.m2effect').write_bytes(payload)
        shutil.copyfile(track,race_root/'footsteps.m2attach')
    manifest=dict(format='m2strikefx-v1',event=EVENT,waves=WAVES,mesh_frames=31,mesh_frame_delay=.007,
                  particle_emitters=len(emitters),particle_stats=stats,bone=BONE,attachments=attachments,source_inputs=inputs,
                  files={name:sha(ROOT/name) for name in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(stats))


def package_strike_effects(archive):
    manifest=ROOT/'manifest.json'
    data=json.loads(manifest.read_bytes())
    if data['format']!='m2strikefx-v1' or data['event']!=EVENT or set(data['files'])!=FILES:
        raise ValueError('Catálogo de efectos de Golpe incompatible')
    for name,digest in data['files'].items():
        path=ROOT/name
        if path.is_symlink() or not path.resolve().is_relative_to(ROOT.resolve()) or path.stat().st_size>2*1024*1024 or sha(path)!=digest:
            raise ValueError('Recurso de Golpe alterado: '+name)
        archive.write(path,'assets/effects/strike/'+name)
    archive.write(manifest,'assets/effects/strike/manifest.json')
    return dict(files=len(FILES)+1,manifest_sha256=sha(manifest))


if __name__=='__main__':
    generate()
