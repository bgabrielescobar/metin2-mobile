"""Export the original Sura Flame Strike particle effects."""
import json
import math
import shutil

from class_skill_assets import MASTER_SUFFIXES, pc_asset
from flying_talisman_assets import read_emitter
from pulse_effect_assets import IDENTITY, bake, block, expect, groups, scalar, vector
from weapon_assets import GAME, PROJECT, RACES, canonical, prop, sha

ROOT = PROJECT/'dependencias/efectos-golpe-de-llama'
PREFIX = 'assets/effects/flame-strike/'
FORMAT = 'm2flame-strike-v1'
EVENT = .675183
CAMERA = (None,None,(.667883,100),(.664234,300))
LAYERS = (6,10,11,16)
TEXTURES = ('f1.dds','f3.dds','16-bottom.dds','doughnut.dds','youn_gi.dds','fragment copy.dds',
            'lens_orange.dds','blueburn copy.dds')
FILES = ({f'texture{i}.dds' for i in range(len(TEXTURES))} |
         {f'grade{grade}-{layer}.m2effect' for grade,n in enumerate(LAYERS) for layer in range(n)})


def generate():
    ROOT.mkdir(parents=True,exist_ok=True)
    sources={}

    def record(path):
        sources[path.relative_to(GAME).as_posix()]=sha(path)

    for grade,suffix in enumerate(('',*MASTER_SUFFIXES)):
        effects=set()
        for race in (2,6):
            _,pack,job=RACES[race]
            motion=pc_asset(f'ymir work/{pack}/{job}/skill/hwayeom{suffix}.msa')
            record(motion)
            data=motion.read_text(encoding='utf-8-sig')
            camera=CAMERA[grade]
            expect(data,dict(MotionDuration=1.5,MotionEventDataCount=3 if camera else 2))
            event=block(data,'Event00')
            expect(event,dict(MotionEventType=1,StartingTime=EVENT,IndependentFlag=0,AttachingEnable=0,FollowingEnable=0))
            if vector(event,'EffectPosition')!=(0.,0.,0.):
                raise ValueError('Flame Strike original origin changed')
            if camera:
                seconds,power=camera
                expect(block(data,'Event02'),dict(MotionEventType=2,StartingTime=seconds,DuringTime=.2,
                                                  Power=power,AffectingRange=200))
            effects.add(pc_asset(canonical(prop(event,'EffectFileName'))))
        effect,=effects
        record(effect)
        data=effect.read_text(encoding='utf-8-sig')
        emitters=groups(data,'Particle')
        if len(emitters)!=LAYERS[grade] or groups(data,'Mesh') or groups(data,'Light'):
            raise ValueError('Flame Strike original layer count changed')
        for layer,group in enumerate(emitters):
            emitter=block(group,'EmitterProperty')
            material=block(group,'ParticleProperty')
            loops=int(scalar(emitter,'LoopCount'))
            looping=bool(scalar(emitter,'CycleLoopEnable'))
            if looping and not 1<=loops<=4:
                raise ValueError('Unexpected Flame Strike loop count')
            config=read_emitter(group,EVENT,5,textures=TEXTURES,cycles=loops if looping else 1,
                                loop_enabled=looping,loop_count=loops,attach=int(scalar(material,'AttachEnable')),
                                projectile=True)
            end=EVENT+config['start']+config['cycle']*config['cycles']
            life=max(v for _,v in config['emission']['LifeTime'])
            payload,_=bake([config],lambda _:IDENTITY,frames=math.ceil((end+life)*60)+2,fps=60,
                           texture_count=len(TEXTURES),enhanced=True)
            (ROOT/f'grade{grade}-{layer}.m2effect').write_bytes(payload)
    for i,name in enumerate(TEXTURES):
        source=effect.parent/name
        record(source)
        shutil.copyfile(source,ROOT/f'texture{i}.dds')
    manifest=dict(format=FORMAT,sources=sources,files={f:sha(ROOT/f) for f in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')


def package_flame_strike(archive):
    manifest=ROOT/'manifest.json'
    data=json.loads(manifest.read_bytes())
    if data['format']!=FORMAT or set(data['files'])!=FILES:
        raise ValueError('Invalid Flame Strike effect catalog')
    for name,digest in data['files'].items():
        path=ROOT/name
        if path.is_symlink() or not 0<path.stat().st_size<=2*1024*1024 or sha(path)!=digest:
            raise ValueError(f'Changed Flame Strike asset: {name}')
        archive.write(path,PREFIX+name)
    archive.write(manifest,PREFIX+'manifest.json')
    return dict(files=len(FILES),manifest_sha256=sha(manifest))


if __name__=='__main__':
    generate()
