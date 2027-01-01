"""Convert the Dark Orb charge, release, flight and impact scripts registered by PC."""
import json
import math
import shutil
import struct

from class_skill_assets import MASTER_SUFFIXES, pc_asset
from flying_talisman_assets import emitter_position, read_emitter
from pulse_effect_assets import IDENTITY, bake, block, bone_sampler, curve, expect, groups, scalar, vector
from weapon_assets import GAME, PROJECT, canonical, prop, sha

ROOT = PROJECT/'dependencias/efectos-orbe-oscuro'
BASE = 'ymir work/pc/sura/effect/'
PREFIX = 'assets/effects/dark-orb/'
FORMAT = 'm2dark-orb-v1'
HAND = 'equip_right'
CHARGE_EVENT, DISCARD_EVENT, LAUNCH_EVENT = .148718, 1.379487, 1.389744
MAX_FLIGHT = 3.34
CHARGE_LAYERS = (3,3,4,3)
FLY_LAYERS = (4,4,4,5)
TINTS = ((1.,1.,1.,1.),(1.,.960784,1.,1.),(1.,.960784,0.,1.),(.541176,1.,.203922,1.))
TEXTURES = ('mine_edge copy.dds','monster_hand copy.dds','meonji.dds','ee_s.dds','o_sphere.dds',
            'youn_gi.dds','lens_orange.dds','y_splash.dds','geomhwan_twirl.dds')
FILES = {'orb.mde','mesh.tga'} | {f'texture{i}.dds' for i in range(len(TEXTURES))} | {
    f'{phase}{grade}-{layer}.m2effect' for phase,counts in
    (('charge',CHARGE_LAYERS),('fly',FLY_LAYERS),('impact',(6,6,6,6)))
    for grade,count in enumerate(counts) for layer in range(count)} | {
    f'discard{grade}-race{race}.m2effect' for grade in range(4) for race in (2,6)}


def flight_sources(path):
    text=path.read_text(encoding='utf-8-sig')
    expect(text,dict(SpreadingFlag=0,InitialVelocity=3000,ConeAngle=0,RollAngle=0,Gravity=0,
                     HitOnBackground=0,HitOnAnotherMonster=0,PierceCount=0,BombRange=50,
                     HomingFlag=1,HomingStartTime=0,HomingMaxAngle=180,Range=10000))
    if vector(text,'Acceleration')!=(0.,-100.,0.) or any(vector(text,'AngularVelocity')):
        raise ValueError('Dark Orb acceleration changed')
    attach=block(text,'AttachData')
    expect(attach,dict(Type=1,FlyType=1,TailFlag=0,Roll=0,Distance=0))
    return pc_asset(BASE+prop(attach,'AttachFile')),pc_asset(BASE+prop(text,'BombEffect'))


def validate_mesh(mesh, grade):
    expect(mesh,dict(StartTime=0.,MeshAnimationLoopEnable=1,MeshAnimationLoopCount=0,
                     MeshAnimationFrameDelay=.02,MeshElementCount=1))
    material=block(mesh,'MeshElement00')
    expect(material,dict(BillboardType=0,BlendingEnable=1,BlendingSrcType=2 if grade==2 else 3,BlendingDestType=2,
                         TextureAnimationLoopEnable=1,TextureAnimationFrameDelay=.02,
                         TextureAnimationStartFrame=0,ColorOperationType=5 if grade==2 else 4))
    if (prop(mesh,'MeshFileName')!='geom_hwan_gyouk.mde' or
        emitter_position(mesh)(0.)!=(0.,-20.086 if grade==3 else -20.086315,0.) or
        vector(material,'ColorFactor')!=TINTS[grade] or curve(material,'TimeEventAlpha')):
        raise ValueError('Dark Orb animated mesh material changed')


def export_layers(phase, grade, source, count, bones):
    text=source.read_text(encoding='utf-8-sig')
    layers=groups(text,'Particle')
    meshes=groups(text,'Mesh')
    if len(layers)!=count or len(meshes)!=int(phase=='fly') or groups(text,'Light'):
        raise ValueError('Dark Orb effect layers changed')
    if phase=='fly':
        validate_mesh(meshes[0],grade)
    for i,layer in enumerate(layers):
        emitter=block(layer,'EmitterProperty')
        cycle=scalar(emitter,'CycleLength')
        loops=int(scalar(emitter,'LoopCount'))
        looping=bool(scalar(emitter,'CycleLoopEnable'))
        endless=phase=='fly'
        if endless and (not looping or loops!=0):
            raise ValueError('Dark Orb flight has a finite emitter')
        event={'charge':CHARGE_EVENT,'discard':DISCARD_EVENT}.get(phase,0.)
        color=phase=='fly' and ((grade in (1,2) and i==1) or (grade==2 and i==3))
        detached_flight=((3,),(3,),(0,),(3,4))
        attached=phase=='charge' or (phase=='fly' and i not in detached_flight[grade])
        cycles=math.ceil(MAX_FLIGHT/cycle) if endless else loops if looping else 1
        config=read_emitter(layer,event,3 if color else 5,textures=TEXTURES,cycles=cycles,
                            loop_count=loops,loop_enabled=looping,attach=int(attached),projectile=True)
        config.update(spin=0.,rotation_curve=(),bone=phase=='discard')
        end=event+config['start']+cycle*cycles
        if endless:
            config['stop']=MAX_FLIGHT
            end=MAX_FLIGHT
        life=max(v for _,v in curve(emitter,'TimeEventLifeTime'))
        for race in bones if phase=='discard' else (None,):
            sample=bones[race] if race is not None else lambda _:IDENTITY
            payload,_=bake([config],sample,frames=math.ceil((end+life)*60)+2,fps=60,
                           texture_count=len(TEXTURES),enhanced=True)
            name=f'discard{grade}-race{race}' if race is not None else f'{phase}{grade}-{i}'
            (ROOT/f'{name}.m2effect').write_bytes(payload)


def generate():
    from PIL import Image

    ROOT.mkdir(parents=True,exist_ok=True)
    registration=GAME/'client/assets/root/playersettingmodule.py'
    if '+21, "mahwan" + END_STRING + ".msa")' not in registration.read_text(encoding='utf-8-sig'):
        raise ValueError('Dark Orb is no longer registered as mahwan')
    sources={registration}
    bones={}
    for race in (2,6):
        hand=PROJECT/f'dependencias/sura-skills/race{race}/geomhwan.m2attach'
        sources.add(hand)
        bones[race]=bone_sampler(hand)

    for grade,suffix in enumerate(('',*MASTER_SUFFIXES)):
        source_sets=[set() for _ in range(3)]
        for pack in ('pc','pc2'):
            root=f'ymir work/{pack}/sura/skill/'
            motion=pc_asset(root+f'mahwan{suffix}.msa')
            sources.add(motion)
            data=motion.read_text(encoding='utf-8-sig')
            expect(data,dict(MotionDuration=2.,MotionEventDataCount=3))
            if canonical(prop(data,'MotionFileName'))!=root+'geomhwan.gr2':
                raise ValueError('Dark Orb uses an unexpected body motion')
            for index,seconds in enumerate((DISCARD_EVENT,CHARGE_EVENT,LAUNCH_EVENT)):
                event=block(data,f'Event0{index}')
                expect(event,dict(MotionEventType=6 if index==2 else 1,StartingTime=seconds,AttachingEnable=1))
                if index!=2:
                    expect(event,dict(IndependentFlag=0,FollowingEnable=1))
                if prop(event,'AttachingBoneName')!=HAND or any(vector(event,'FlyPosition' if index==2 else 'EffectPosition')):
                    raise ValueError('Dark Orb right hand attachment changed')
                path=prop(event,'FlyFileName',prop(event,'flyfilename','')) if index==2 else prop(event,'EffectFileName')
                source_sets[index].add(pc_asset(canonical(path)))
        if any(len(paths)!=1 for paths in source_sets):
            raise ValueError('Dark Orb effects differ between character models')
        discard,charge,script=(next(iter(paths)) for paths in source_sets)
        fly,impact=flight_sources(script)
        sources.update((discard,charge,script,fly,impact))
        for phase,resource,count in (('charge',charge,CHARGE_LAYERS[grade]),('discard',discard,1),
                                     ('fly',fly,FLY_LAYERS[grade]),('impact',impact,6)):
            export_layers(phase,grade,resource,count,bones)

    mesh=pc_asset(BASE+'geom_hwan_gyouk.mde')
    mesh_bytes=mesh.read_bytes()
    if mesh_bytes[:11]!=b'EffectData\0' or struct.unpack_from('<II',mesh_bytes,11)!=(1,17):
        raise ValueError('Dark Orb mesh layout changed')
    texture=canonical(mesh_bytes[51:179].split(b'\0',1)[0].decode())
    if texture!=BASE+'e copy.jpg':
        raise ValueError('Dark Orb original mesh texture changed')
    diffuse=pc_asset(texture)
    sources.update((mesh,diffuse))
    shutil.copyfile(mesh,ROOT/'orb.mde')
    with Image.open(diffuse) as image:
        image.convert('RGB').save(ROOT/'mesh.tga')
    for i,name in enumerate(TEXTURES):
        path=pc_asset(BASE+name)
        sources.add(path)
        shutil.copyfile(path,ROOT/f'texture{i}.dds')
    manifest=dict(format=FORMAT,sources={p.relative_to(GAME).as_posix():sha(p) for p in sorted(sources)},
                  files={name:sha(ROOT/name) for name in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')


def package_dark_orb(archive):
    manifest=ROOT/'manifest.json'
    data=json.loads(manifest.read_bytes())
    if data['format']!=FORMAT or set(data['files'])!=FILES:
        raise ValueError('Invalid Dark Orb effect catalog')
    for name,digest in data['files'].items():
        path=ROOT/name
        if path.is_symlink() or not 0<path.stat().st_size<=2*1024*1024 or sha(path)!=digest:
            raise ValueError(f'Changed Dark Orb effect asset: {name}')
        archive.write(path,PREFIX+name)
    archive.write(manifest,PREFIX+'manifest.json')
    return dict(files=len(FILES),manifest_sha256=sha(manifest))


if __name__=='__main__':
    generate()
