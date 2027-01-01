"""Export original Dark Strike preparation, flight and impact for all grades."""
import json
import re
import shutil
import struct

from class_skill_assets import MASTER_SUFFIXES, pc_asset
from pulse_effect_assets import (EMITTER_CURVES, IDENTITY, PARTICLE_CURVES, bake, block, curve,
                                 expect, groups, list_body, scalar, vector)
from strike_effect_assets import export_effect_bone
from weapon_assets import GAME, PROJECT, canonical, prop, sha

ROOT = PROJECT/'dependencias/efectos-golpe-oscuro'
MOTIONS = PROJECT/'dependencias/sura-skills'
TEXTURES = ('black_energy copy.dds', '16 copy.dds', 'white_energy copy.dds')
GRADE_LAYERS = (3, 4, 5, 6)
PREP_TIME = .034615
BONE = 'Bip01 L Finger22'
FILES = ({f'texture{i}.dds' for i in range(len(TEXTURES))} | {f'race{i}.m2attach' for i in (2, 6)} |
         {f'grade{grade}-{layer}.m2effect' for grade,n in enumerate(GRADE_LAYERS) for layer in range(n)})


def alpha_blend(grade, layer):
    return layer < 2 or (grade >= 2 and layer % 2 == 1)


def read_emitter(group, grade, layer):
    e, p = (block(group, name+'Property') for name in ('Emitter','Particle'))
    expect(e, dict(CycleLoopEnable=0, LoopCount=0))
    expect(p, dict(SrcBlendType=5, DestBlendType=6 if alpha_blend(grade,layer) else 2,
                   BillboardType=1, AttachEnable=1, TexAniType=0,
                   RotationRandomStartingBegin=0, RotationRandomStartingEnd=0))
    if any(v for key in ('Gravity','AirResistance') for _,v in curve(p,'TimeEvent'+key)):
        raise ValueError('Unsupported Dark Strike particle physics')
    position = list_body(group,'TimeEventPosition').split()
    shape, direction = (int(scalar(e,key)) for key in ('EmitterShape','EmitterAdvancedType'))
    rotation, mode = (int(scalar(p,key)) for key in ('RotationType','ColorOperationType'))
    if position[:2]!=['0.000000','"MOVING_TYPE_DIRECT"'] or len(position)!=5 or shape not in (0,3) or \
       direction not in (0,2) or rotation not in (0,1) or mode not in (4,5):
        raise ValueError('Unsupported Dark Strike emitter')
    textures = tuple(TEXTURES.index(name) for name in re.findall(r'"([^"]+)"',list_body(p,'TextureFiles')))
    return dict(event=PREP_TIME,start=scalar(group,'StartTime'),cycle=scalar(e,'CycleLength'),
                maximum=int(scalar(e,'MaxEmissionCount')),shape=shape,bone=False,
                edge=bool(scalar(e,'EmitterEmitFromEdgeFlag')),inner=direction==2,
                radius=scalar(e,'EmittingRadius') if shape==3 else 0.,jitter=vector(e,'EmittingDirection'),
                center=tuple(map(float,position[2:])),facing=2 if scalar(p,'StretchEnable') else 1,
                texture=textures[0],texture_options=textures if len(textures)>1 and scalar(p,'TexAniRandomStartFrameEnable') else (),
                angular=curve(e,'TimeEventEmittingAngularVelocity'),modulate2x=mode==5,
                rotation_curve=curve(p,'TimeEventRotation') if rotation==1 else (),
                emission={key:curve(e,'TimeEvent'+key) for key in EMITTER_CURVES},
                appearance=[curve(p,'TimeEvent'+key) for key in PARTICLE_CURVES])


def generate():
    ROOT.mkdir(parents=True,exist_ok=True)
    work=PROJECT/'build/dark-strike-effects'
    work.mkdir(exist_ok=True)
    sources={}
    def record(path):
        sources[path.relative_to(GAME).as_posix()]=sha(path)
    for race in (2,6):
        track,_=export_effect_bone(race,'maryeong',MOTIONS,work,record,BONE)
        shutil.copyfile(track,ROOT/f'race{race}.m2attach')
    for grade,suffix in enumerate(('',*MASTER_SUFFIXES)):
        variants=set()
        for pack in ('pc','pc2'):
            msa=pc_asset(f'ymir work/{pack}/sura/skill/maryeong{suffix}.msa')
            record(msa)
            data=msa.read_text(encoding='utf-8-sig')
            event=block(data,'Event00')
            expect(event,dict(MotionEventType=1,StartingTime=PREP_TIME,AttachingEnable=1,FollowingEnable=1))
            expect(block(data,'Event01'),dict(MotionEventType=6,StartingTime=.738462))
            if prop(event,'AttachingBoneName')!=BONE or vector(event,'EffectPosition')!=(0.,-10.,10.):
                raise ValueError('Dark Strike hand attachment changed')
            variants.add(pc_asset(canonical(prop(event,'EffectFileName'))))
        source,=variants
        record(source)
        text=source.read_text(encoding='utf-8-sig')
        emitters=groups(text,'Particle')
        if len(emitters)!=GRADE_LAYERS[grade] or groups(text,'Mesh') or groups(text,'Light'):
            raise ValueError('Dark Strike emitter count changed')
        for layer,group in enumerate(emitters):
            payload,_=bake([read_emitter(group,grade,layer)],lambda _:IDENTITY,
                           frames=89,fps=60,texture_count=len(TEXTURES),enhanced=True)
            (ROOT/f'grade{grade}-{layer}.m2effect').write_bytes(payload)
    for i,name in enumerate(TEXTURES):
        texture=source.parent/name
        record(texture)
        shutil.copyfile(texture,ROOT/f'texture{i}.dds')
    manifest=dict(format='m2darkcharge-v1',sources=sources,files={f:sha(ROOT/f) for f in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')


def package_dark_strike_effects(archive):
    manifest=ROOT/'manifest.json'
    data=json.loads(manifest.read_bytes())
    if data['format']!='m2darkcharge-v1' or set(data['files'])!=FILES:
        raise ValueError('Invalid Dark Strike preparation catalog')
    for name,expected in data['files'].items():
        path=ROOT/name
        if path.is_symlink() or not 0<path.stat().st_size<=2*1024*1024 or sha(path)!=expected:
            raise ValueError(f'Changed Dark Strike asset: {name}')
        archive.write(path,f'assets/effects/dark-strike/{name}')
    archive.write(manifest,'assets/effects/dark-strike/manifest.json')
    return dict(files=len(FILES),manifest_sha256=sha(manifest))


FLIGHT = ROOT/'flight'
FLIGHT_TEXTURES = ('black_energy copy.dds','y_ball_ring copy.dds','y_ball_core copy.dds',
                   'pa_beop_sul copy.dds','lens_orange.dds','mine_edge copy.dds','y_splash.dds')
FLIGHT_LAYERS = (3,4,4,4)
IMPACT_LAYERS = 5
FLIGHT_FILES = ({'ball.mde','black_ball copy.tga','race2.m2attach','race6.m2attach'} |
                {f'particle{i}.dds' for i in range(len(FLIGHT_TEXTURES))} |
                {f'{phase}{grade}-{layer}.m2effect' for grade,n in enumerate(FLIGHT_LAYERS)
                 for phase,count in (('fly',n),('impact',IMPACT_LAYERS)) for layer in range(count)})
MESH_OFFSETS = ((68.293282,), (68.292999,112.274002), (68.292999,108.736), (68.292999,108.736))


def read_projectile_emitter(group, phase, layer):
    flight=phase=='fly'
    e,p=(block(group,name+'Property') for name in ('Emitter','Particle'))
    expect(e,dict(CycleLoopEnable=int(flight),LoopCount=0))
    expect(p,dict(SrcBlendType=5,DestBlendType=6 if layer==0 else 2,ColorOperationType=4,
                  AttachEnable=int(flight and layer in (0,2)),RotationRandomStartingBegin=0,
                  RotationRandomStartingEnd=0))
    if any(v for _,v in curve(p,'TimeEventGravity')):
        raise ValueError('Unsupported Dark Strike projectile gravity')
    position=list_body(group,'TimeEventPosition').split()
    shape,direction=(int(scalar(e,key)) for key in ('EmitterShape','EmitterAdvancedType'))
    billboard,rotation,animation=(int(scalar(p,key)) for key in ('BillboardType','RotationType','TexAniType'))
    stretch=bool(scalar(p,'StretchEnable'))
    if (position[:2]!=['0.000000','"MOVING_TYPE_DIRECT"'] or len(position)!=5 or shape not in (0,2,3)
        or direction not in (0,1) or rotation not in (0,1,4) or animation not in (0,3)
        or billboard not in (1,2,3) or (billboard==2 and not stretch)):
        raise ValueError('Unsupported Dark Strike projectile emitter')
    name,=re.findall(r'"([^"]+)"',list_body(p,'TextureFiles'))
    return dict(event=0.,start=scalar(group,'StartTime'),cycle=scalar(e,'CycleLength'),cycles=4 if flight else 1,
                maximum=int(scalar(e,'MaxEmissionCount')),shape=shape,bone=False,inner=False,outward=direction==1,
                edge=bool(scalar(e,'EmitterEmitFromEdgeFlag')),radius=scalar(e,'EmittingRadius') if shape==3 else 0.,
                box=vector(e,'EmittingSize') if shape==2 else (),jitter=vector(e,'EmittingDirection'),
                center=tuple(map(float,position[2:])),facing=2 if stretch else 0 if billboard==3 else 1,
                texture=FLIGHT_TEXTURES.index(name),angular=curve(e,'TimeEventEmittingAngularVelocity'),
                drag=curve(p,'TimeEventAirResistance'),spin=scalar(p,'RotationSpeed') if rotation==4 else 0.,
                rotation_curve=curve(p,'TimeEventRotation') if rotation==1 else (),
                emission={key:curve(e,'TimeEvent'+key) for key in EMITTER_CURVES},
                appearance=[curve(p,'TimeEvent'+key,min_time=-.02) for key in PARTICLE_CURVES])


def generate_flight():
    FLIGHT.mkdir(parents=True,exist_ok=True)
    work=PROJECT/'build/dark-strike-flight'
    work.mkdir(exist_ok=True)
    sources={}
    def record(path):
        sources[path.relative_to(GAME).as_posix()]=sha(path)
    for race in (2,6):
        track,_=export_effect_bone(race,'maryeong',MOTIONS,work,record,'Bip01 L Hand')
        shutil.copyfile(track,FLIGHT/f'race{race}.m2attach')
    for grade,suffix in enumerate(('',*MASTER_SUFFIXES)):
        variants=set()
        for pack in ('pc','pc2'):
            msa=pc_asset(f'ymir work/{pack}/sura/skill/maryeong{suffix}.msa')
            record(msa)
            event=block(msa.read_text(encoding='utf-8-sig'),'Event01')
            expect(event,dict(MotionEventType=6,StartingTime=.738462,AttachingEnable=1))
            if prop(event,'AttachingBoneName')!='Bip01 L Hand' or vector(event,'FlyPosition')!=(0.,0.,0.):
                raise ValueError('Dark Strike launch attachment changed')
            virtual=re.search(r'^\s*flyfilename\s+"([^"]+)"',event,re.M|re.I).group(1)
            variants.add(pc_asset(canonical(virtual)))
        flight,=variants
        record(flight)
        text=flight.read_text(encoding='utf-8-sig')
        expect(text,dict(InitialVelocity=3000,HomingFlag=1,HomingStartTime=0,HomingMaxAngle=180,
                         Gravity=0,Range=10000,BombRange=10,PierceCount=0,HitOnBackground=0,HitOnAnotherMonster=0))
        attachment=block(text,'AttachData')
        expect(attachment,dict(Type=1,FlyType=1,TailFlag=0))
        if vector(text,'Acceleration')!=(0.,-100.,0.):
            raise ValueError('Dark Strike projectile acceleration changed')
        effect=flight.parent/prop(attachment,'AttachFile')
        record(effect)
        visual=effect.read_text(encoding='utf-8-sig')
        offsets=[]
        for mesh in groups(visual,'Mesh'):
            expect(mesh,dict(StartTime=0,MeshAnimationLoopEnable=1,MeshAnimationLoopCount=0,
                             MeshAnimationFrameDelay=.022,MeshElementCount=1))
            element=block(mesh,'MeshElement00')
            expect(element,dict(BillboardType=0,BlendingEnable=1,BlendingSrcType=3,BlendingDestType=6,
                                ColorOperationType=4))
            if prop(mesh,'MeshFileName')!='ball.mde' or vector(element,'ColorFactor')!=(1.,1.,1.,1.):
                raise ValueError('Dark Strike mesh material changed')
            position=list_body(mesh,'TimeEventPosition').split()
            if position[:3]!=['0.000000','"MOVING_TYPE_DIRECT"','0.000000'] or len(position)!=5 or float(position[4]):
                raise ValueError('Dark Strike mesh offset changed')
            offsets.append(float(position[3]))
        if tuple(offsets)!=MESH_OFFSETS[grade]:
            raise ValueError('Dark Strike mesh count or placement changed')
        impact=flight.parent/prop(text,'BombEffect')
        record(impact)
        blast=impact.read_text(encoding='utf-8-sig')
        if groups(visual,'Light') or groups(blast,'Light') or groups(blast,'Mesh'):
            raise ValueError('Unsupported Dark Strike effects')
        for phase,data,count,frames in (('fly',visual,FLIGHT_LAYERS[grade],300),
                                         ('impact',blast,IMPACT_LAYERS,130)):
            emitters=groups(data,'Particle')
            if len(emitters)!=count:
                raise ValueError('Dark Strike projectile emitter count changed')
            for layer,group in enumerate(emitters):
                payload,_=bake([read_projectile_emitter(group,phase,layer)],lambda _:IDENTITY,
                               frames=frames,fps=60,texture_count=len(FLIGHT_TEXTURES),enhanced=True)
                (FLIGHT/f'{phase}{grade}-{layer}.m2effect').write_bytes(payload)
    mesh=flight.parent/'ball.mde'
    payload=mesh.read_bytes()
    if payload[:11]!=b'EffectData\0' or struct.unpack_from('<II',payload,11)!=(1,25):
        raise ValueError('Dark Strike original mesh format changed')
    texture=payload[51:179].split(bytes(1),1)[0].decode().replace(chr(92),'/').split('/')[-1]
    if texture!='black_ball copy.tga':
        raise ValueError('Dark Strike original texture changed')
    for path in (mesh,mesh.parent/texture):
        record(path)
        shutil.copyfile(path,FLIGHT/path.name)
    for i,name in enumerate(FLIGHT_TEXTURES):
        path=mesh.parent/name
        record(path)
        shutil.copyfile(path,FLIGHT/f'particle{i}.dds')
    manifest=dict(format='m2darkflight-v2',sources=sources,files={f:sha(FLIGHT/f) for f in sorted(FLIGHT_FILES)})
    (FLIGHT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')


def package_dark_strike_flight(archive):
    manifest=FLIGHT/'manifest.json'
    data=json.loads(manifest.read_bytes())
    if data['format']!='m2darkflight-v2' or set(data['files'])!=FLIGHT_FILES:
        raise ValueError('Invalid Dark Strike flight catalog')
    prefix='assets/effects/dark-strike/flight/'
    for name,expected in data['files'].items():
        path=FLIGHT/name
        if path.is_symlink() or not 0<path.stat().st_size<=2*1024*1024 or sha(path)!=expected:
            raise ValueError(f'Changed Dark Strike flight asset: {name}')
        archive.write(path,prefix+name)
    archive.write(manifest,prefix+'manifest.json')
    return dict(files=len(FLIGHT_FILES),manifest_sha256=sha(manifest))


if __name__=='__main__':
    generate()
    generate_flight()
