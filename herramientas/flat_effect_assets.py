"""Export only the original stationary palbang_spin MSE subset and bone tracks."""
import json,math,re,shutil,struct,subprocess
from pathlib import Path
from weapon_assets import PROJECT,GAME,RACES,block,prop,canonical,disk_path,sha

ROOT=PROJECT/'dependencias/efectos-giro'
NAMES={'spin.m2effect','palbang_spin.dds','palbang_spin_round.dds','race0/footsteps.m2attach','race4/footsteps.m2attach'}

def groups(text,name):
    result=[]
    for m in re.finditer(r'\bGroup\s+'+re.escape(name)+r'\s*\{',text):
        start=m.end();depth=1;end=start
        while end<len(text) and depth:
            depth+=(text[end]=='{')-(text[end]=='}');end+=1
        if depth:raise ValueError('Unclosed MSE group')
        result.append(text[start:end-1])
    return result

def scalar(text,key):
    m=re.search(r'^\s*'+key+r'\s+(-?[0-9.]+)\s*$',text,re.M)
    if not m:raise ValueError('Missing MSE value '+key)
    value=float(m[1])
    if not math.isfinite(value):raise ValueError('Nonfinite MSE value')
    return value

def curve(text,key,*,min_time=0.,max_time=1.):
    content=list_body(text,key);rows=[]
    for line in content.splitlines():
        if not line.strip():continue
        row=list(map(float,line.split()))
        if len(row)!=2 or not all(math.isfinite(v) for v in row) or not min_time<=row[0]<=max_time or rows and row[0]<=rows[-1][0]:raise ValueError('Invalid MSE curve '+key)
        rows.append(row)
    if len(rows)>16:raise ValueError('MSE curve budget exceeded')
    return rows

def list_body(text,key):
    found=re.findall(r'\bList\s+'+re.escape(key)+r'\s*\{([^{}]*)\}',text)
    if len(found)!=1:raise ValueError('Missing or duplicate MSE list '+key)
    return found[0]

def constant(text,key,expected=None):
    rows=curve(text,key)
    if len(rows)!=1 or expected is not None and abs(rows[0][1]-expected)>1e-6:raise ValueError('Unsupported changing MSE '+key)
    return rows[0][1]

def convert(text,msa):
    event=block(msa,'Event01')
    if prop(event,'AttachingBoneName')!='Bip01 Footsteps' or prop(event,'EffectFileName').lower()!='d:/ymir work/pc/warrior/effect/palbang_spin.mse':raise ValueError('Unsupported MSA attachment')
    for key,value in [('MotionEventType',1),('IndependentFlag',0),('AttachingEnable',1),('FollowingEnable',1)]:
        if scalar(event,key)!=value:raise ValueError('Unsupported MSA effect flag')
    particles=groups(text,'Particle')
    if len(particles)!=2 or re.search(r'\bGroup\s+(Mesh|Light)\b',text):raise ValueError('Unsupported MSE elements')
    rows=[];binary=bytearray(struct.pack('<8sIIfI',b'M2FXFLAT',1,2,scalar(event,'StartingTime'),0))
    textures=['palbang_spin.dds','palbang_spin_round.dds']
    for index,g in enumerate(particles):
        emitter=block(g,'EmitterProperty');particle=block(g,'ParticleProperty')
        for key,value in [('CycleLoopEnable',0),('LoopCount',0),('EmitterShape',0),('EmitterAdvancedType',0),('EmitterEmitFromEdgeFlag',0)]:
            if scalar(emitter,key)!=value:raise ValueError('Unsupported MSE emitter')
        for key in ('EmittingSize','EmittingAngularVelocity','EmittingDirectionX','EmittingDirectionY','EmittingDirectionZ'):constant(emitter,'TimeEvent'+key,0)
        if not re.search(r'EmittingDirection\s+0\.0+\s+0\.0+\s+0\.0+',emitter):raise ValueError('Unsupported random velocity')
        constant(emitter,'TimeEventEmittingVelocity') # Multiplies the zero direction.
        for key,value in [('SrcBlendType',5),('DestBlendType',2),('ColorOperationType',4),('BillboardType',3),('RotationType',1),('RotationRandomStartingBegin',0),('RotationRandomStartingEnd',0),('AttachEnable',1),('StretchEnable',0),('TexAniType',0)]:
            if scalar(particle,key)!=value:raise ValueError('Unsupported MSE particle '+key)
        if curve(particle,'TimeEventGravity') or curve(particle,'TimeEventAirResistance'):raise ValueError('Unsupported particle forces')
        if re.findall(r'"([^"\n]+)"',list_body(particle,'TextureFiles'))!=[textures[index]]:raise ValueError('Unsupported MSE texture')
        position=list_body(g,'TimeEventPosition').split()
        if len(position)!=5 or position[:2]!=['0.000000','"MOVING_TYPE_DIRECT"'] or list(map(float,position[2:4]))!=[0,0]:raise ValueError('Unsupported changing position')
        values=[scalar(g,'StartTime'),scalar(emitter,'CycleLength'),constant(emitter,'TimeEventEmissionCountPerSecond'),constant(emitter,'TimeEventLifeTime'),constant(emitter,'TimeEventSizeX'),constant(emitter,'TimeEventSizeY'),float(position[4]),constant(particle,'TimeEventRotation'),*[constant(particle,'TimeEventColor'+c) for c in ('Red','Green','Blue')],0]
        curves=[curve(particle,'TimeEvent'+key) for key in ('ScaleX','ScaleY','Alpha')]
        if not all(curves):raise ValueError('Missing visual curve')
        count=int(scalar(emitter,'MaxEmissionCount'))
        binary.extend(struct.pack('<II12fIII',count,index,*values,*map(len,curves)))
        for c in curves:
            for pair in c:binary.extend(struct.pack('<2f',*pair))
        rows.append(dict(texture=textures[index],maximum=count,start=values[0],cycle=values[1],rate=values[2],life=values[3],z=values[6],rotation=values[7],curves=curves))
    return bytes(binary),dict(event=scalar(event,'StartingTime'),bone='Bip01 Footsteps',emitters=rows)

def files(base=ROOT):
    m=json.loads((base/'manifest.json').read_bytes());entries=[];seen=set()
    if m.get('format')!='m2flatfx-v1' or m.get('source_assets_modified') is not False:raise ValueError('Invalid effect manifest')
    for row in m.get('files',[]):
        n=row['file'];p=base/n
        if n not in NAMES or n in seen or p.is_symlink() or not p.resolve().is_relative_to(base.resolve()) or not p.is_file() or not 0<row['bytes']<=4*1024*1024 or p.stat().st_size!=row['bytes'] or sha(p)!=row['sha256']:raise ValueError('Changed effect asset')
        entries.append((p,n));seen.add(n)
    if seen!=NAMES:raise ValueError('Incomplete effect assets')
    return m,[(base/'manifest.json','manifest.json'),*entries]

def package_flat_effects(archive):
    m,entries=files()
    for p,n in entries:archive.write(p,'assets/effects/'+n)
    return dict(format=m['format'],files=len(entries),manifest_sha256=sha(ROOT/'manifest.json'))

def generate():
    ROOT.mkdir(parents=True,exist_ok=True);inputs={}
    def record(p):
        n=p.relative_to(GAME).as_posix();inputs[n]=dict(path=n,bytes=p.stat().st_size,sha256=sha(p))
    source=disk_path('ymir work/pc/warrior/effect/palbang_spin.mse');msa=disk_path('ymir work/pc/warrior/skill/palbang.msa')
    raw,info=convert(source.read_text(encoding='utf-8-sig'),msa.read_text(encoding='utf-8-sig'))
    (ROOT/'spin.m2effect').write_bytes(raw)
    for p in (source,msa,Path(__file__).resolve(),PROJECT/'compartido/src/FlatEffect.cpp'):record(p)
    for name in ('palbang_spin.dds','palbang_spin_round.dds'):
        p=source.parent/name;record(p);shutil.copyfile(p,ROOT/name)
    work=PROJECT/'build/effect-conversion24';work.mkdir(exist_ok=True)
    converter=PROJECT/'build/weapon-export15/Release/m2_weapon_export.exe';record(converter)
    sample=GAME/'client/assets/item/ymir work/item/weapon/00010.gr2';record(sample)
    attachments={}
    for race in (0,4):
        script,pack,job=RACES[race];base='ymir work/'+pack+'/'+job
        msm=GAME/'client/assets/root/msm'/(script+'.msm');t=msm.read_text(encoding='utf-8-sig')
        body=disk_path(canonical(prop(block(t,'ShapeData00'),'Model',prop(t,'BaseModelFileName')),base));motion=disk_path(base+'/skill/palbang.gr2')
        own_msa=disk_path(base+'/skill/palbang.msa');_,other=convert(source.read_text(encoding='utf-8-sig'),own_msa.read_text(encoding='utf-8-sig'))
        if other!=info:raise ValueError('Male/female effect events differ')
        for p in (msm,body,motion,own_msa):record(p)
        out=work/('race%d.m2model'%race)
        r=subprocess.run([str(converter),str(out),str(body),str(motion),'--attach',str(sample),info['bone']],capture_output=True,text=True,timeout=90)
        target=ROOT/('race%d'%race);target.mkdir(exist_ok=True)
        if r.returncode:
            if r.stderr.strip()!='Model export failed: Original attachment bone not found':raise RuntimeError(r.stderr)
            # ActorInstanceAttach uses the actor matrix when this named bone
            # is absent. Preserve that original fallback, not another bone.
            timing=PROJECT/'dependencias/giros-android'/('race%d'%race)/'palbang.m2bones';record(timing)
            header=timing.read_bytes()[:32];frames=struct.unpack_from('<I',header,12)[0];fps,duration=struct.unpack_from('<2f',header,20)
            identity=struct.pack('<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
            (target/'footsteps.m2attach').write_bytes(struct.pack('<8sIIIffI',b'M2ATTACH',1,frames,1,fps,duration,0)+identity*frames)
            attachments[str(race)]='original-actor-matrix-fallback-bone-absent'
        else:
            shutil.copyfile(out.with_suffix('.m2attach'),target/'footsteps.m2attach');attachments[str(race)]='original-bone-track'
    for name in ('ParticleSystemInstance.cpp','ParticleInstance.cpp','Type.h','ParticleProperty.h'):record(GAME/'client-src/src/EffectLib'/name)
    for p in (GAME/'client-src/src/GameLib/ActorInstanceAttach.cpp',Path(__file__).parent/'weapon_converter15/weapon_export.cpp'):record(p)
    m=dict(format='m2flatfx-v1',source_assets_modified=False,scope='Original palbang_spin attached point/lying emitters only; sword MSE not ported',effect=info,attachments=attachments,source_inputs=list(inputs.values()),files=[dict(file=n,bytes=(ROOT/n).stat().st_size,sha256=sha(ROOT/n)) for n in sorted(NAMES)])
    (ROOT/'manifest.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8');files()
    print(json.dumps(dict(success=True,files=len(NAMES),emitters=len(info['emitters']),bytes=sum(r['bytes'] for r in m['files']))))
if __name__=='__main__':generate()
