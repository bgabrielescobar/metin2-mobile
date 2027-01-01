"""Bake the original Flame Spirit summon, orbit, flight and impact layers."""
import json
import math
import shutil

from class_skill_assets import MASTER_SUFFIXES, pc_asset
from flying_talisman_assets import read_emitter
from pulse_effect_assets import IDENTITY, bake, block, bone_sampler, expect, groups, scalar, vector
from strike_effect_assets import export_effect_bone
from weapon_assets import GAME, PROJECT, RACES, canonical, prop, sha

ROOT = PROJECT/'dependencias/efectos-espiritu-de-la-llama'
PREFIX = 'assets/effects/flame-spirit/'
FORMAT = 'm2flame-spirit-v3'
TEXTURES = ('muyeong_red.dds','mine_edge copy.dds','fireburn copy.dds')
STARTS = (1.600,1.608,1.592,1.600)
IMPACT_TEXTURES = ('gwi_geom_first_spark copy.dds','lens_orange.dds','fragment copy.dds',
                   'o_st.dds','mine_edge copy.dds','dust copy.dds','fire copy.dds',
                   'firecopy.dds','gatein.dds')
FLY_LAYERS = 4
IMPACT_LAYERS = 9
SUMMON_EVENT = .358974
SUMMON_BONE = 'Bip01 L Finger1Nub'
SUMMON_LAYERS = (8,8,9,9)
SUMMON_EFFECTS = ('muyeong_make','muyeong_2_making','muyeong_3_making','muyeong_4_making')
SUMMON_TEXTURES = TEXTURES+('black_mine_edge.dds','ls1_1 copy.dds','go_fragment_3.dds','noe_splitlife.dds')
DETACHED_LAYERS = (2,3,4)
SURA_RACES = (2,6)
FILES = {f'texture{i}.dds' for i in range(len(TEXTURES))} | {f'layer{i}.m2effect' for i in range(len(STARTS))}

FILES |= ({f'fly{i}.m2effect' for i in range(FLY_LAYERS)} |
          {f'impact{i}.m2effect' for i in range(IMPACT_LAYERS)} |
          {f'impact-texture{i}.dds' for i in range(len(IMPACT_TEXTURES))})


def summon_layer_name(grade, layer, race=None):
    return f'summon{grade}-{layer}'+(f'-race{race}' if race is not None else '')+'.m2effect'


FILES |= ({f'summon-texture{i}.dds' for i in range(len(TEXTURES),len(SUMMON_TEXTURES))} |
          {f'summon-race{race}.m2attach' for race in SURA_RACES} |
          {summon_layer_name(grade,layer,race) for grade,count in enumerate(SUMMON_LAYERS)
           for layer in range(count) for race in (SURA_RACES if layer in DETACHED_LAYERS else (None,))})


def generate_summon(effect_dir):
    sources=[]
    samplers={}
    work=PROJECT/'build/flame-spirit-summon'
    work.mkdir(parents=True,exist_ok=True)
    for race in SURA_RACES:
        track,_=export_effect_bone(race,'muyeong',PROJECT/'dependencias/sura-skills',work,sources.append,
                                   bone=SUMMON_BONE)
        shutil.copyfile(track,ROOT/f'summon-race{race}.m2attach')
        samplers[race]=bone_sampler(track)

    for grade,suffix in enumerate(('',*MASTER_SUFFIXES)):
        effect=effect_dir/f'{SUMMON_EFFECTS[grade]}.mse'
        for race in SURA_RACES:
            _,pack,job=RACES[race]
            path=f'ymir work/{pack}/{job}/skill/'
            expected_motion=canonical(prop(pc_asset(path+'muyeong.msa').read_text(encoding='utf-8-sig'),
                                           'MotionFileName'))
            motion=pc_asset(path+f'muyeong{suffix}.msa')
            sources.append(motion)
            data=motion.read_text(encoding='utf-8-sig')
            expect(data,dict(MotionDuration=2.,MotionEventDataCount=1))
            event=block(data,'Event00')
            expect(event,dict(MotionEventType=1,StartingTime=SUMMON_EVENT,IndependentFlag=0,
                              AttachingEnable=1,FollowingEnable=1))
            if (prop(event,'AttachingBoneName')!=SUMMON_BONE or any(vector(event,'EffectPosition')) or
                canonical(prop(data,'MotionFileName'))!=expected_motion or
                pc_asset(canonical(prop(event,'EffectFileName')))!=effect):
                raise ValueError(f'Flame Spirit summon event changed for race {race}, grade {grade}')
        sources.append(effect)
        data=effect.read_text(encoding='utf-8-sig')
        layers=groups(data,'Particle')
        meshes=groups(data,'Mesh')
        if (len(layers)!=SUMMON_LAYERS[grade] or groups(data,'Light') or len(meshes)!=1 or
            prop(meshes[0],'MeshFileName')!='muyeong_dds.mde'):
            raise ValueError('Flame Spirit summon layer count or mesh changed')
        for layer,group in enumerate(layers):
            expect(group,dict(StartTime=.4 if layer<4 else 0.))
            emitter=block(group,'EmitterProperty')
            looping=bool(scalar(emitter,'CycleLoopEnable'))
            loops=int(scalar(emitter,'LoopCount'))
            detached=layer in DETACHED_LAYERS
            config=read_emitter(group,SUMMON_EVENT,5,textures=SUMMON_TEXTURES,cycles=loops if looping else 1,
                                loop_count=loops,loop_enabled=looping,attach=int(not detached),
                                projectile=True,dest_blend=6 if layer==4 else 2)
            maximum_life=max(v for _,v in config['emission']['LifeTime'])
            frames=math.ceil((config['event']+config['start']+config['cycles']*config['cycle']+maximum_life)*60)+2
            config['bone']=detached
            for race in SURA_RACES if detached else (None,):
                sample=samplers[race] if detached else lambda _:IDENTITY
                payload,_=bake([config],sample,frames=frames,fps=60,
                               texture_count=len(SUMMON_TEXTURES),enhanced=True)
                (ROOT/summon_layer_name(grade,layer,race)).write_bytes(payload)
    for i in range(len(TEXTURES),len(SUMMON_TEXTURES)):
        original=effect_dir/SUMMON_TEXTURES[i]
        sources.append(original)
        shutil.copyfile(original,ROOT/f'summon-texture{i}.dds')
    return sources


def generate_projectile(registration, effect_dir):
    script=effect_dir/'muyeong_fly.msf'
    virtual='ymir work/pc/sura/effect/muyeong_fly.msf'
    if f'effect.FLY_SKILL_MUYEONG, effect.INDEX_FLY_TYPE_AUTO_FIRE, "d:/{virtual}"' not in registration:
        raise ValueError('Flame Spirit projectile registration changed')
    data=script.read_text(encoding='utf-8-sig')
    expect(data,dict(SpreadingFlag=0,InitialVelocity=1000,ConeAngle=0,RollAngle=0,Gravity=0,
                     HitOnBackground=0,HitOnAnotherMonster=0,PierceCount=0,BombRange=10,
                     HomingFlag=1,HomingStartTime=0,HomingMaxAngle=180,Range=1000))
    attach=block(data,'AttachData')
    expect(attach,dict(Type=1,FlyType=3,TailFlag=0,Roll=30,Distance=0,Period=.4,Amplitude=30))
    if (prop(attach,'AttachFile')!='muyeongfly.mse' or prop(data,'BombEffect')!='muyeong_blow.mse' or
        any(vector(data,'AngularVelocity')) or any(vector(data,'Acceleration'))):
        raise ValueError('Flame Spirit projectile attachments changed')
    sources=[script]
    for phase,name,textures,layer_count in (
        ('fly','muyeongfly.mse',TEXTURES,FLY_LAYERS),
        ('impact','muyeong_blow.mse',IMPACT_TEXTURES,IMPACT_LAYERS),
    ):
        asset=effect_dir/name
        sources.append(asset)
        mse=asset.read_text(encoding='utf-8-sig')
        layers=groups(mse,'Particle')
        meshes=groups(mse,'Mesh')
        if (len(layers)!=layer_count or groups(mse,'Light') or len(meshes)!=int(phase=='fly') or
            (meshes and prop(meshes[0],'MeshFileName')!='muyeong_dds.mde')):
            raise ValueError(f'Flame Spirit {phase} layers changed')
        for i,layer in enumerate(layers):
            expect(layer,dict(StartTime=0))
            flight=phase=='fly'
            config=read_emitter(layer,0.,3 if not flight and i==3 else 5,textures=textures,
                                loop_count=(2 if i==1 else 0) if flight else int(i>=7),
                                loop_enabled=not flight and i>=7,attach=int(flight or i in (2,7,8)),
                                projectile=True,dest_blend=6 if not flight and i==5 else 2,
                                allow_gravity=not flight and i==5)
            maximum_life=max(v for _,v in config['emission']['LifeTime'])
            if flight:
                config['stop']=1.
            frames=math.ceil(((1. if flight else config['cycle'])+maximum_life)*60)+2
            payload,_=bake([config],lambda _:IDENTITY,frames=frames,fps=60,
                           texture_count=len(textures),enhanced=True)
            (ROOT/f'{phase}{i}.m2effect').write_bytes(payload)
    for i,name in enumerate(IMPACT_TEXTURES):
        original=effect_dir/name
        sources.append(original)
        shutil.copyfile(original,ROOT/f'impact-texture{i}.dds')
    return sources


def generate():
    ROOT.mkdir(parents=True,exist_ok=True)
    registration=GAME/'client/assets/root/playersettingmodule.py'
    virtual='ymir work/pc/sura/effect/muyeong_loop.mse'
    registration_text=registration.read_text(encoding='utf-8-sig')
    if 'chrmgr.EFFECT_AFFECT+26, "", "d:/'+virtual+'"' not in registration_text:
        raise ValueError('Flame Spirit affect registration changed')
    effect=pc_asset(virtual)
    data=effect.read_text(encoding='utf-8-sig')
    emitters=groups(data,'Particle')
    if len(emitters)!=len(STARTS) or groups(data,'Mesh') or groups(data,'Light'):
        raise ValueError('Flame Spirit orbit layer count changed')
    sources=[registration,effect]
    for layer,group in enumerate(emitters):
        expect(group,dict(StartTime=STARTS[layer]))
        config=read_emitter(group,0.,5,textures=TEXTURES,cycles=2,attach=int(layer<2),projectile=True)
        if config['cycle']!=2.:
            raise ValueError('Flame Spirit orbit period changed')
        lifetime=max(v for _,v in config['emission']['LifeTime'])
        frames=math.ceil((STARTS[layer]+4+lifetime)*60)+2
        payload,_=bake([config],lambda _:IDENTITY,frames=frames,fps=60,
                       texture_count=len(TEXTURES),enhanced=True)
        (ROOT/f'layer{layer}.m2effect').write_bytes(payload)
    for i,name in enumerate(TEXTURES):
        original=effect.parent/name
        sources.append(original)
        shutil.copyfile(original,ROOT/f'texture{i}.dds')
    sources.extend(generate_projectile(registration_text,effect.parent))
    sources.extend(generate_summon(effect.parent))
    manifest=dict(format=FORMAT,missing_original_mesh="muyeong_dds.mde",sources={p.relative_to(GAME).as_posix():sha(p) for p in sources},
                  files={name:sha(ROOT/name) for name in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')


def package_flame_spirit(archive):
    manifest=ROOT/'manifest.json'
    data=json.loads(manifest.read_bytes())
    if data['format']!=FORMAT or set(data['files'])!=FILES:
        raise ValueError('Invalid Flame Spirit orbit catalog')
    for name,digest in data['files'].items():
        path=ROOT/name
        if path.is_symlink() or not 0<path.stat().st_size<=2*1024*1024 or sha(path)!=digest:
            raise ValueError(f'Changed Flame Spirit orbit asset: {name}')
        archive.write(path,PREFIX+name)
    archive.write(manifest,PREFIX+'manifest.json')
    return dict(files=len(FILES),manifest_sha256=sha(manifest))


if __name__=='__main__':
    generate()
