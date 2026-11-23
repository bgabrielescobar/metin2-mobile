"""Export the PC Fire Arrow preparation attached to the Ninja's feet and bow."""
import json
import math
import shutil
import struct

from class_skill_assets import MASTER_SUFFIXES, pc_asset
from flying_talisman_assets import read_emitter
from pulse_effect_assets import IDENTITY, bake, block, curve, expect, groups, scalar, vector
from strike_effect_assets import export_effect_bone, position
from weapon_assets import GAME, PROJECT, RACES, canonical, prop, sha

ROOT = PROJECT/'dependencias/efectos-flecha-de-fuego'
MOTIONS = PROJECT/'dependencias/ninja-shaman-skills'
RACES_USED = (1,5)
START = (.076923,.169231)
RELEASE = 1.318735
BONES = ('Bip01 Footsteps','equip_left','equip_right')
LAYERS = ((2,2),(2,2),(3,4),(3,5))
TEXTURES = ('16-bottom.dds','16 copy.dds','9-1 copy.dds','cure.dds')
FILES = ({'energyup.mde','energy.tga','meshes.json'} |
         {f'texture{i}.dds' for i in range(len(TEXTURES))} |
         {f'race{race}.m2attach' for race in RACES_USED} |
         {f'grade{grade}-{phase}-{layer}.m2effect' for grade,phases in enumerate(LAYERS)
          for phase,count in enumerate(phases) for layer in range(count)})
FORMAT = 'm2fire-arrow-prep-v1'
PREFIX = 'assets/effects/fire-arrow/'


def mesh_description(group):
    expect(group,dict(MeshAnimationLoopEnable=1,MeshAnimationLoopCount=6,MeshAnimationFrameDelay=.015,MeshElementCount=4))
    if prop(group,'MeshFileName')!='energyup.mde':
        raise ValueError('Fire Arrow original mesh changed')
    parts=[]
    for i in range(4):
        part=block(group,f'MeshElement{i:02}')
        expect(part,dict(BillboardType=0,BlendingEnable=1,BlendingSrcType=5,BlendingDestType=2,
                         TextureAnimationLoopEnable=1,TextureAnimationStartFrame=0,ColorOperationType=4))
        parts.append(dict(color=vector(part,'ColorFactor'),alpha=curve(part,'TimeEventAlpha',max_time=2.)))
    return dict(start=scalar(group,'StartTime'),offset=position(group),parts=parts)


def generate():
    from PIL import Image

    ROOT.mkdir(parents=True,exist_ok=True)
    work=PROJECT/'build/fire-arrow'
    work.mkdir(exist_ok=True)
    sources={}

    def record(path):
        sources[path.relative_to(GAME).as_posix()]=sha(path)

    for race in RACES_USED:
        track,_=export_effect_bone(race,'hwajo',MOTIONS,work,record,BONES[0],fallback_to_actor=race==5)
        shutil.copyfile(track,ROOT/f'race{race}.m2attach')
    meshes=[]
    for grade,suffix in enumerate(('',*MASTER_SUFFIXES)):
        effects=[set(),set()]
        for race in RACES_USED:
            _,pack,job=RACES[race]
            msa=pc_asset(f'ymir work/{pack}/{job}/skill/hwajo{suffix}.msa')
            record(msa)
            data=msa.read_text(encoding='utf-8-sig')
            expect(data,dict(MotionDuration=2,MotionEventDataCount=3))
            for i,variants in enumerate(effects):
                event=block(data,f'Event{i:02}')
                expect(event,dict(MotionEventType=1,StartingTime=START[i],AttachingEnable=1,FollowingEnable=1,IndependentFlag=0))
                if prop(event,'AttachingBoneName')!=BONES[i] or vector(event,'EffectPosition')!=(0.,0.,0.):
                    raise ValueError('Fire Arrow preparation attachment changed')
                variants.add(pc_asset(canonical(prop(event,'EffectFileName'))))
            event=block(data,'Event02')
            expect(event,dict(MotionEventType=6,StartingTime=RELEASE,AttachingEnable=1))
            if prop(event,'AttachingBoneName')!=BONES[2] or vector(event,'FlyPosition')!=(0.,-30.,0.):
                raise ValueError('Fire Arrow release changed')
        for phase,variants in enumerate(effects):
            effect,=variants
            record(effect)
            data=effect.read_text(encoding='utf-8-sig')
            particles=groups(data,'Particle')
            geometry=groups(data,'Mesh')
            if len(particles)!=LAYERS[grade][phase] or len(geometry)!=(1+(grade>=2) if phase==0 else 0) or groups(data,'Light'):
                raise ValueError('Fire Arrow preparation layer count changed')
            if phase==0:
                meshes.append([mesh_description(group) for group in geometry])
            for layer,group in enumerate(particles):
                loop_count=int(layer==0 or (phase==1 and layer>=3))
                emitter=read_emitter(group,START[phase],5,textures=TEXTURES,loop_count=loop_count,projectile=True)
                life=max(v for _,v in emitter['emission']['LifeTime'])
                end=START[phase]+emitter['start']+emitter['cycle']+life
                payload,_=bake([emitter],lambda _:IDENTITY,frames=math.ceil(end*60)+2,fps=60,
                               texture_count=len(TEXTURES),enhanced=True)
                (ROOT/f'grade{grade}-{phase}-{layer}.m2effect').write_bytes(payload)
    mesh=effect.parent/'energyup.mde'
    texture=effect.parent/'5 copy.jpg'
    data=mesh.read_bytes()
    if data[:11]!=b'EffectData\0' or struct.unpack_from('<II',data,11)!=(4,41):
        raise ValueError('Fire Arrow original MDE catalog changed')
    offset=19
    for _ in range(4):
        path=data[offset+32:offset+160].split(b'\0',1)[0].decode('ascii')
        if canonical(path).split('/')[-1]!=texture.name:
            raise ValueError('Fire Arrow original mesh texture changed')
        positions,indices,uvs=struct.unpack_from('<III',data,offset+160)
        offset+=172+41*(4+12*positions+8*indices+8*uvs)
    if offset!=len(data):
        raise ValueError('Fire Arrow original MDE length changed')
    for path in (mesh,texture):
        record(path)
    shutil.copyfile(mesh,ROOT/mesh.name)
    with Image.open(texture) as image:
        image.convert('RGB').save(ROOT/'energy.tga')
    for i,name in enumerate(TEXTURES):
        path=effect.parent/name
        record(path)
        shutil.copyfile(path,ROOT/f'texture{i}.dds')
    (ROOT/'meshes.json').write_text(json.dumps(meshes,separators=(',',':'))+'\n',encoding='utf-8')
    manifest=dict(format=FORMAT,sources=sources,files={name:sha(ROOT/name) for name in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')


def package_fire_arrow(archive):
    manifest=ROOT/'manifest.json'
    data=json.loads(manifest.read_bytes())
    if data['format']!=FORMAT or set(data['files'])!=FILES:
        raise ValueError('Invalid Fire Arrow preparation catalog')
    for name,digest in data['files'].items():
        path=ROOT/name
        if path.is_symlink() or not 0<path.stat().st_size<=2*1024*1024 or sha(path)!=digest:
            raise ValueError(f'Changed Fire Arrow preparation asset: {name}')
        archive.write(path,PREFIX+name)
    archive.write(manifest,PREFIX+'manifest.json')
    return dict(files=len(FILES),manifest_sha256=sha(manifest))


if __name__=='__main__':
    generate()
