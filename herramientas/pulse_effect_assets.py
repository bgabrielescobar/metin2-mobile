"""Bake the five emitters in the original Pulso espiritual MSE definitions."""
import json
import math
import random
import re
import shutil
import struct
import subprocess
from pathlib import Path

from flat_effect_assets import block, curve, groups, list_body, scalar
from weapon_assets import GAME, PROJECT, RACES, canonical, disk_path, prop, sha

ROOT = PROJECT / 'dependencias/efectos-pulso'
FPS = 60
FRAMES = 101
TEXTURES = ('spark copy.dds', 'gyouk_gong_center_2 copy.dds', 'cure.dds',
            'Rotation of gihyeol_spash.dds')
FILES = {f'texture{i}.dds' for i in range(len(TEXTURES))} | {f'race{r}.m2effect' for r in (0, 4)}
SOURCES = ('gigongcham_making.mse', 'gigongcham_swing.mse')
EVENTS = (.457421, .957016)
BONE = 'Bip01 Spine1'
IDENTITY = (1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)
EMITTER_CURVES = ('EmissionCountPerSecond', 'LifeTime', 'SizeX', 'SizeY', 'EmittingSize', 'EmittingVelocity',
                  'EmittingDirectionX', 'EmittingDirectionY', 'EmittingDirectionZ')
PARTICLE_CURVES = ('ScaleX', 'ScaleY', 'ColorRed', 'ColorGreen', 'ColorBlue', 'Alpha')


def value(keys, time):
    if not keys:
        return 0.
    if time <= keys[0][0]:
        return keys[0][1]
    for (t0, v0), (t1, v1) in zip(keys, keys[1:]):
        if time <= t1:
            sample = v0 + (v1 - v0) * (time - t0) / (t1 - t0)
            return max(min(v0,v1),min(max(v0,v1),sample))
    return keys[-1][1]


def vector(text, key):
    row = re.search(r'^\s*'+key+r'\s+([^\r\n]+)$', text, re.M)
    return tuple(map(float,row.group(1).split()))


def expect(text, fields):
    for key, expected in fields.items():
        if scalar(text,key) != expected:
            raise ValueError('Propiedad MSE incompatible: '+key)


def load_emitters(path, event, bone_attached):
    text = path.read_text(encoding='utf-8-sig')
    if groups(text,'Mesh') or groups(text,'Light'):
        raise ValueError('El MSE contiene geometría o luces inesperadas')
    result = []
    for group in groups(text,'Particle'):
        e = block(group,'EmitterProperty')
        p = block(group,'ParticleProperty')
        expect(e,dict(CycleLoopEnable=0,LoopCount=0))
        expect(p,dict(SrcBlendType=5,DestBlendType=2,ColorOperationType=4,AttachEnable=0,
                      RotationType=0,RotationSpeed=0,RotationRandomStartingBegin=0,RotationRandomStartingEnd=0))
        for base,key in ((e,'EmittingAngularVelocity'),(p,'Gravity'),(p,'AirResistance'),(p,'Rotation')):
            if any(v for _,v in curve(base,'TimeEvent'+key)):
                raise ValueError('Las partículas originales requieren otra fórmula: '+key)
        texture = re.findall(r'"([^"\n]+)"',list_body(p,'TextureFiles'))
        if len(texture)!=1 or texture[0] not in TEXTURES:
            raise ValueError('Textura original incompatible')
        center = list_body(group,'TimeEventPosition').split()
        if center[:2]!=['0.000000','"MOVING_TYPE_DIRECT"'] or len(center)!=5:
            raise ValueError('Emisor con desplazamiento no admitido')
        shape,advanced=scalar(e,'EmitterShape'),scalar(e,'EmitterAdvancedType')
        edge=scalar(e,'EmitterEmitFromEdgeFlag')
        if (shape,advanced,edge) not in ((0,0,0),(3,0,1),(3,2,1)):
            raise ValueError('Emisión esférica incompatible')
        billboard=scalar(p,'BillboardType')
        stretch=scalar(p,'StretchEnable')
        if (billboard,stretch) not in ((1,0),(1,1),(3,1)):
            raise ValueError('Orientación de partícula incompatible')
        result.append(dict(event=event,start=scalar(group,'StartTime'),cycle=scalar(e,'CycleLength'),
                           maximum=int(scalar(e,'MaxEmissionCount')),sphere=shape==3,inner=advanced==2,
                           radius=scalar(e,'EmittingRadius') if shape==3 else 0.,
                           jitter=vector(e,'EmittingDirection'),center=tuple(map(float,center[2:])),
                           texture=TEXTURES.index(texture[0]),facing=2 if stretch else 1,bone=bone_attached,
                           emission={k:curve(e,'TimeEvent'+k) for k in EMITTER_CURVES},
                           appearance=[curve(p,'TimeEvent'+k) for k in PARTICLE_CURVES]))
    return result


def transform(matrix, v, point=False):
    return tuple(sum(matrix[col*4+axis]*v[col] for col in range(3))+
                 (matrix[12+axis] if point else 0) for axis in range(3))


def plus(a,b):
    return tuple(x+y for x,y in zip(a,b))


def times(v,s):
    return tuple(x*s for x in v)


def rotate_about(v, axis, degrees):
    norm = math.sqrt(sum(x*x for x in axis))
    if not norm:
        return v
    axis = times(axis, 1/norm)
    a, b, c = axis
    x, y, z = v
    cross = (b*z-c*y,c*x-a*z,a*y-b*x)
    angle = math.radians(degrees)
    cosine, sine = math.cos(angle), math.sin(angle)
    projected = sum(x*y for x,y in zip(axis,v))
    return plus(plus(times(v,cosine),times(cross,sine)),times(axis,projected*(1-cosine)))


def bone_sampler(path):
    data = path.read_bytes()
    magic,version,count,hands,_,duration,reserved = struct.unpack_from('<8sIIIffI',data)
    if magic!=b'M2ATTACH' or version!=1 or hands!=1 or reserved or count<2 or len(data)!=32+count*64:
        raise ValueError('Pista original de hueso inválida')
    matrices = list(struct.iter_unpack('<16f',data[32:]))
    def sample(time):
        frame = min(count-1,max(0.,time/duration*(count-1)))
        index = min(count-2,int(frame))
        fraction = frame-index
        return tuple(a+(b-a)*fraction for a,b in zip(matrices[index],matrices[index+1]))
    return sample


def bake(emitters, sample_bone, *, frames=FRAMES, fps=FPS, texture_count=len(TEXTURES), ground=False, enhanced=False):
    # Fixed present-independent step with the original emission residue, cap,
    # velocity and lifetime rules. The seed fixes the original random ranges.
    rng = random.Random(0x164)
    live = [[] for _ in emitters]
    residue = [0. for _ in emitters]
    payload = bytearray(struct.pack('<8sIIII',b'M2FXBAKE',3 if enhanced else 2 if ground else 1,frames,fps,texture_count))
    next_id = 0
    coverage = set()
    peak = 0
    for frame_index in range(frames):
        time = frame_index/fps
        records = []
        for i, e in enumerate(emitters):
            local = time-e['event']-e['start']
            angle = -value(e.get('angular',()),local)
            follow = sample_bone(time) if e.get('follow') else None
            axis = transform(sample_bone(time),(0,0,1)) if angle else None
            for part in live[i]:
                age = time-part['birth']
                if age > part['life']:
                    continue
                k = min(1.,age/part['life'])
                if drag := e.get('drag'):
                    part['velocity'] = times(part['velocity'],1-value(drag,k))
                gravity = e.get('gravity')
                if gravity:
                    vx,vy,vz=part['velocity']
                    part['velocity']=(vx,vy,vz-value(gravity,k)/fps)
                pos = plus(part['position'],times(part['velocity'],age))
                delta = times(part['velocity'],1/fps)
                if (drag or gravity) and axis is None:
                    pos = plus(part['current'],delta)
                    part['current'] = pos
                if axis is not None:
                    previous = part['current']
                    center = part['center']
                    relative = plus(plus(previous,delta),times(center,-1))
                    pos = plus(center,rotate_about(relative,axis,angle))
                    delta = plus(pos,times(previous,-1))
                    part['current'] = pos
                if follow is not None:
                    pos, delta = transform(follow,pos,point=True), transform(follow,delta)
                sx,sy,r,g,b,alpha = (value(keys,k) for keys in e['appearance'])
                if rotation_curve := e.get('rotation_curve'):
                    part['rotation'] = math.remainder(part['rotation']+value(rotation_curve,k)/fps,360.)
                elif part['spin']:
                    part['rotation'] = math.remainder(part['rotation']+part['spin']/fps,360.)
                if (delay:=e.get('texture_delay')) and age>=part['next_texture']:
                    options=e['texture_options']
                    if e.get('sequential_textures'):
                        part['texture']=options[(options.index(part['texture'])+part['texture_step'])%len(options)]
                    else:
                        part['texture']=rng.choice(options)
                    part['next_texture']+=delay
                flags=e['facing'] | (128 if e.get('modulate2x') else 0)
                records.append((part['id'],part['texture'],flags,*pos,part['half_x']*sx,part['half_y']*sy,
                                *delta,r,g,b,alpha,part['rotation']))
            live[i] = [part for part in live[i] if time-part['birth']<=part['life']]
            if local<=0 or local>=e['cycle']*e.get('cycles',1) or time>=e.get('stop',math.inf):
                continue
            local %= e['cycle']
            v = {key:value(keys,local) for key,keys in e['emission'].items()}
            amount = residue[i]+v['EmissionCountPerSecond']/fps
            count = int(amount)
            residue[i] = amount-count
            if v['LifeTime']<=0:
                continue
            pose = sample_bone(time) if e['bone'] else IDENTITY
            matrix = IDENTITY if follow is not None else pose
            rotation = math.degrees(math.atan2(-pose[1],pose[5])) if e['facing']==0 else 0.
            position = e['position'](local) if 'position' in e else e['center']
            center = transform(matrix,position,point=True)
            for _ in range(min(count,e['maximum']-len(live[i]))):
                next_id += 1
                direction = (0.,0.,0.)
                shape=e.get('shape',3 if e.get('sphere') else 0)
                radius=e['radius']
                if shape in (1,3):
                    sample = tuple(rng.uniform(-500,500) for _ in range(2 if shape==1 else 3))
                    if shape==1:
                        sample+=0.,
                    norm=math.sqrt(sum(x*x for x in sample))
                    if norm:
                        direction=times(sample,1/norm)
                    if not e.get('edge',True):
                        radius=rng.uniform(0,radius)
                displacement=times(direction,radius+v['EmittingSize'])
                if shape==2:
                    displacement=tuple(rng.uniform(-a/2,a/2)+v['EmittingSize'] for a in e['box'])
                    norm=math.sqrt(sum(x*x for x in displacement))
                    if norm:
                        direction=times(displacement,1/norm)
                origin = transform(matrix,plus(position,displacement),point=True)
                base_velocity = transform(matrix,tuple(v['EmittingDirection'+axis] for axis in 'XYZ'))
                if e['inner']:
                    base_velocity = plus(base_velocity,times(transform(matrix,direction),-100))
                elif e.get('outward'):
                    outward=tuple(rng.uniform(-100,100) for _ in range(3)) if shape==0 else times(transform(matrix,direction),100)
                    base_velocity = plus(base_velocity,outward)
                jitter = tuple(rng.uniform(-a/2,a/2)*1000 if a>0 else 0. for a in e['jitter'])
                velocity = times(plus(base_velocity,jitter),v['EmittingVelocity'])
                texture=rng.choice(e['texture_options']) if e.get('texture_options') and e.get('random_texture_start',True) else e['texture']
                spin=e.get('spin',0.)
                if spin and not e.get('fixed_spin') and rng.randrange(2):
                    spin=-spin
                initial_rotation=rotation
                if limits := e.get('initial_rotation'):
                    initial_rotation+=rng.uniform(*limits)
                part=dict(id=next_id,birth=time,life=v['LifeTime'],position=origin,velocity=velocity,texture=texture,
                          current=origin,center=center,half_x=v['SizeX'],half_y=v['SizeY'],rotation=initial_rotation,spin=spin,
                          texture_step=rng.choice((-1,1)) if e.get('random_direction') else 1,
                          next_texture=e.get('texture_delay',0.))
                live[i].append(part)
                sx,sy,r,g,b,alpha = (value(keys,0.) for keys in e['appearance'])
                delta = times(velocity,1/fps)
                if follow is not None:
                    origin, delta = transform(follow,origin,point=True), transform(follow,delta)
                flags=e['facing'] | (128 if e.get('modulate2x') else 0)
                records.append((next_id,texture,flags,*origin,part['half_x']*sx,part['half_y']*sy,
                                *delta,r,g,b,alpha,initial_rotation))
                coverage.add(i)
        if frame_index in (0,frames-1) and records:
            raise ValueError('La secuencia no está cerrada')
        peak=max(peak,len(records))
        payload.extend(struct.pack('<H',len(records)))
        for row in sorted(records):
            payload.extend(struct.pack('<HBB13f',*row) if ground or enhanced else struct.pack('<HBB12f',*row[:-1]))
    if coverage!=set(range(len(emitters))) or peak>(160 if ground or enhanced else 128) or next_id>(2048 if enhanced else 512):
        raise ValueError(f'Emisión incompleta o fuera del presupuesto ({len(coverage)} emisores, {peak} simultáneas, {next_id} partículas)')
    return payload,dict(particles=next_id,peak=peak)


def package_pulse_effects(archive):
    manifest=ROOT/'manifest.json'
    data=json.loads(manifest.read_bytes())
    if data['format']!='m2pulsefx-v1' or set(data['files'])!=FILES:
        raise ValueError('Catálogo de partículas de Pulso incompatible')
    for name,digest in data['files'].items():
        path=ROOT/name
        if path.is_symlink() or not 0<path.stat().st_size<=2*1024*1024 or sha(path)!=digest:
            raise ValueError('Recurso de partículas alterado: '+name)
        archive.write(path,'assets/effects/pulse/'+name)
    archive.write(manifest,'assets/effects/pulse/manifest.json')
    return dict(files=len(FILES)+1,manifest_sha256=sha(manifest))


def generate():
    ROOT.mkdir(exist_ok=True)
    work=PROJECT/'build/pulse-effects63'
    work.mkdir(exist_ok=True)
    converter=PROJECT/'build/weapon-export15/Release/m2_weapon_export.exe'
    sample=GAME/'client/assets/item/ymir work/item/weapon/00010.gr2'
    source_dir=disk_path('ymir work/pc/warrior/effect/gigongcham_making.mse').parent
    inputs={}
    def record(path):
        inputs[path.relative_to(GAME).as_posix()]=sha(path)
    emitters=[]
    for i,(name,event) in enumerate(zip(SOURCES,EVENTS)):
        source=source_dir/name
        record(source)
        rows=load_emitters(source,event,i==0)
        if len(rows)!=(3 if i==0 else 2):
            raise ValueError('Cantidad de emisores inesperada')
        emitters.extend(rows)
    for i,name in enumerate(TEXTURES):
        source=source_dir/name
        record(source)
        shutil.copyfile(source,ROOT/f'texture{i}.dds')
    stats={}
    for race in (0,4):
        script,pack,job=RACES[race]
        base=f'ymir work/{pack}/{job}'
        msa=disk_path(base+'/skill/gigongcham.msa')
        record(msa)
        text=msa.read_text(encoding='utf-8-sig')
        for index,(name,time) in enumerate(zip(SOURCES,EVENTS)):
            event=block(text,f'Event0{index}')
            expected=1 if index==0 else 0
            expect(event,dict(MotionEventType=1,StartingTime=time,IndependentFlag=0,AttachingEnable=expected,
                              FollowingEnable=expected))
            if vector(event,'EffectPosition')!=(0.,0.,0.) or prop(event,'EffectFileName').lower()!='d:/ymir work/pc/warrior/effect/'+name:
                raise ValueError('Evento MSA original incompatible')
            if index==0 and prop(event,'AttachingBoneName')!=BONE:
                raise ValueError('Hueso de creación incompatible')
        msm=GAME/'client/assets/root/msm'/(script+'.msm')
        config=msm.read_text(encoding='utf-8-sig')
        body=disk_path(canonical(prop(block(config,'ShapeData00'),'Model',prop(config,'BaseModelFileName')),base))
        motion=disk_path(canonical(prop(text,'MotionFileName'),base))
        for source in (msm,body,motion):
            record(source)
        target=work/f'race{race}.m2model'
        subprocess.run([converter,target,body,motion,'--attach',sample,BONE],check=True,capture_output=True,timeout=60)
        payload,stats[str(race)]=bake(emitters,bone_sampler(target.with_suffix('.m2attach')))
        (ROOT/f'race{race}.m2effect').write_bytes(payload)
    record(Path(__file__).resolve())
    data=dict(format='m2pulsefx-v1',fps=FPS,events=EVENTS,emitters=len(emitters),bone=BONE,stats=stats,
              textures=TEXTURES,source_inputs=inputs,files={name:sha(ROOT/name) for name in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(stats))


if __name__=='__main__':
    generate()
