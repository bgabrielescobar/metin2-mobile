"""Shared original skeleton clips + static weighted armor meshes (H17)."""
import copy,hashlib,json,re,shutil,struct,subprocess,sys
from pathlib import Path
import armor_assets as old
PROJECT=old.PROJECT;GAME=old.GAME;sha=old.sha
sys.path.insert(0,str(PROJECT/'herramientas/model_converter7'))
from export_models import RACES,CLIPS,block,prop,canonical,disk_path
def root():
    for p in (PROJECT/'build/skin-assets-hito17',PROJECT/'dependencias/armaduras-esqueleticas'):
        if (p/'manifest.json').is_file():return p
    raise RuntimeError('Falta la dependencia armaduras-esqueleticas.')
def files(base):
    payload=(base/'manifest.json').read_bytes();m=json.loads(payload)
    if len(payload)>4*1024*1024 or m.get('format')!='m2armors-v2':raise ValueError('Formato esquelético incompatible.')
    if not isinstance(m.get('models'),dict) or not 1<=len(m['models'])<=256 or not isinstance(m.get('appearances'),list) or not 8<=len(m['appearances'])<=512 or not isinstance(m.get('items'),list) or not 1<=len(m['items'])<=20000 or not isinstance(m.get('textures'),dict):raise ValueError('Catálogo esquelético inválido.')
    expected=set();shapes=set();items=set()
    for key,row in m['models'].items():
        if not re.fullmatch('[a-f0-9]{16}',key) or type(row.get('race')) is not int or not 0<=row['race']<8 or row.get('file')!='models/'+key+'.m2skin' or row.get('clips')!={c:'race%d/%s.m2bones'%(row['race'],c) for c,_ in CLIPS}:raise ValueError('Modelo esquelético inválido.')
        if not isinstance(row.get('materials'),list) or not 1<=len(row['materials'])<=128 or not isinstance(row.get('cutouts'),list) or len(row['cutouts'])!=len(row['materials']) or any(type(v) is not bool for v in row['cutouts']):raise ValueError('Opacidad esquelética inválida.')
        expected.add(row['file']);expected.update(row['clips'].values())
    for name,r in m['textures'].items():
        if not old.valid_texture(name) or name.split('/')[1].split('.')[0]!=r.get('sha256'):raise ValueError('Textura esquelética inválida.')
        expected.add(name)
    for a in m['appearances']:
        r,s,k,skins=(a.get(n) for n in ('race','shape','model','skins'))
        if type(r) is not int or not 0<=r<8 or type(s) is not int or not 0<=s<=65535 or (r,s) in shapes or k not in m['models'] or m['models'][k]['race']!=r or not isinstance(skins,dict):raise ValueError('Apariencia esquelética inválida.')
        if set(skins)!=set(m['models'][k]['materials']) or any(not isinstance(n,str) or not n.startswith('ymir work/') or '..' in n or '\\' in n or ':' in n or t not in m['textures'] for n,t in skins.items()):raise ValueError('Material esquelético inválido.')
        shapes.add((r,s))
    if not all((r,0) in shapes for r in range(8)):raise ValueError('Faltan apariencias base esqueléticas.')
    for r in m['items']:
        if set(r)!={'vnum','shape'} or type(r['vnum']) is not int or not 1<=r['vnum']<=0xffffffff or r['vnum'] in items or type(r['shape']) is not int or not 0<=r['shape']<=65535:raise ValueError('Objeto esquelético inválido.')
        items.add(r['vnum'])
    if {r['file'] for r in m['files']}!=expected:raise ValueError('Dependencia esquelética incompleta.')
    result=[(base/'manifest.json','manifest.json')];seen=set()
    for row in m['files']:
        n=row['file']
        if not isinstance(n,str) or not re.fullmatch(r'(models/[a-f0-9]{16}\.m2skin|race[0-7]/(idle|walk|run)\.m2bones|textures/[a-f0-9]{64}\.(dds|tga|png))',n) or n in seen:raise ValueError('Ruta esquelética inválida.')
        p=base/n
        if p.is_symlink() or not p.is_file() or not p.resolve().is_relative_to(base.resolve()) or not 1<=row['bytes']<=32*1024*1024 or p.stat().st_size!=row['bytes'] or sha(p)!=row['sha256']:raise ValueError('Recurso esquelético modificado: '+n)
        seen.add(n);result.append((p,n))
    return m,result
def package_armors(archive):
    base=root();m,entries=files(base)
    for p,n in entries:archive.write(p,'assets/armors/'+n)
    return dict(format=m['format'],models=len(m['models']),appearances=len(m['appearances']),items=len(m['items']),files=len(entries),shared_clips=24,manifest_sha256=sha(base/'manifest.json'))
def generate():
    original=old.root();reference,_=old.files(original);output=PROJECT/'build/skin-assets-hito17';output.mkdir(exist_ok=True);work=PROJECT/'build/skin-conversion17';work.mkdir(exist_ok=True)
    exporter=PROJECT/'build/skin-export17/Release/m2_skin_export.exe';models=copy.deepcopy(reference['models']);tracks={};inputs={r['path']:r for r in reference['source_inputs']};sdk_error=0.0
    def record(p):
        n=p.relative_to(GAME).as_posix();inputs[n]=dict(path=n,bytes=p.stat().st_size,sha256=sha(p))
    for p in (Path(__file__),PROJECT/'herramientas/skin_converter17/skin_export.cpp',PROJECT/'herramientas/skin_converter17/CMakeLists.txt',PROJECT/'herramientas/model_converter7/export_models.py',GAME/'client-src/extern/include/granny.h',GAME/'client-src/extern/library/Granny/granny2_static.lib'):record(p)
    for key,row in models.items():
        race=row['race'];script,pack,job=RACES[race];base='ymir work/'+pack+'/'+job
        msm=GAME/'client/assets/root/msm'/(script+'.msm');text=msm.read_text(encoding='utf-8-sig')
        body=disk_path(canonical(prop(block(text,'ShapeData00'),'Model',prop(text,'BaseModelFileName')),base));hair=disk_path(canonical(prop(block(text,'HairData00'),'Model'),base));mesh=GAME/row['source']
        target=output/'models'/(key+'.m2skin');target.parent.mkdir(exist_ok=True);clips={}
        for clip,msa_name in CLIPS:
            msa=disk_path(base+'/general/'+msa_name+'.msa');motion=disk_path(canonical(prop(msa.read_text(encoding='utf-8-sig'),'MotionFileName'),base))
            for p in (msm,body,hair,mesh,msa,motion):record(p)
            dest=work/(key+'-'+clip+'.m2model');dest.unlink(missing_ok=True)
            p=subprocess.run([str(exporter),str(dest),str(body),str(motion),str(hair),'--body',str(mesh)],capture_output=True,text=True,timeout=60)
            if p.returncode:raise RuntimeError('Skin conversion failed: '+p.stderr.strip())
            current=dest.read_bytes();previous=(original/row['clips'][clip]).read_bytes()
            if current!=previous:
                _,_,v,n,materials,_=struct.unpack_from('<8s5I',current);at=48+v*8+n*4
                for _ in range(materials):length=struct.unpack_from('<I',current,at+8)[0];at+=12+length
                if len(current)!=len(previous) or current[:at]!=previous[:at]:raise ValueError('El conversor alteró la geometría original.')
                delta=max(abs(a-b) for a,b in zip(memoryview(current)[at:].cast('f'),memoryview(previous)[at:].cast('f')));sdk_error=max(sdk_error,delta)
                if delta>.002:raise ValueError('El SDK se alejó de las poses originales: '+key+'/'+clip)
            skin=dest.with_suffix('.m2skin');bones=dest.with_suffix('.m2bones')
            if clip=='idle':shutil.copyfile(skin,target)
            elif skin.read_bytes()!=target.read_bytes():raise ValueError('La malla estática cambia entre clips.')
            name='race%d/%s.m2bones'%(race,clip);shared=output/name;shared.parent.mkdir(exist_ok=True)
            if name not in tracks:shutil.copyfile(bones,shared);tracks[name]=sha(shared)
            elif sha(bones)!=tracks[name]:raise ValueError('Las armaduras no comparten las mismas poses del esqueleto.')
            clips[clip]=name
        row['clips']=clips;row['file']=target.relative_to(output).as_posix()
        print('Mallas compartidas: %d/%d'%(list(models).index(key)+1,len(models)),flush=True)
    for n in reference['textures']:
        p=output/n;p.parent.mkdir(exist_ok=True);shutil.copyfile(original/n,p)
    wanted=[r['file'] for r in models.values()]+list(tracks)+list(reference['textures']);entries=[dict(file=n,bytes=(output/n).stat().st_size,sha256=sha(output/n)) for n in sorted(wanted)]
    m=dict(format='m2armors-v2',source_assets_modified=False,conversion='Original SDK mesh weights + shared composite bone poses; CPU reconstruction once at load; no per-frame work',
        converter_sha256=sha(exporter),models=models,appearances=reference['appearances'],items=reference['items'],textures=reference['textures'],unavailable=reference['unavailable'],files=entries,source_inputs=list(inputs.values()),
        reference_manifest_sha256=sha(original/'manifest.json'),reference_bytes=sum(r['bytes'] for r in reference['files']),reference_sdk_geometry_match=True,reference_sdk_max_float_error=sdk_error)
    (output/'manifest.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8');files(output)
    print('PASS: %d mallas, %d clips compartidos, %d bytes frente a %d'%(len(models),len(tracks),sum(r['bytes'] for r in entries),m['reference_bytes']))
if __name__=='__main__':generate()
