"""Convert the cast and sustained Dark Protection effects registered by PC."""
import json
import math
import shutil
import struct

from class_skill_assets import MASTER_SUFFIXES, pc_asset
from flying_talisman_assets import emitter_position, read_emitter
from pulse_effect_assets import IDENTITY, bake, block, curve, expect, groups, scalar, vector
from weapon_assets import GAME, PROJECT, RACES, canonical, prop, sha

ROOT = PROJECT/'dependencias/efectos-proteccion-oscura'
PREFIX = 'assets/effects/dark-protection/'
FORMAT = 'm2dark-protection-v1'
EVENT = .335766
PERIODS = (1.,2.,1.,.1,.3)
LOOP_STARTS = (0.,.152,0.,0.,0.)
WARMUP_CYCLES = (1,1,1,4,2)
TEXTURES = ('white_energy copy.dds','black_energy copy.dds','jumagap_spark.dds','jumagap_loop.dds',
            'jumagap_in.dds','white_burn.dds','black_mine_edge.dds')
FILES = ({'aura.mde','mesh.tga'} | {f'texture{i}.dds' for i in range(len(TEXTURES))} |
         {f'aura{i}.m2effect' for i in range(len(PERIODS))} |
         {f'cast{variant}-{i}.m2effect' for variant,count in enumerate((7,9)) for i in range(count)})


def pack_layer(config, file):
    # This PC implementation leaves the per-particle rotation type at its
    # initialized value (NONE); it still applies random initial rotation.
    config.update(spin=0.,rotation_curve=())
    life=max(v for _,v in config['emission']['LifeTime'])
    end=config['event']+config['start']+config['cycle']*config['cycles']+life
    payload,_=bake([config],lambda _:IDENTITY,frames=math.ceil(end*60)+2,
                   fps=60,texture_count=len(TEXTURES),enhanced=True)
    (ROOT/file).write_bytes(payload)


def generate():
    from PIL import Image

    ROOT.mkdir(parents=True,exist_ok=True)
    registration=GAME/'client/assets/root/playersettingmodule.py'
    virtual='ymir work/pc/sura/effect/heuksin_loop.mse'
    if f'chrmgr.EFFECT_AFFECT+25, "", "d:/{virtual}"' not in registration.read_text(encoding='utf-8-sig'):
        raise ValueError('Dark Protection registration changed')
    aura=pc_asset(virtual)
    sources=[registration,aura]
    data=aura.read_text(encoding='utf-8-sig')
    emitters=groups(data,'Particle')
    mesh,=groups(data,'Mesh')
    if len(emitters)!=5 or groups(data,'Light'):
        raise ValueError('Dark Protection aura layers changed')
    expect(mesh,dict(StartTime=0.,MeshAnimationLoopEnable=1,MeshAnimationLoopCount=0,
                     MeshAnimationFrameDelay=.02,MeshElementCount=4))
    for i in range(4):
        material=block(mesh,f'MeshElement0{i}')
        expect(material,dict(BillboardType=0,BlendingEnable=1,BlendingSrcType=2,BlendingDestType=2,
                             TextureAnimationLoopEnable=1,TextureAnimationStartFrame=0,ColorOperationType=4))
        if vector(material,'ColorFactor')!=(.321569,.321569,.321569,1.) or curve(material,'TimeEventAlpha')!=[[0.,.278351]]:
            raise ValueError('Dark Protection mesh material changed')
    if emitter_position(mesh)(0.)!=(0.,3.424,110.306):
        raise ValueError('Dark Protection mesh origin changed')
    mesh_file=aura.parent/prop(mesh,'MeshFileName')
    mesh_bytes=mesh_file.read_bytes()
    if mesh_bytes[:11]!=b'EffectData\0' or struct.unpack_from('<II',mesh_bytes,11)!=(4,101):
        raise ValueError('Dark Protection MDE layout changed')
    offset=19
    for _ in range(4):
        texture=canonical(mesh_bytes[offset+32:offset+160].split(b'\0',1)[0].decode())
        if texture!='ymir work/pc/sura/effect/chiu.jpg':
            raise ValueError('Dark Protection mesh texture changed')
        vertices,indices,uvs=struct.unpack_from('<III',mesh_bytes,offset+160)
        offset+=172+101*(4+12*vertices+8*indices+8*uvs)
    if offset!=len(mesh_bytes):
        raise ValueError('Dark Protection MDE length changed')
    diffuse=pc_asset(texture)
    sources.extend((mesh_file,diffuse))
    shutil.copyfile(mesh_file,ROOT/'aura.mde')
    with Image.open(diffuse) as image:
        image.convert('RGB').save(ROOT/'mesh.tga')

    for i,layer in enumerate(emitters):
        expect(layer,dict(StartTime=LOOP_STARTS[i]))
        config=read_emitter(layer,0.,2 if i==1 else 5,textures=TEXTURES,
                            cycles=WARMUP_CYCLES[i]+1,attach=int(i not in (1,2)),projectile=True,dest_blend=6)
        if config['cycle']!=PERIODS[i]:
            raise ValueError('Dark Protection loop period changed')
        pack_layer(config,f'aura{i}.m2effect')

    cast_names=('jumagap.mse','jumagap_4_making.mse')
    for grade,suffix in enumerate(('',*MASTER_SUFFIXES)):
        for race in (2,6):
            _,pack,job=RACES[race]
            path=f'ymir work/{pack}/{job}/skill/'
            motion=pc_asset(path+f'heuksin{suffix}.msa')
            data=motion.read_text(encoding='utf-8-sig')
            event=block(data,'Event00')
            expect(data,dict(MotionDuration=2.,MotionEventDataCount=1))
            expect(event,dict(MotionEventType=1,StartingTime=EVENT,IndependentFlag=0,AttachingEnable=0,FollowingEnable=0))
            if (any(vector(event,'EffectPosition')) or
                canonical(prop(data,'MotionFileName'))!=path+'jumagap.gr2' or
                canonical(prop(event,'EffectFileName'))!=virtual.rsplit('/',1)[0]+'/'+cast_names[int(grade==3)]):
                raise ValueError('Dark Protection motion or cast effect changed')
            sources.append(motion)
    for variant,name in enumerate(cast_names):
        cast=aura.parent/name
        sources.append(cast)
        data=cast.read_text(encoding='utf-8-sig')
        layers=groups(data,'Particle')
        if len(layers)!=(9 if variant else 7) or groups(data,'Mesh') or groups(data,'Light'):
            raise ValueError('Dark Protection cast layers changed')
        for i,layer in enumerate(layers):
            e,p=(block(layer,kind+'Property') for kind in ('Emitter','Particle'))
            looping=bool(scalar(e,'CycleLoopEnable'))
            loops=int(scalar(e,'LoopCount'))
            config=read_emitter(layer,EVENT,5,textures=TEXTURES,cycles=loops if looping else 1,
                                loop_count=loops,loop_enabled=looping,attach=int(scalar(p,'AttachEnable')),
                                projectile=True,dest_blend=6)
            pack_layer(config,f'cast{variant}-{i}.m2effect')

    for i,name in enumerate(TEXTURES):
        source=aura.parent/name
        sources.append(source)
        shutil.copyfile(source,ROOT/f'texture{i}.dds')
    manifest=dict(format=FORMAT,sources={p.relative_to(GAME).as_posix():sha(p) for p in sources},
                  files={name:sha(ROOT/name) for name in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')


def package_dark_protection(archive):
    manifest=ROOT/'manifest.json'
    data=json.loads(manifest.read_bytes())
    if data['format']!=FORMAT or set(data['files'])!=FILES:
        raise ValueError('Invalid Dark Protection effect catalog')
    for name,digest in data['files'].items():
        path=ROOT/name
        if path.is_symlink() or not 0<path.stat().st_size<=2*1024*1024 or sha(path)!=digest:
            raise ValueError(f'Changed Dark Protection effect asset: {name}')
        archive.write(path,PREFIX+name)
    archive.write(manifest,PREFIX+'manifest.json')
    return dict(files=len(FILES),manifest_sha256=sha(manifest))


if __name__=='__main__':
    generate()
