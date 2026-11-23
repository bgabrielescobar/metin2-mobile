"""Convert the original Shaman Lightning Shot preparation, flight and impact."""
import json
import math
import re
import shutil

from class_skill_assets import MASTER_SUFFIXES, pc_asset
from flying_talisman_assets import BONE, RACES_USED, read_emitter
from pulse_effect_assets import IDENTITY, bake, block, expect, groups, vector
from weapon_assets import GAME, PROJECT, RACES, canonical, prop, sha

ROOT = PROJECT/'dependencias/efectos-tiro-relampago'
START = .036496
RELEASE = (1.076642, 1.076642, 1.076642, 1.069343)
LAYERS = (6, 6, 7, 7)
TEXTURES = ('empty_round.dds','empty_eye_round copy.dds','noe_w_ring.dds','ls1_1 copy.dds',
            'nwaejeonryeong copy.dds','jincheonroijeongi.dds','go_fragment_3.dds','noe_splitlife.dds','8 copy.dds')
FILES = ({f'texture{i}.dds' for i in range(len(TEXTURES))} |
         {f'grade{grade}-{layer}.m2effect' for grade,count in enumerate(LAYERS) for layer in range(count)})
PREFIX = 'assets/effects/lightning-shot/'
FORMAT = 'm2lightning-shot-prep-v1'
FLIGHT_ROOT = ROOT/'flight'
FLIGHT_FORMAT = 'm2lightning-shot-flight-v1'
IMPACT_TEXTURES = ('noejeon_light copy.dds','W_star.dds','shamandust.dds','chip.dds','ls1_1 copy.dds',
                   'gatein.dds',*(f'{i:04d}.dds' for i in range(1,7)))
IMPACT_VARIANTS = {'noejeon_blow.mse':0,'noejeon_3_blow.mse':1,'noejeon_4_blow.mse':2}
FLIGHT_FILES = ({f'fly{grade}-{layer}.m2effect' for grade,count in enumerate(LAYERS) for layer in range(count)} |
                {f'impact{variant}-{layer}.m2effect' for variant in IMPACT_VARIANTS.values() for layer in range(8)} |
                {f'impact-texture{i}.dds' for i in range(len(IMPACT_TEXTURES))})


def generate():
    ROOT.mkdir(parents=True,exist_ok=True)
    sources={}

    def record(path):
        sources[path.relative_to(GAME).as_posix()]=sha(path)

    for grade,suffix in enumerate(('',*MASTER_SUFFIXES)):
        effects=set()
        for race in RACES_USED:
            _,pack,job=RACES[race]
            directory=f'ymir work/{pack}/{job}/skill'
            motion=pc_asset(f'{directory}/noejeon{suffix}.msa')
            talisman=pc_asset(f'{directory}/bipabu{suffix}.msa')
            data=motion.read_text(encoding='utf-8-sig')
            shared=talisman.read_text(encoding='utf-8-sig')
            # The finger tracks already exported for Talismán volador come from this same GR2.
            reference=pc_asset(canonical(prop(data,'MotionFileName')))
            if reference!=pc_asset(canonical(prop(shared,'MotionFileName'))):
                raise ValueError('Lightning Shot does not share the Shaman shoot pose')
            for path in (motion,talisman,reference):
                record(path)
            expect(data,dict(MotionDuration=1.5,MotionEventDataCount=2))
            prep,release=(block(data,name) for name in ('Event00','Event01'))
            expect(prep,dict(MotionEventType=1,StartingTime=START,IndependentFlag=0,
                             AttachingEnable=1,FollowingEnable=1))
            expect(release,dict(MotionEventType=6,StartingTime=RELEASE[grade],AttachingEnable=1))
            for event,key in ((prep,'EffectPosition'),(release,'FlyPosition')):
                if prop(event,'AttachingBoneName')!=BONE or vector(event,key)!=(0.,0.,0.):
                    raise ValueError('Lightning Shot attachment changed')
            effects.add(pc_asset(canonical(prop(prep,'EffectFileName'))))
        effect,=effects
        record(effect)
        data=effect.read_text(encoding='utf-8-sig')
        particles=groups(data,'Particle')
        if len(particles)!=LAYERS[grade] or groups(data,'Mesh') or groups(data,'Light'):
            raise ValueError('Lightning Shot preparation layer count changed')
        for layer,group in enumerate(particles):
            emitter=read_emitter(group,START,5,textures=TEXTURES,cycles=2,loop_count=2,attach=1,projectile=True)
            payload,_=bake([emitter],lambda _:IDENTITY,frames=91,fps=60,texture_count=len(TEXTURES),enhanced=True)
            (ROOT/f'grade{grade}-{layer}.m2effect').write_bytes(payload)
    for i,name in enumerate(TEXTURES):
        texture=effect.parent/name
        record(texture)
        shutil.copyfile(texture,ROOT/f'texture{i}.dds')
    manifest=dict(format=FORMAT,sources=sources,files={name:sha(ROOT/name) for name in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')


def package_lightning_shot(archive):
    def package(root,prefix,format_name,files):
        manifest=root/'manifest.json'
        data=json.loads(manifest.read_bytes())
        if data['format']!=format_name or set(data['files'])!=files:
            raise ValueError(f'Invalid Lightning Shot catalog: {prefix}')
        for name,expected in data['files'].items():
            path=root/name
            if path.is_symlink() or not 0<path.stat().st_size<=2*1024*1024 or sha(path)!=expected:
                raise ValueError(f'Changed Lightning Shot asset: {name}')
            archive.write(path,prefix+name)
        archive.write(manifest,prefix+'manifest.json')
        return dict(files=len(files),manifest_sha256=sha(manifest))
    result=package(ROOT,PREFIX,FORMAT,FILES)
    result['flight']=package(FLIGHT_ROOT,PREFIX+'flight/',FLIGHT_FORMAT,FLIGHT_FILES)
    return result


def generate_flight():
    FLIGHT_ROOT.mkdir(parents=True,exist_ok=True)
    sources={}

    def record(path):
        sources[path.relative_to(GAME).as_posix()]=sha(path)

    def convert(effect,stem,textures,count,*,flight=False,loop=False):
        record(effect)
        data=effect.read_text(encoding='utf-8-sig')
        particles=groups(data,'Particle')
        if len(particles)!=count or groups(data,'Mesh') or groups(data,'Light'):
            raise ValueError(f'Lightning Shot projectile layer count changed: {effect.name}')
        for layer,group in enumerate(particles):
            emitter=read_emitter(group,0.,3 if not flight and layer==7 else 5,textures=textures,
                                 cycles=5 if loop else 1,loop_count=int(not flight and layer in (5,6)),
                                 attach=int(flight or layer<7),projectile=True,
                                 modulate2x=not flight and layer==0)
            end=emitter['start']+emitter['cycle']*emitter['cycles']
            life=max(v for _,v in emitter['emission']['LifeTime'])
            payload,_=bake([emitter],lambda _:IDENTITY,frames=math.ceil((end+life)*60)+2,fps=60,
                           texture_count=len(textures),enhanced=True)
            (FLIGHT_ROOT/f'{stem}-{layer}.m2effect').write_bytes(payload)

    impacts={}
    for grade,suffix in enumerate(('',*MASTER_SUFFIXES)):
        variants=set()
        for race in RACES_USED:
            _,pack,job=RACES[race]
            motion=pc_asset(f'ymir work/{pack}/{job}/skill/noejeon{suffix}.msa')
            record(motion)
            event=block(motion.read_text(encoding='utf-8-sig'),'Event01')
            name=re.search(r'^\s*flyfilename\s+"([^"]+)"',event,re.I|re.M).group(1)
            variants.add(pc_asset(canonical(name)))
        msf,=variants
        record(msf)
        data=msf.read_text(encoding='utf-8-sig')
        expect(data,dict(InitialVelocity=2000,RollAngle=0,ConeAngle=0,Gravity=0,HomingFlag=1,HomingStartTime=0,
                         HomingMaxAngle=180,Range=5000,BombRange=10,PierceCount=0,HitOnBackground=0,HitOnAnotherMonster=0))
        if vector(data,'Acceleration')!=(0.,-100.,0.) or vector(data,'AngularVelocity')!=(0.,1.,0.):
            raise ValueError('Lightning Shot motion parameters changed')
        attach=block(data,'AttachData')
        expect(attach,dict(Type=1,FlyType=2,Distance=5,Roll=270,TailFlag=1,TailLength=.2,TailSize=3,TailShapeRect=0))
        if not re.search(r'^\s*TailColor\s+524032d\s*$',attach,re.M):
            raise ValueError('Lightning Shot transparent tail color changed')
        impact=prop(data,'BombEffect')
        variant=IMPACT_VARIANTS[impact]
        if variant!=max(0,grade-1):
            raise ValueError('Lightning Shot impact variant changed')
        impacts[variant]=msf.parent/impact
        convert(msf.parent/prop(attach,'AttachFile'),f'fly{grade}',TEXTURES,LAYERS[grade],flight=True,loop=grade==0)
    for variant,effect in impacts.items():
        convert(effect,f'impact{variant}',IMPACT_TEXTURES,8)
    for i,name in enumerate(IMPACT_TEXTURES):
        texture=msf.parent/name
        record(texture)
        shutil.copyfile(texture,FLIGHT_ROOT/f'impact-texture{i}.dds')
    manifest=dict(format=FLIGHT_FORMAT,sources=sources,files={name:sha(FLIGHT_ROOT/name) for name in sorted(FLIGHT_FILES)})
    (FLIGHT_ROOT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')


if __name__=='__main__':
    generate()
    generate_flight()
