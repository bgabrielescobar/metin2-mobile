"""PC yongpa motion, hand tracks and detached flight particles."""
import math
import tempfile
from pathlib import Path

from class_skill_assets import pc_asset
from flying_talisman_assets import read_emitter
from pulse_effect_assets import IDENTITY, bake, block, expect, groups, scalar, vector
from strike_effect_assets import export_effect_bone
from weapon_assets import PROJECT, canonical, prop

PREFIX = 'assets/effects/dragon-shot/'
ROOT = 'ymir work/pc/shaman/effect/'
TEXTURES = ('dhead.dds','wind.dds','bottom.dds','shamandust.dds','gatein.dds')
SUFFIXES = ('','_2','_3','_4')


def check_motion(model, suffix):
    base = f'ymir work/{model}/shaman/skill/'
    text = pc_asset(base+'yongpa'+suffix+'.msa').read_text(encoding='utf-8-sig')
    expect(text, dict(MotionDuration=1.5))
    if canonical(prop(text,'MotionFileName')) != base+'shoot.gr2':
        raise ValueError('Unexpected Dragon Shot pose')
    fly, prep = block(text,'Event00'), block(text,'Event01')
    expect(fly,dict(MotionEventType=6,StartingTime=1.069343,AttachingEnable=1))
    expect(prep,dict(MotionEventType=1,StartingTime=.441606,AttachingEnable=1,FollowingEnable=1))
    if any(prop(event,'AttachingBoneName')!='equip_right' for event in (fly,prep)):
        raise ValueError('Unexpected Dragon Shot hand')
    if canonical(prop(fly.lower(),'flyfilename'))!=ROOT+'yongpa'+suffix+'.msf':
        raise ValueError('Unexpected Dragon Shot flight')
    for i,time in enumerate((1.193431,1.445256)):
        hit = block(text,f'Event0{i+3}')
        expect(hit,dict(MotionEventType=4,StartingTime=time,DuringTime=.2,HitLimitCount=5,
                        SphereDataCount=1,EnableHitProcess=1,Radius=200))
        if vector(hit,'Position')!=(0.,-200.-400.*i,150.):
            raise ValueError('Unexpected Dragon Shot contact')
    return canonical(prop(prep,'EffectFileName'))


def visible_alpha(keys):
    # Negative PC alpha is transparent. Insert the zero crossings before clamping
    # so that the two gatein layers retain their original fade timing.
    result = []
    for i,(time,alpha) in enumerate(keys):
        if i:
            previous,a = keys[i-1]
            if a*alpha<0:
                result.append((previous+(time-previous)*a/(a-alpha),0.))
        result.append((time,max(0.,alpha)))
    return result


def package_dragon_shot(archive):
    stats = []
    with tempfile.TemporaryDirectory(dir=PROJECT/'build') as scratch:
        for race in (3,7):
            track,_ = export_effect_bone(race,'yongpa',None,Path(scratch),lambda _:None,'equip_right')
            archive.write(track,PREFIX+f'{race}.m2attach')
    for name in (*TEXTURES,'dhead.mde','dheads.mde'):
        archive.write(pc_asset(ROOT+name),PREFIX+name)
    for grade,suffix in enumerate(SUFFIXES):
        prep = check_motion('pc',suffix)
        if check_motion('pc2',suffix)!=prep:
            raise ValueError('Dragon Shot models disagree')
        msf = pc_asset(ROOT+'yongpa'+suffix+'.msf').read_text(encoding='utf-8-sig')
        speed = 1800 if grade<2 else 2000
        distance = (1250,1850,2050,2050)[grade]
        expect(msf,dict(InitialVelocity=speed,Range=distance,HomingFlag=0,MaintainParallelFlag=1))
        attachments = groups(msf,'AttachData')
        if len(attachments)!=min(grade+1,3):
            raise ValueError('Unexpected dragon count')
        flight = canonical(prop(attachments[0],'AttachFile'),ROOT.rstrip('/'))
        for i, attachment in enumerate(attachments):
            if canonical(prop(attachment,'AttachFile'),ROOT.rstrip('/'))!=flight:
                raise ValueError('Unexpected dragon shape')
            if grade:
                expect(attachment,dict(FlyType=3,Roll=(50,-50,100)[i],Amplitude=(50,50,100)[i],Period=.5))
        for channel,path in enumerate((prep,flight)):
            text = pc_asset(path).read_text(encoding='utf-8-sig')
            mesh, = groups(text,'Mesh')
            if prop(mesh,'MeshFileName')!=('dhead.mde' if channel else 'dheads.mde'):
                raise ValueError('Changed Dragon Shot mesh')
            layers = []
            for layer in groups(text,'Particle'):
                loops = int(scalar(layer,'LoopCount'))
                looping = bool(scalar(layer,'CycleLoopEnable'))
                cycles = loops or (math.ceil(1.1/scalar(layer,'CycleLength')) if looping else 1)
                emitter = read_emitter(layer,0.,5,textures=TEXTURES,projectile=True,allow_gravity=True,
                                       cycles=cycles,loop_count=loops,loop_enabled=looping,attach=1-channel)
                emitter["appearance"][-1] = visible_alpha(emitter["appearance"][-1])
                layers.append(emitter)
            end = max(e['start']+e['cycle']*e['cycles']+max(v for _,v in e['emission']['LifeTime']) for e in layers)
            payload,summary = bake(layers,lambda _:IDENTITY,frames=math.ceil(end*60)+3,fps=60,
                                   texture_count=len(TEXTURES),enhanced=True)
            archive.writestr(PREFIX+f'{grade}-{channel}.m2effect',payload)
            stats.append(summary)
    return dict(tracks=stats,textures=len(TEXTURES))
