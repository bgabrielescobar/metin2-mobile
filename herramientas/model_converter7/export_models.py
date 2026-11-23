"""Build portable idle/walk/run models from the original PC SDK/assets."""
from __future__ import annotations
import argparse
from datetime import datetime,timezone
import hashlib,json,re,statistics,struct,subprocess
from pathlib import Path

PROJECT=Path(__file__).resolve().parents[2]
GAME=PROJECT.parent
RACES=(('warrior_m','pc','warrior'),('assassin_w','pc','assassin'),('sura_m','pc','sura'),('shaman_w','pc','shaman'),
       ('warrior_w','pc2','warrior'),('assassin_m','pc2','assassin'),('sura_w','pc2','sura'),('shaman_m','pc2','shaman'))
CLIPS=(('idle','wait'),('walk','walk'),('run','run'))

def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def canonical(path,base=''):
    path=path.replace('\\','/').lower()
    if path.startswith('d:/'):path=path[3:]
    if not path.startswith('ymir work/'):
        path=base.rstrip('/')+'/'+path
    if not path.startswith('ymir work/') or any(part in ('','.','..') for part in path.split('/')) or ':' in path:
        raise RuntimeError('Unsafe original asset path')
    return path

def disk_path(entry):
    parts=entry.split('/')
    if len(parts)<4 or parts[1] not in ('pc','pc2'):raise RuntimeError('Expected original player asset')
    value=GAME/'client/assets'/parts[1]/entry
    if not value.is_file():raise RuntimeError('Missing original asset: '+entry)
    return value

def prop(text,name,default=None):
    match=re.search(r'^\s*'+re.escape(name)+r'\s+"([^"\r\n]+)"',text,re.MULTILINE)
    if match:return match.group(1)
    if default is not None:return default
    raise RuntimeError('Missing original script property: '+name)

def block(text,name):
    match=re.search(r'\bGroup\s+'+re.escape(name)+r'\s*\{',text)
    if not match:raise RuntimeError('Missing original script group: '+name)
    start=match.end();end=start;depth=1
    while depth and end<len(text):
        if text[end]=='{':depth+=1
        elif text[end]=='}':depth-=1
        end+=1
    if depth:raise RuntimeError('Unterminated original script group')
    return text[start:end-1]

def relative(path):return path.relative_to(GAME).as_posix()

def motion_properties(text):
    duration=re.search(r'^\s*MotionDuration\s+([\d.]+)\s*$',text,re.MULTILINE)
    accumulation=re.search(r'^\s*Accumulation\s+([\d.+-]+)\s+([\d.+-]+)\s+([\d.+-]+)\s*$',text,re.MULTILINE)
    return dict(msa_duration=float(duration.group(1)) if duration else None,
        msa_accumulation=[float(value) for value in accumulation.groups()] if accumulation else None)

def sampled_geometry(path):
    """Audit topology and common translation without changing SDK pose bytes."""
    data=path.read_bytes()
    magic,version,vertices,indices,materials,frames=struct.unpack_from('<8s5I',data)
    if magic!=b'M2MODEL\0' or version!=1:raise RuntimeError('Unexpected portable model header')
    offset=48+vertices*8+indices*4
    for _ in range(materials):
        _,_,size=struct.unpack_from('<3I',data,offset);offset+=12+size
    if len(data)!=offset+vertices*frames*24:raise RuntimeError('Incomplete sampled geometry')
    first=[value[:3] for value in struct.iter_unpack('<6f',data[offset:offset+vertices*24])]
    shifts={};maximum_centroid=[0.0]*3;maximum_median=[0.0]*3
    for frame in range(1,frames):
        start=offset+frame*vertices*24
        pose=list(struct.iter_unpack('<6f',data[start:start+vertices*24]))
        deltas=[[value[axis]-original[axis] for value,original in zip(pose,first)] for axis in range(3)]
        shift=dict(centroid=[sum(values)/vertices for values in deltas],median=[statistics.median(values) for values in deltas])
        for axis in range(3):
            maximum_centroid[axis]=max(maximum_centroid[axis],abs(shift['centroid'][axis]))
            maximum_median[axis]=max(maximum_median[axis],abs(shift['median'][axis]))
        if frame==frames//2:shifts['half']=shift
        if frame==frames-1:shifts['last']=shift
    return dict(topology_sha256=hashlib.sha256(data[48:offset]).hexdigest(),
        sampled_translation=shifts,max_abs_centroid_delta=maximum_centroid,max_abs_median_delta=maximum_median,world_displacement_applied=False,
        sampling='GrannySampleModelAnimationsAccelerated; no GrannyUpdateModelMatrix')

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exporter',type=Path,default=PROJECT/'build/model-export7/Release/m2_model_export.exe')
    parser.add_argument('--output',type=Path,default=PROJECT/'build/model-assets-hito08')
    parser.add_argument('--race',type=int,action='append',choices=range(8))
    args=parser.parse_args()
    if not args.exporter.is_file():raise RuntimeError('Compile model_converter7 first')
    args.output.mkdir(parents=True,exist_ok=True)
    sdk=GAME/'client-src/extern/library/Granny/granny2_static.lib'
    header=GAME/'client-src/extern/include/granny.h'
    source=Path(__file__).with_name('model_export.cpp')
    report=dict(format='m2model-v1',created_utc=datetime.now(timezone.utc).isoformat(),
        source_assets_modified=False,poses='Actual Granny SDK sampled idle/walk/run; no synthetic motion',fps=15,
        animations=[name for name,_ in CLIPS],
        converter=dict(source=relative(source),source_sha256=digest(source),executable_sha256=digest(args.exporter),
                       sdk_library=relative(sdk),sdk_library_sha256=digest(sdk),sdk_header_sha256=digest(header),
                       wrapper=relative(Path(__file__)),wrapper_sha256=digest(Path(__file__))),models=[])
    for race in sorted(set(args.race if args.race is not None else range(8))):
        script_name,pack,job=RACES[race];msm=GAME/'client/assets/root/msm'/(script_name+'.msm')
        text=msm.read_text(encoding='utf-8-sig');base='ymir work/'+pack+'/'+job
        shape=block(text,'ShapeData00');hair=block(text,'HairData00')
        body_entry=canonical(prop(shape,'Model',prop(text,'BaseModelFileName')),base)
        hair_entry=canonical(prop(hair,'Model'),base)
        remaps=[]
        for group in (shape,hair):
            original=prop(group,'SourceSkin','');target=prop(group,'TargetSkin','')
            if original and target:remaps.append((canonical(original,base),canonical(target,base)))
        body=disk_path(body_entry);hair_model=disk_path(hair_entry);animations={}
        for clip,msa_name in CLIPS:
            # Each motion must resolve its real MSA and GR2. Never substitute idle.
            msa=disk_path(base+'/general/'+msa_name+'.msa');msa_text=msa.read_text(encoding='utf-8-sig')
            motion=disk_path(canonical(prop(msa_text,'MotionFileName'),base))
            output=args.output/('race'+str(race))/(clip+'.m2model');output.parent.mkdir(exist_ok=True)
            if output.exists():output.unlink() # Exact generated output only; originals are never replaced.
            command=[str(args.exporter),str(output),str(body),str(motion),str(hair_model)]
            for original,target in remaps:command+=['--skin',original+'='+target]
            completed=subprocess.run(command,capture_output=True,text=True,timeout=60)
            if completed.returncode:raise RuntimeError('Original '+clip+' conversion failed for race '+str(race)+': '+completed.stderr.strip())
            details=json.loads(output.with_suffix('.m2model.json').read_text());geometry=sampled_geometry(output)
            if animations and geometry['topology_sha256']!=animations['idle']['topology_sha256']:
                raise RuntimeError('Animation topology differs from idle for race '+str(race))
            textures=[]
            for entry in sorted({item['texture'] for item in details['materials']}):
                texture=disk_path(entry)
                textures.append(dict(entry='d:/'+entry,pack='PC.pck' if '/pc/' in entry else 'pc2.pck',
                    source=relative(texture),bytes=texture.stat().st_size,sha256=digest(texture)))
            inputs=[msm,msa,body,motion,hair_model]+[GAME/row['source'] for row in textures]
            details['source_model']=relative(body);details['source_animation']=relative(motion)
            for row in details['materials']:row['source_model']=relative(Path(row['source_model']))
            details.update(race=race,clip=clip,appearance='base shape0 and hair0',source_script=relative(msm),
                source_msa=relative(msa),motion=motion_properties(msa_text),geometry=geometry,
                skin_remaps=[dict(source=a,target=b) for a,b in remaps],textures=textures,
                source_inputs=[dict(path=relative(path),bytes=path.stat().st_size,sha256=digest(path)) for path in dict.fromkeys(inputs)])
            output.with_suffix('.m2model.json').write_text(json.dumps(details,indent=2)+'\n',encoding='utf-8')
            animations[clip]=dict(file=output.relative_to(args.output).as_posix(),
                sha256=digest(output),bytes=output.stat().st_size,metadata=output.with_suffix('.m2model.json').relative_to(args.output).as_posix(),
                metadata_sha256=digest(output.with_suffix('.m2model.json')),vertices=details['vertices'],indices=details['indices'],
                frames=details['frames'],duration=details['duration'],animation_max_delta=details['animation_max_delta'],
                topology_sha256=geometry['topology_sha256'],textures=textures)
            print('PASS race%d %s: %d vertices, %d frames, duration %.6f, real delta %.5f'%(race,clip,details['vertices'],details['frames'],details['duration'],details['animation_max_delta']),flush=True)
        # Legacy readers continue loading idle through the existing top-level fields.
        report['models'].append(dict(race=race,**animations['idle'],animations=animations))
    (args.output/'manifest.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print('OK '+str(args.output/'manifest.json'))

if __name__=='__main__':main()
