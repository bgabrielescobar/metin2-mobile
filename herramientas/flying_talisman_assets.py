"""Convert the local PC Flying Talisman preparation events for Android."""
import json
import math
import re
import shutil

from class_skill_assets import MASTER_SUFFIXES, pc_asset
from pulse_effect_assets import (EMITTER_CURVES, IDENTITY, PARTICLE_CURVES, bake, block,
                                 curve, expect, groups, list_body, scalar, vector)
from strike_effect_assets import export_effect_bone
from weapon_assets import GAME, PROJECT, RACES, canonical, prop, sha

ROOT = PROJECT/'dependencias/efectos-talisman-volador'
MOTIONS = PROJECT/'dependencias/ninja-shaman-skills'
RACES_USED = (3, 7)
BONE = 'Bip01 R Finger2'
TIMES = (.813869, .788321, .795621, .661539)
RELEASE = (1.098540, 1.098540, 1.098540, 1.094891)
LAYERS = (4, 4, 6, 7)
SOURCE_BLEND = ((5,5,5,5),(2,5,5,3),(5,5,5,5,1,2),(5,5,5,5,5,5,3))
TEXTURES = ('bipa copy.dds', 'smoke.dds', 'w_ring.dds', 'twirl.dds')
FILES = ({f'texture{i}.dds' for i in range(len(TEXTURES))} |
         {f'race{race}.m2attach' for race in RACES_USED} |
         {f'grade{grade}-{layer}.m2effect' for grade,n in enumerate(LAYERS) for layer in range(n)})
FLIGHT = ROOT/'flight'
PHASE_LAYERS = {'fly':(4,4,6,6),'impact':(5,5,5,7)}
PHASE_TEXTURES = {
    'fly':('budong_frazilbattom.dds','biparound.dds','8 copy.dds','ochaeunseofrred.dds','ochaeunseowheel.dds'),
    'impact':('chip.dds','twirl_white.dds','shamandust.dds','half_ring_rainbow_line.dds','line_ring_copy.dds'),
}
FLIGHT_FILES = {f'{phase}-texture{i}.dds' for phase,names in PHASE_TEXTURES.items() for i in range(len(names))}
FLIGHT_FILES |= {f'{phase}{grade}-{layer}.m2effect' for phase,grades in PHASE_LAYERS.items()
                 for grade,count in enumerate(grades) for layer in range(count)}


def emitter_position(group):
    rows=[line.split() for line in list_body(group,'TimeEventPosition').splitlines() if line.strip()]
    if not rows or float(rows[0][0])<0:
        raise ValueError('Missing particle position or negative start')
    keys=[]
    for row in rows:
        if len(row)<2:
            raise ValueError('Incomplete particle position key')
        size={'"MOVING_TYPE_DIRECT"':5,'"MOVING_TYPE_BEZIER_CURVE"':8}.get(row[1])
        if len(row)!=size:
            raise ValueError('Unsupported particle position key')
        time=float(row[0])
        if keys and time<=keys[-1][0]:
            raise ValueError('Particle position keys out of order')
        keys.append((time,tuple(map(float,row[2:5])),tuple(map(float,row[5:]))))

    def sample(time):
        if time<=keys[0][0]:
            return keys[0][1]
        for (start,origin,control),(end,target,_) in zip(keys,keys[1:]):
            if time<=end:
                t=(time-start)/(end-start)
                if not control:
                    return tuple(a+(b-a)*t for a,b in zip(origin,target))
                inv=1-t
                return tuple(a*inv*inv+(a+c)*2*inv*t+b*t*t for a,c,b in zip(origin,control,target))
        return keys[-1][1]

    return sample


def read_emitter(group, event, source_blend, *, textures=TEXTURES, cycles=1, loop_count=0,
                 loop_enabled=None, attach=0, projectile=False, modulate2x=False,
                 dest_blend=2, allow_gravity=False, modulate4x=False):
    e,p=(block(group,name+'Property') for name in ('Emitter','Particle'))
    if loop_enabled is None:
        loop_enabled=cycles>1 or loop_count==1
    expect(e,dict(CycleLoopEnable=int(loop_enabled),LoopCount=loop_count))
    expect(p,dict(SrcBlendType=source_blend,DestBlendType=dest_blend,ColorOperationType=6 if modulate4x else 5 if modulate2x else 4,AttachEnable=attach))
    billboard,stretch,animation=(int(scalar(p,k)) for k in ('BillboardType','StretchEnable','TexAniType'))
    rotation_limits=tuple(scalar(p,'RotationRandomStarting'+k) for k in ('Begin','End'))
    gravity=curve(p,'TimeEventGravity',min_time=-.02 if projectile and allow_gravity else 0.,
                  max_time=1.01 if projectile and allow_gravity else 1.)
    if not allow_gravity and any(v for _,v in gravity):
        raise ValueError('Unsupported Flying Talisman preparation gravity')
    shape,direction=(int(scalar(e,key)) for key in ('EmitterShape','EmitterAdvancedType'))
    rotation=int(scalar(p,'RotationType'))
    if (shape not in (0,1,2,3) or direction not in (0,1,2) or
        rotation not in (0,1,2,3,4) or animation not in (0,1,3,4) or billboard not in (0,1,2,3,4,5) or
        (not projectile and (billboard!=1 or stretch or animation or rotation==2 or any(rotation_limits)))):
        raise ValueError('Unsupported Flying Talisman emitter')
    indices=tuple(textures.index(name) for name in re.findall(r'"([^"]+)"',list_body(p,'TextureFiles')))
    if animation==0:
        indices=indices[:1]
    # With two frames, both directions alternate identically from a random first frame.
    alternating = animation==4 and len(indices)==2
    if len(indices)!=1 and animation not in (1,3,4):
        raise ValueError('Unsupported particle texture animation')
    return dict(event=event,start=scalar(group,'StartTime'),cycle=scalar(e,'CycleLength'),cycles=cycles,
                maximum=int(scalar(e,'MaxEmissionCount')),shape=shape,bone=False,inner=direction==2,outward=direction==1,
                edge=bool(scalar(e,'EmitterEmitFromEdgeFlag')),radius=scalar(e,'EmittingRadius') if shape in (1,3) else 0.,
                box=vector(e,'EmittingSize') if shape==2 else (),
                jitter=vector(e,'EmittingDirection'),position=emitter_position(group),
                facing=(7 if stretch else 6) if billboard==5 else (5 if stretch else 4) if billboard==4 else (2 if stretch else {2:3,3:0}.get(billboard,1)),
                modulate2x=modulate2x,
                texture=indices[0],texture_options=indices if len(indices)>1 else (),
                sequential_textures=animation in (1,4),random_direction=animation==4 and len(indices)>2,random_texture_start=alternating or bool(scalar(p,'TexAniRandomStartFrameEnable')),
                texture_delay=scalar(p,'TexAniDelay') if len(indices)>1 else 0.,
                angular=curve(e,'TimeEventEmittingAngularVelocity'),
                gravity=gravity if any(v for _,v in gravity) else (),
                drag=curve(p,'TimeEventAirResistance',min_time=-.02 if projectile else 0.),spin=scalar(p,'RotationSpeed')*(-1 if rotation==3 else 1) if rotation in (2,3,4) else 0.,
                fixed_spin=rotation in (2,3),initial_rotation=rotation_limits if any(rotation_limits) else (),
                rotation_curve=curve(p,'TimeEventRotation') if rotation==1 else (),
                emission={key:curve(e,'TimeEvent'+key) for key in EMITTER_CURVES},
                appearance=[curve(p,'TimeEvent'+key,min_time=-.02 if projectile else 0.,max_time=1.01 if projectile else 1.) for key in PARTICLE_CURVES])


def generate():
    ROOT.mkdir(parents=True,exist_ok=True)
    work=PROJECT/'build/flying-talisman'
    work.mkdir(exist_ok=True)
    sources={}

    def record(path):
        sources[path.relative_to(GAME).as_posix()]=sha(path)

    for race in RACES_USED:
        track,_=export_effect_bone(race,'bipabu',MOTIONS,work,record,BONE)
        shutil.copyfile(track,ROOT/f'race{race}.m2attach')
    for grade,suffix in enumerate(('',*MASTER_SUFFIXES)):
        effects=set()
        for race in RACES_USED:
            _,pack,job=RACES[race]
            motion=pc_asset(f'ymir work/{pack}/{job}/skill/bipabu{suffix}.msa')
            record(motion)
            data=motion.read_text(encoding='utf-8-sig')
            expect(data,dict(MotionDuration=1.5))
            prep,release=(block(data,name) for name in ('Event00','Event01'))
            expect(prep,dict(MotionEventType=1,StartingTime=TIMES[grade],AttachingEnable=1,FollowingEnable=1))
            expect(release,dict(MotionEventType=6,StartingTime=RELEASE[grade],AttachingEnable=1))
            for event,key in ((prep,'EffectPosition'),(release,'FlyPosition')):
                if prop(event,'AttachingBoneName')!=BONE or vector(event,key)!=(0.,0.,0.):
                    raise ValueError('Flying Talisman attachment changed')
            effects.add(pc_asset(canonical(prop(prep,'EffectFileName'))))
        effect,=effects
        record(effect)
        data=effect.read_text(encoding='utf-8-sig')
        particles=groups(data,'Particle')
        if len(particles)!=LAYERS[grade] or groups(data,'Mesh') or groups(data,'Light'):
            raise ValueError('Flying Talisman preparation layer count changed')
        for layer,group in enumerate(particles):
            payload,_=bake([read_emitter(group,TIMES[grade],SOURCE_BLEND[grade][layer])],lambda _:IDENTITY,
                           frames=105,fps=60,texture_count=len(TEXTURES),enhanced=True)
            (ROOT/f'grade{grade}-{layer}.m2effect').write_bytes(payload)
    for i,name in enumerate(TEXTURES):
        texture=effect.parent/name
        record(texture)
        shutil.copyfile(texture,ROOT/f'texture{i}.dds')
    manifest=dict(format='m2flying-talisman-prep-v1',sources=sources,files={f:sha(ROOT/f) for f in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')


def package_flying_talisman(archive):
    manifest=ROOT/'manifest.json'
    data=json.loads(manifest.read_bytes())
    if data['format']!='m2flying-talisman-prep-v1' or set(data['files'])!=FILES:
        raise ValueError('Invalid Flying Talisman preparation catalog')
    prefix='assets/effects/flying-talisman/'
    for name,expected in data['files'].items():
        path=ROOT/name
        if path.is_symlink() or not 0<path.stat().st_size<=2*1024*1024 or sha(path)!=expected:
            raise ValueError(f'Changed Flying Talisman asset: {name}')
        archive.write(path,prefix+name)
    archive.write(manifest,prefix+'manifest.json')
    flight_manifest=FLIGHT/'manifest.json'
    flight=json.loads(flight_manifest.read_bytes())
    if flight['format']!='m2flying-talisman-flight-v1' or set(flight['files'])!=FLIGHT_FILES:
        raise ValueError('Invalid Flying Talisman projectile catalog')
    for name,expected in flight['files'].items():
        path=FLIGHT/name
        if path.is_symlink() or not 0<path.stat().st_size<=2*1024*1024 or sha(path)!=expected:
            raise ValueError(f'Changed Flying Talisman projectile asset: {name}')
        archive.write(path,prefix+'flight/'+name)
    archive.write(flight_manifest,prefix+'flight/manifest.json')
    return dict(files=len(FILES),manifest_sha256=sha(manifest),
                flight=dict(files=len(FLIGHT_FILES),manifest_sha256=sha(flight_manifest)))


def generate_flight():
    FLIGHT.mkdir(parents=True,exist_ok=True)
    sources={}

    def record(path):
        sources[path.relative_to(GAME).as_posix()]=sha(path)

    for grade,suffix in enumerate(('',*MASTER_SUFFIXES)):
        variants=set()
        for race in RACES_USED:
            _,pack,job=RACES[race]
            motion=pc_asset(f'ymir work/{pack}/{job}/skill/bipabu{suffix}.msa')
            record(motion)
            event=block(motion.read_text(encoding='utf-8-sig'),'Event01')
            name=re.search(r'^\s*flyfilename\s+"([^"]+)"',event,re.M|re.I).group(1)
            variants.add(pc_asset(canonical(name)))
        msf,=variants
        record(msf)
        data=msf.read_text(encoding='utf-8-sig')
        expect(data,dict(InitialVelocity=2000,RollAngle=0,ConeAngle=0,Gravity=0,HomingFlag=1,HomingStartTime=0,
                         HomingMaxAngle=180,Range=5000,BombRange=10,PierceCount=0,HitOnBackground=0,HitOnAnotherMonster=0))
        if vector(data,'Acceleration')!=(0.,-100.,0.) or vector(data,'AngularVelocity')!=(0.,1.,0.):
            raise ValueError('Flying Talisman motion parameters changed')
        attach=block(data,'AttachData')
        expect(attach,dict(Type=1,FlyType=2,Distance=5,Roll=270,TailFlag=1,TailLength=.2,TailSize=3,TailShapeRect=0))
        tail=re.search(r'^\s*TailColor\s+(\d+)d\s*$',attach,re.M)
        if not tail or int(tail.group(1))!=(28159 if grade==3 else 524032):
            raise ValueError('Flying Talisman trail color changed')
        for phase,name in (('fly',prop(attach,'AttachFile')),('impact',prop(data,'BombEffect'))):
            effect=msf.parent/name
            record(effect)
            mse=effect.read_text(encoding='utf-8-sig')
            groups_found=groups(mse,'Particle')
            if len(groups_found)!=PHASE_LAYERS[phase][grade] or groups(mse,'Mesh') or groups(mse,'Light'):
                raise ValueError('Flying Talisman projectile layer count changed')
            for layer,group in enumerate(groups_found):
                flying=phase=='fly'
                source_blend={(0,1):2,(2,2):3}.get((grade,layer),5) if flying else 5
                emitter=read_emitter(group,0.,source_blend,textures=PHASE_TEXTURES[phase],projectile=True,
                                     attach=int(flying and layer!=2),cycles=(6 if layer==0 else 3)
                                     if flying and grade!=3 else 1)
                # Flight ends at the MSF range limit even if the emitter would stay active.
                if flying:
                    emitter['stop']=2.5
                emission_end=min(emitter['start']+emitter['cycle']*emitter['cycles'],emitter.get('stop',math.inf))
                lifetime=max(v for _,v in emitter['emission']['LifeTime'])
                frames=math.ceil((emission_end+lifetime)*60)+2
                payload,_=bake([emitter],lambda _:IDENTITY,frames=frames,
                               fps=60,texture_count=len(PHASE_TEXTURES[phase]),enhanced=True)
                (FLIGHT/f'{phase}{grade}-{layer}.m2effect').write_bytes(payload)
    for phase,names in PHASE_TEXTURES.items():
        for i,name in enumerate(names):
            texture=msf.parent/name
            record(texture)
            shutil.copyfile(texture,FLIGHT/f'{phase}-texture{i}.dds')
    manifest=dict(format='m2flying-talisman-flight-v1',sources=sources,
                  files={name:sha(FLIGHT/name) for name in sorted(FLIGHT_FILES)})
    (FLIGHT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')


if __name__=='__main__':
    generate()
    generate_flight()
