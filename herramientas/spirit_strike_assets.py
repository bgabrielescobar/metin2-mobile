"""Convert the PC preparation, projectiles and impacts of Sura Spirit Strike."""
import json
import math
import shutil

from class_skill_assets import MASTER_SUFFIXES, pc_asset
from flying_talisman_assets import read_emitter
from pulse_effect_assets import IDENTITY, bake, block, curve, expect, groups, scalar, vector
from weapon_assets import GAME, PROJECT, canonical, prop, sha

ROOT = PROJECT/'dependencias/efectos-golpe-espiritual'
PREFIX = 'assets/effects/spirit-strike/'
FORMAT = 'm2spirit-strike-v1'
PREP_EVENT = .034615
RELEASE_EVENT = .738462
MAX_FLIGHT = 3.34
PREP_LAYERS = (3,3,4,4)
FLY_LAYERS = (3,5,4,4)
IMPACT_LAYERS = (4,5)
TEXTURES = ('black_mine_edge.dds','monster_hand copy.dds','muyeong_red.dds',
            'pa_beop_sul copy.dds','y_ball_ring copy.dds','mine_edge copy.dds')
FILES = {f'texture{i}.dds' for i in range(len(TEXTURES))} | {
    f'{phase}{grade}-{layer}.m2effect' for phase,counts in
    (('prep',PREP_LAYERS),('fly',FLY_LAYERS),('impact',IMPACT_LAYERS))
    for grade,count in enumerate(counts) for layer in range(count)}


def validate_flight(msf, grade):
    data=msf.read_text(encoding='utf-8-sig')
    expect(data,dict(SpreadingFlag=0,InitialVelocity=3000,ConeAngle=0,RollAngle=0,Gravity=0,
                     HitOnBackground=0,HitOnAnotherMonster=0,PierceCount=0,BombRange=10,
                     HomingFlag=1,HomingStartTime=0,HomingMaxAngle=180,Range=10000))
    if any(vector(data,'AngularVelocity')) or vector(data,'Acceleration')!=(0.,-100.,0.):
        raise ValueError('Spirit Strike acceleration changed')
    attach=block(data,'AttachData')
    expect(attach,dict(Type=1,FlyType=1,TailFlag=0,Roll=0,Distance=0))
    expected_fly=('tusok_throw.mse','tusok_2_throw.mse','tusok_3_throw.mse','tusok_4_making.mse')[grade]
    expected_impact='tusok_blow_4.mse' if grade==3 else 'tusok_blow.mse'
    if prop(attach,'AttachFile')!=expected_fly or prop(data,'BombEffect')!=expected_impact:
        raise ValueError('Spirit Strike flight or impact effect changed')
    return msf.parent/expected_fly,msf.parent/expected_impact


def export_layers(phase, grade, path, count):
    data=path.read_text(encoding='utf-8-sig')
    layers=groups(data,'Particle')
    if len(layers)!=count or groups(data,'Mesh') or groups(data,'Light'):
        raise ValueError('Spirit Strike effects have unexpected layers')
    for i,layer in enumerate(layers):
        e,p=(block(layer,k+'Property') for k in ('Emitter','Particle'))
        cycle=scalar(e,'CycleLength')
        looping=bool(scalar(e,'CycleLoopEnable'))
        loops=int(scalar(e,'LoopCount'))
        color=int(scalar(p,'ColorOperationType'))
        if color not in (4,5,6) or (color==6)!=(phase in ('prep','fly') and grade==0 and i==1):
            raise ValueError('Spirit Strike color operation changed')
        endless=phase=='fly' and looping and loops==0
        cycles=math.ceil(MAX_FLIGHT/cycle) if endless else loops if looping else 1
        config=read_emitter(layer,PREP_EVENT if phase=='prep' else 0.,5,textures=TEXTURES,
                            cycles=cycles,loop_count=loops,loop_enabled=looping,attach=int(phase!='impact'),
                            projectile=True,dest_blend=6 if i==0 else 2,modulate2x=color==5,modulate4x=color==6)
        config.update(spin=0.,rotation_curve=())
        end=config['event']+config['start']+cycle*cycles
        if endless:
            config['stop']=MAX_FLIGHT
            end=MAX_FLIGHT
        life=max(v for _,v in curve(e,'TimeEventLifeTime'))
        payload,_=bake([config],lambda _:IDENTITY,frames=math.ceil((end+life)*60)+2,
                       fps=60,texture_count=len(TEXTURES),enhanced=True)
        (ROOT/f'{phase}{grade}-{i}.m2effect').write_bytes(payload)


def generate():
    ROOT.mkdir(parents=True,exist_ok=True)
    sources=set()
    for grade,suffix in enumerate(('',*MASTER_SUFFIXES)):
        prep_files=set()
        flight_files=set()
        for pack in ('pc','pc2'):
            root=f'ymir work/{pack}/sura/skill/'
            motion=pc_asset(root+f'tusok{suffix}.msa')
            sources.add(motion)
            data=motion.read_text(encoding='utf-8-sig')
            expect(data,dict(MotionDuration=1.466667,MotionEventDataCount=2))
            prep=block(data,'Event00')
            launch=block(data,'Event01')
            expect(prep,dict(MotionEventType=1,StartingTime=PREP_EVENT,IndependentFlag=0,
                             AttachingEnable=1,FollowingEnable=1))
            expect(launch,dict(MotionEventType=6,StartingTime=RELEASE_EVENT,AttachingEnable=1))
            if (canonical(prop(data,'MotionFileName'))!=root+'maryeong.gr2' or
                prop(prep,'AttachingBoneName')!='Bip01 L Finger22' or vector(prep,'EffectPosition')!=(0.,-10.,10.) or
                prop(launch,'AttachingBoneName')!='Bip01 L Hand' or any(vector(launch,'FlyPosition'))):
                raise ValueError('Spirit Strike motion or attachment changed')
            prep_files.add(pc_asset(canonical(prop(prep,'EffectFileName'))))
            flight_files.add(pc_asset(canonical(prop(launch,'FlyFileName',prop(launch,'flyfilename','')))))
        prep_file,=prep_files
        flight_file,=flight_files
        fly,impact=validate_flight(flight_file,grade)
        sources.update((prep_file,flight_file,fly,impact))
        export_layers('prep',grade,prep_file,PREP_LAYERS[grade])
        export_layers('fly',grade,fly,FLY_LAYERS[grade])
        if grade in (0,3):
            variant=int(grade==3)
            export_layers('impact',variant,impact,IMPACT_LAYERS[variant])
    for i,name in enumerate(TEXTURES):
        source=prep_file.parent/name
        sources.add(source)
        shutil.copyfile(source,ROOT/f'texture{i}.dds')
    manifest=dict(format=FORMAT,sources={p.relative_to(GAME).as_posix():sha(p) for p in sorted(sources)},
                  files={name:sha(ROOT/name) for name in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')


def package_spirit_strike(archive):
    manifest=ROOT/'manifest.json'
    data=json.loads(manifest.read_bytes())
    if data['format']!=FORMAT or set(data['files'])!=FILES:
        raise ValueError('Invalid Spirit Strike effect catalog')
    for name,digest in data['files'].items():
        path=ROOT/name
        if path.is_symlink() or not 0<path.stat().st_size<=2*1024*1024 or sha(path)!=digest:
            raise ValueError(f'Changed Spirit Strike asset: {name}')
        archive.write(path,PREFIX+name)
    archive.write(manifest,PREFIX+'manifest.json')
    return dict(files=len(FILES),manifest_sha256=sha(manifest))


if __name__=='__main__':
    generate()
