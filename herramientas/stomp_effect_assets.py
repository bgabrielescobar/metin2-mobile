"""Package the original basic Tocón emitters and animation sound cues."""
import json
import re
import shutil
import wave
from zipfile import ZIP_STORED

from pulse_effect_assets import (EMITTER_CURVES, PARTICLE_CURVES, bake, block, bone_sampler,
                                 curve, expect, groups, list_body, scalar, vector)
from stomp_assets import CLIP, EVENT, ROOT as MOTION_ROOT
from strike_effect_assets import BONE, export_effect_bone
from weapon_assets import GAME, PROJECT, RACES, disk_path, prop, sha

ROOT = PROJECT/'dependencias/efectos-tocon'
EFFECT = 'daejingak.mse'
TEXTURES = ('amseup.dds', 'spark copy.dds', 'bottom_under.dds', 'newdaejin.dds')
AUDIO = ('Sound/sound/pc/warrior/skill/daejin_v1.wav',
         'Sound/sound/pc/warrior/skill/daejin_v2.wav',
         'Sound/sound/pc/warrior/skill/daejin.wav',
         'sound2/sound/pc2/warrior/skill/daejingak.wav')
WAVS = {f'sound{i}.wav' for i in range(len(AUDIO))}
FILES = {*TEXTURES, *WAVS, 'race0.m2effect', 'race4.m2effect'}


def position(group):
    rows = [row.split() for row in list_body(group, 'TimeEventPosition').splitlines() if row.strip()]
    direct, bezier = '"MOVING_TYPE_DIRECT"', '"MOVING_TYPE_BEZIER_CURVE"'
    if len(rows)==1 and rows[0][:2]==['0.000000', direct] and len(rows[0])==5:
        point = tuple(map(float, rows[0][2:]))
        return lambda _:point
    if len(rows)==2 and rows[0][:2]==['0.000000', bezier] and rows[1][1]==direct and len(rows[0])==8 and len(rows[1])==5:
        start = tuple(map(float, rows[0][2:5]))
        control = tuple(a+b for a,b in zip(start, map(float, rows[0][5:])))
        end = tuple(map(float, rows[1][2:5]))
        duration = float(rows[1][0])
        def sample(time):
            t=min(1., time/duration)
            return tuple(a*(1-t)**2+2*b*t*(1-t)+c*t*t for a,b,c in zip(start,control,end))
        return sample
    raise ValueError('Trayectoria original de Tocón incompatible')


def load_emitters(source):
    text = source.read_text(encoding='utf-8-sig')
    if groups(text, 'Mesh') or groups(text, 'Light'):
        raise ValueError('Geometría o luz no admitida en Tocón')
    emitters = []
    for group in groups(text, 'Particle'):
        e = block(group, 'EmitterProperty')
        p = block(group, 'ParticleProperty')
        expect(e, dict(CycleLoopEnable=0, LoopCount=0, EmitterAdvancedType=0, EmitterEmitFromEdgeFlag=0))
        expect(p, dict(SrcBlendType=5, DestBlendType=2, ColorOperationType=4, RotationType=0, RotationSpeed=0,
                       RotationRandomStartingBegin=0, RotationRandomStartingEnd=0, TexAniType=0))
        if any(v for _,v in curve(e,'TimeEventEmittingAngularVelocity')) or any(
                v for name in ('Gravity','AirResistance','Rotation') for _,v in curve(p,'TimeEvent'+name)):
            raise ValueError('Física de partícula no admitida en Tocón')
        shape = int(scalar(e, 'EmitterShape'))
        facing = {(3,0):0,(1,1):2}.get((scalar(p,'BillboardType'),scalar(p,'StretchEnable')))
        texture = re.findall(r'"([^"\n]+)"',list_body(p,'TextureFiles'))
        if shape not in (0,2) or facing is None or len(texture)!=1 or texture[0] not in TEXTURES:
            raise ValueError('Emisor de Tocón incompatible')
        emitters.append(dict(event=EVENT['impact'], start=scalar(group,'StartTime'), cycle=scalar(e,'CycleLength'),
                             maximum=int(scalar(e,'MaxEmissionCount')), shape=shape, radius=0., inner=False,
                             box=vector(e,'EmittingSize') if shape==2 else None,
                             jitter=vector(e,'EmittingDirection'), position=position(group), bone=True,
                             follow=bool(scalar(p,'AttachEnable')), facing=facing, texture=TEXTURES.index(texture[0]),
                             emission={key:curve(e,'TimeEvent'+key) for key in EMITTER_CURVES},
                             appearance=[curve(p,'TimeEvent'+key) for key in PARTICLE_CURVES]))
    if len(emitters)!=4 or sum(e['follow'] for e in emitters)!=3:
        raise ValueError('Cambió la composición de los emisores originales')
    return emitters


def sound_cues(path, audio=AUDIO):
    text=path.read_text(encoding='utf-8-sig')
    codes={name.split('/',1)[1]:i for i,name in enumerate(audio)}
    rows=[(float(time),codes[name]) for time,name in re.findall(r'^SoundData\d+\s+([\d.]+)\s+"([^"]+)"',text,re.M)]
    if not rows or len(rows)!=int(scalar(text,'SoundDataCount')) or len(rows)>len(audio):
        raise ValueError('Guion de sonido de Tocón incompatible')
    return sorted(rows)


def generate():
    ROOT.mkdir(exist_ok=True)
    work=PROJECT/'build/stomp-effects69'
    work.mkdir(exist_ok=True)
    source=disk_path('ymir work/pc/warrior/effect/'+EFFECT)
    emitters=load_emitters(source)
    inputs={}
    def record(path):
        inputs[path.relative_to(GAME).as_posix()]=sha(path)
    record(source)
    for texture in TEXTURES:
        record(source.parent/texture)
        shutil.copyfile(source.parent/texture,ROOT/texture)
    for i, source_name in enumerate(AUDIO):
        path=GAME/'client/assets'/source_name
        with wave.open(str(path)) as sound:
            if sound.getnchannels() not in (1,2) or sound.getsampwidth() not in (1,2) or not 0<sound.getnframes()<sound.getframerate()*5:
                raise ValueError('Audio PCM de Tocón incompatible')
        record(path)
        shutil.copyfile(path,ROOT/f'sound{i}.wav')
    stats,attachments,cues = {},{},{}
    for race in (0,4):
        _,pack,job=RACES[race]
        base=f'ymir work/{pack}/{job}'
        msa=disk_path(f'{base}/skill/{CLIP}.msa')
        effect=block(msa.read_text(encoding='utf-8-sig'),'Event00')
        expect(effect,dict(MotionEventType=1,StartingTime=EVENT['impact'],IndependentFlag=0,AttachingEnable=1,FollowingEnable=1))
        if prop(effect,'AttachingBoneName')!=BONE or prop(effect,'EffectFileName').lower()!='d:/ymir work/pc/warrior/effect/'+EFFECT:
            raise ValueError('Cambió el evento original de Tocón')
        offset=vector(effect,'EffectPosition')
        track,attachments[str(race)]=export_effect_bone(race,CLIP,MOTION_ROOT,work,record)
        sample=bone_sampler(track)
        def origin(time):
            matrix=list(sample(time))
            for i,translation in enumerate(offset):
                matrix[12+i]+=translation
            return matrix
        payload,stats[str(race)]=bake(emitters,origin,frames=121,fps=60,texture_count=len(TEXTURES),ground=True)
        (ROOT/f'race{race}.m2effect').write_bytes(payload)
        sound_script=GAME/f'client/assets/{"sound_m" if race==0 else "sound2"}/sound/{pack}/{job}/skill/{CLIP}.mss'
        record(sound_script)
        cues[str(race)]=sound_cues(sound_script)
    manifest=dict(format='m2stompfx-v1',event=EVENT['impact'],particle_emitters=len(emitters),
                  particle_stats=stats,bone=BONE,attachments=attachments,sound_cues=cues,source_inputs=inputs,
                  files={name:sha(ROOT/name) for name in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(particles=stats,sound_cues=cues)))


def package_stomp_effects(archive):
    manifest=ROOT/'manifest.json'
    data=json.loads(manifest.read_bytes())
    if data['format']!='m2stompfx-v1' or data['event']!=EVENT['impact'] or set(data['files'])!=FILES:
        raise ValueError('Catálogo de efectos de Tocón incompatible')
    for name,digest in data['files'].items():
        path=ROOT/name
        if path.is_symlink() or not 0<path.stat().st_size<=2*1024*1024 or sha(path)!=digest:
            raise ValueError('Recurso de Tocón alterado: '+name)
        prefix='assets/effects/stomp/'
        if name in WAVS:
            archive.write(path,prefix+name,compress_type=ZIP_STORED)
        else:
            archive.write(path,prefix+name)
    archive.write(manifest,'assets/effects/stomp/manifest.json')
    return dict(files=len(FILES)+1,manifest_sha256=sha(manifest))


if __name__=='__main__':
    generate()
