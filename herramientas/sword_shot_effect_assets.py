"""Package the sword projectile mesh, original hand tracks and sound cues."""
import json
import re
import shutil
import struct
import wave
from zipfile import ZIP_STORED

from pulse_effect_assets import (EMITTER_CURVES, IDENTITY, PARTICLE_CURVES, bake, block, curve,
                                 expect, groups, list_body, scalar, vector)
from stomp_effect_assets import sound_cues
from strike_effect_assets import export_effect_bone
from sword_shot_assets import CLIP, RELEASE, ROOT as MOTION_ROOT
from weapon_assets import GAME, PROJECT, RACES, disk_path, prop, sha

ROOT=PROJECT/'dependencias/efectos-golpe-de-espada'
MESH='geompung.mde'
DIFFUSE='jangpung.jpg'
AUDIO=('Sound/sound/pc/warrior/skill/geompung.wav',
       'Sound/sound/pc/warrior/skill/geompung_v.wav',
       'Sound/sound/pc/warrior/skill/geompung_explo.wav',
       'sound2/sound/pc2/warrior/skill/gumpung.wav')
WAVS={f'sound{i}.wav' for i in range(len(AUDIO))}
FILES={MESH,'jangpung.tga','race0.m2attach','race4.m2attach',*WAVS}
PARTICLE_TEXTURES=('bottom_under.dds','ls1_1 copy.dds','bottom.dds','gwi_geom_bright copy.dds',
                   'newdaejin.dds','Rsotation of 3.dds','fire copy.dds','men.dds')
CHARGE_EVENT=.034063


def particle_sequence(source, name, expected_emitters):
    script=(source/name).read_text(encoding='utf-8-sig')
    shapes=groups(script,'Particle')
    if len(shapes)!=expected_emitters or groups(script,'Mesh') or groups(script,'Light'):
        raise ValueError(f'Composición de partículas incompatible: {name}')
    emitters=[]
    for group in shapes:
        emitter=block(group,'EmitterProperty')
        particle=block(group,'ParticleProperty')
        expect(particle,dict(SrcBlendType=5,DestBlendType=2))
        position=list_body(group,'TimeEventPosition').split()
        textures=re.findall(r'"([^"]+)"',list_body(particle,'TextureFiles'))
        shape=int(scalar(emitter,'EmitterShape'))
        if position[:2]!=['0.000000','"MOVING_TYPE_DIRECT"'] or len(position)!=5 or len(textures)!=1 or shape not in (0,2,3):
            raise ValueError(f'Emisor incompatible: {name}')
        direction=scalar(emitter,'EmitterAdvancedType')
        loop=bool(scalar(emitter,'CycleLoopEnable'))
        emitters.append(dict(event=0., start=scalar(group,'StartTime'),
                             cycle=scalar(emitter,'CycleLength'), cycles=int(scalar(emitter,'LoopCount')) if loop else 1,
                             maximum=int(scalar(emitter,'MaxEmissionCount')), shape=shape, bone=False,
                             edge=bool(scalar(emitter,'EmitterEmitFromEdgeFlag')),
                             inner=direction==2, outward=direction==1,
                             radius=scalar(emitter,'EmittingRadius') if shape==3 else 0.,
                             box=vector(emitter,'EmittingSize') if shape==2 else None,
                             jitter=vector(emitter,'EmittingDirection'), center=tuple(map(float,position[2:])),
                             facing=2 if scalar(particle,'StretchEnable') else 1,
                             texture=PARTICLE_TEXTURES.index(textures[0]),
                             emission={key:curve(emitter,'TimeEvent'+key) for key in EMITTER_CURVES},
                             appearance=[curve(particle,'TimeEvent'+key) for key in PARTICLE_CURVES]))
    return bake(emitters,lambda _:IDENTITY,frames=181,fps=60,texture_count=len(PARTICLE_TEXTURES))


def package_particles(archive, prefix):
    source=disk_path(RELEASE['projectile'][3:]).parent
    for race in (0,4):
        _,pack,job=RACES[race]
        animation=disk_path(f'ymir work/{pack}/{job}/skill/{CLIP}.msa')
        event=block(animation.read_text(encoding='utf-8-sig'),'Event00')
        expect(event,dict(MotionEventType=1,StartingTime=CHARGE_EVENT,AttachingEnable=1,FollowingEnable=1))
        if prop(event,'AttachingBoneName')!=RELEASE['bone'] or prop(event,'EffectFileName').lower()!='d:/ymir work/pc/warrior/effect/geompung_sword.mse':
            raise ValueError('Cambió el anclaje original de carga')
    flight=(source/'geompung.msf').read_text(encoding='utf-8-sig')
    expect(flight,dict(TailFlag=1,TailLength=.15,TailSize=7,TailShapeRect=0))
    if prop(flight,'BombEffect').lower()!='geompung_blow.mse' or '3427639039d' not in flight:
        raise ValueError('Cambió el impacto o el color de la estela')
    for index,name in enumerate(PARTICLE_TEXTURES):
        archive.write(source/name,prefix+f'particle{index}.dds')
    stats={}
    for phase,name in (('charge','geompung_sword.mse'),('impact','geompung_blow.mse')):
        data,stats[phase]=particle_sequence(source,name,5)
        archive.writestr(prefix+phase+'.m2effect',data)
    return stats


def verify_mesh(source):
    script=(source/'geompung.mse').read_text(encoding='utf-8-sig')
    meshes=groups(script,'Mesh')
    if len(meshes)!=1 or prop(meshes[0],'MeshFileName').lower()!=MESH:
        raise ValueError('Malla de Golpe de espada incompatible')
    mesh=meshes[0]
    expect(mesh,dict(StartTime=0,MeshAnimationLoopEnable=1,MeshAnimationLoopCount=25,
                     MeshAnimationFrameDelay=.02,MeshElementCount=3))
    tokens=list_body(mesh,'TimeEventPosition').split()
    if tokens[:2]!=['0.000000','"MOVING_TYPE_DIRECT"'] or len(tokens)!=5:
        raise ValueError('Desplazamiento de malla incompatible')
    tints=[]
    for i in range(3):
        element=block(mesh,f'MeshElement{i:02}')
        expect(element,dict(BillboardType=0,BlendingEnable=1,BlendingSrcType=3,BlendingDestType=2,
                            TextureAnimationLoopEnable=1,ColorOperationType=4))
        if list_body(element,'TimeEventAlpha').strip():
            raise ValueError('Curva de transparencia inesperada')
        tints.append(vector(element,'ColorFactor'))
    data=(source/MESH).read_bytes()
    if data[:11]!=b'EffectData\0' or struct.unpack_from('<II',data,11)!=(3,2):
        raise ValueError('Objeto MDE original incompatible')
    index=19
    for _ in range(3):
        texture=data[index+32:index+160].split(bytes(1),1)[0].decode('ascii').lower()
        v,i,u=struct.unpack_from('<III',data,index+160)
        if not texture.endswith(chr(92)+DIFFUSE) or (v,i,u)!=(325,1836,325):
            raise ValueError('Geometría o material incompatible')
        index+=172+2*(4+12*v+8*i+8*u)
    if index!=len(data):
        raise ValueError('Tamaño MDE original incompatible')
    return [float(x) for x in tokens[2:]],tints


def generate():
    from PIL import Image
    ROOT.mkdir(exist_ok=True)
    work=PROJECT/'build/sword-shot-effects71'
    work.mkdir(exist_ok=True)
    source=disk_path(RELEASE['projectile'][3:]).parent
    offset,tints=verify_mesh(source)
    flight=(source/'geompung.msf').read_text(encoding='utf-8-sig')
    expect(flight,dict(InitialVelocity=2000,HomingFlag=1,HomingMaxAngle=3,Gravity=0,BombRange=10,PierceCount=0))
    if vector(flight,'Acceleration')!=(0.,-3000.,0.):
        raise ValueError('Trayectoria original incompatible')
    sources={}
    def record(path):
        sources[path.relative_to(GAME).as_posix()]=sha(path)
    for name in ('geompung.mse','geompung.msf',MESH,DIFFUSE):
        record(source/name)
    shutil.copyfile(source/MESH,ROOT/MESH)
    with Image.open(source/DIFFUSE) as photo:
        photo.convert('RGB').save(ROOT/'jangpung.tga')
    for i,name in enumerate(AUDIO):
        path=GAME/'client/assets'/name
        record(path)
        with wave.open(str(path)) as audio:
            if audio.getnchannels() not in (1,2) or audio.getsampwidth() not in (1,2) or not 0<audio.getnframes()<audio.getframerate()*5:
                raise ValueError('Audio PCM de Golpe de espada incompatible')
        shutil.copyfile(path,ROOT/f'sound{i}.wav')
    cues={}
    for race in (0,4):
        _,pack,job=RACES[race]
        track,_=export_effect_bone(race,CLIP,MOTION_ROOT,work,record,RELEASE['bone'])
        shutil.copyfile(track,ROOT/f'race{race}.m2attach')
        sound=GAME/f'client/assets/{"sound_m" if race==0 else "sound2"}/sound/{pack}/{job}/skill/{CLIP}.mss'
        record(sound)
        cues[str(race)]=sound_cues(sound,AUDIO)
    manifest=dict(format='m2swordshotfx-v1',release=RELEASE['seconds'],offset=offset,tints=tints,
                  mesh_frame_seconds=.02,sound_cues=cues,sources=sources,
                  files={name:sha(ROOT/name) for name in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(mesh_parts=len(tints),sound_cues=cues)))


def package_sword_shot_effects(archive):
    manifest=ROOT/'manifest.json'
    data=json.loads(manifest.read_bytes())
    if data['format']!='m2swordshotfx-v1' or data['release']!=RELEASE['seconds'] or set(data['files'])!=FILES:
        raise ValueError('Catálogo audiovisual de Golpe de espada incompatible')
    prefix='assets/effects/sword-shot/'
    for name,digest in data['files'].items():
        path=ROOT/name
        if path.is_symlink() or not 0<path.stat().st_size<=2*1024*1024 or sha(path)!=digest:
            raise ValueError('Recurso de Golpe de espada alterado: '+name)
        if name in WAVS:
            archive.write(path,prefix+name,compress_type=ZIP_STORED)
        else:
            archive.write(path,prefix+name)
    archive.write(manifest,prefix+'manifest.json')
    particles=package_particles(archive,prefix)
    return dict(files=len(FILES)+1+len(PARTICLE_TEXTURES)+len(particles),
                manifest_sha256=sha(manifest),particles=particles)


if __name__=='__main__':
    generate()
