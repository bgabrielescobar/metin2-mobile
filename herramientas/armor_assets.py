"""Original armor meshes, shared poses and MSM skins; no conversion at runtime."""
import csv,hashlib,json,re,shutil,struct,subprocess,sys
from pathlib import Path
PROJECT=Path(__file__).resolve().parents[1];GAME=PROJECT.parent
sys.path.insert(0,str(PROJECT/'herramientas/model_converter7'))
from export_models import RACES,CLIPS,block,prop,canonical,disk_path
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def root():
    for p in (PROJECT/'build/armor-assets-hito16',PROJECT/'dependencias/armaduras-android'):
        if (p/'manifest.json').is_file():return p
    raise RuntimeError('Falta la dependencia armaduras-android.')
def valid_texture(s):return isinstance(s,str) and re.fullmatch(r'textures/[a-f0-9]{64}\.(dds|tga|png)',s)
def files(base):
    payload=(base/'manifest.json').read_bytes();m=json.loads(payload)
    if len(payload)>4*1024*1024 or m.get('format')!='m2armors-v1':raise ValueError('Formato de armaduras inválido.')
    models=m.get('models');items=m.get('items');appearances=m.get('appearances');textures=m.get('textures')
    if not isinstance(models,dict) or not 1<=len(models)<=256 or not isinstance(items,list) or not 1<=len(items)<=20000 or not isinstance(appearances,list) or not 8<=len(appearances)<=512 or not isinstance(textures,dict):raise ValueError('Catálogo de armaduras inválido.')
    expected=set();seen_items=set();seen_shapes=set()
    for key,row in models.items():
        if not re.fullmatch('[a-f0-9]{16}',key) or type(row.get('race')) is not int or not 0<=row['race']<8 or row.get('clips')!={c:'models/'+key+'/'+c+'.m2model' for c,_ in CLIPS}:raise ValueError('Geometría de armadura inválida.')
        expected.update(row['clips'].values())
        if not isinstance(row.get('cutouts'),list) or len(row['cutouts'])!=len(row['materials']) or any(type(b) is not bool for b in row['cutouts']):raise ValueError('Opacidad de material inválida.')
    for name,r in textures.items():
        if not valid_texture(name) or name.split('/')[1].split('.')[0]!=r.get('sha256'):raise ValueError('Textura de armadura inválida.')
        expected.add(name)
    for row in appearances:
        race,shape,key,skins=(row.get(k) for k in ('race','shape','model','skins'))
        if type(race) is not int or not 0<=race<8 or type(shape) is not int or not 0<=shape<=65535 or (race,shape) in seen_shapes or key not in models or models[key]['race']!=race or not isinstance(skins,dict) or not skins or len(skins)>128:raise ValueError('Apariencia duplicada o inválida.')
        if set(skins)!=set(models[key]['materials']) or any(not isinstance(s,str) or not s.startswith('ymir work/') or '..' in s or ':' in s or '\\' in s or t not in textures for s,t in skins.items()):raise ValueError('Material de apariencia inválido.')
        seen_shapes.add((race,shape))
    if not all((r,0) in seen_shapes for r in range(8)):raise ValueError('Faltan apariencias base.')
    for row in items:
        if set(row)!={'vnum','shape'} or type(row['vnum']) is not int or not 1<=row['vnum']<=0xffffffff or row['vnum'] in seen_items or type(row['shape']) is not int or not 0<=row['shape']<=65535:raise ValueError('Objeto de armadura inválido.')
        seen_items.add(row['vnum'])
    result=[(base/'manifest.json','manifest.json')];seen=set()
    if {r['file'] for r in m['files']}!=expected:raise ValueError('Dependencia de armaduras incompleta.')
    for row in m['files']:
        name=row['file']
        if not isinstance(name,str) or not re.fullmatch(r'(models/[a-f0-9]{16}/(idle|walk|run)\.m2model|textures/[a-f0-9]{64}\.(dds|tga|png))',name) or name in seen:raise ValueError('Ruta de armadura inválida.')
        p=base/name
        if p.is_symlink() or not p.is_file() or not p.resolve().is_relative_to(base.resolve()) or not 1<=row['bytes']<=64*1024*1024 or p.stat().st_size!=row['bytes'] or sha(p)!=row['sha256']:raise ValueError('Armadura modificada: '+name)
        seen.add(name);result.append((p,name))
    if seen!=expected:raise ValueError('Dependencia de armaduras incompleta.')
    return m,result
def package_armors(archive):
    base=root();m,entries=files(base)
    for p,name in entries:archive.write(p,'assets/armors/'+name)
    return dict(format=m['format'],models=len(m['models']),appearances=len(m['appearances']),items=len(m['items']),files=len(entries),manifest_sha256=sha(base/'manifest.json'))
def material_names(payload):
    magic,version,v,n,count,frames=struct.unpack_from('<8s5I',payload)
    if magic!=b'M2MODEL\0' or version!=1:raise ValueError('Modelo incompatible.')
    offset=48+v*8+n*4;names=[]
    for _ in range(count):
        first,amount,length=struct.unpack_from('<3I',payload,offset);offset+=12
        names.append(payload[offset:offset+length].decode());offset+=length
    return names
def generate():
    output=PROJECT/'build/armor-assets-hito16';output.mkdir(exist_ok=True)
    exporter=PROJECT/'build/armor-export16/Release/m2_armor_export.exe'
    proto=GAME/'server/share/conf/item_proto.txt';inputs={};models={};appearances=[];textures={};unavailable=[];items=[]
    def record(p):
        rel=p.relative_to(GAME).as_posix();inputs[rel]=dict(path=rel,bytes=p.stat().st_size,sha256=sha(p))
    for p in (proto,Path(__file__),PROJECT/'herramientas/armor_converter16/armor_export.cpp'):record(p)
    for r in list(csv.reader(proto.read_text(encoding='utf-8-sig').splitlines(),delimiter='\t'))[1:]:
        if len(r)<28 or r[2:4]!=['ITEM_ARMOR','ARMOR_BODY']:continue
        limits=list(map(int,r[0].split('~')))
        for v in range(limits[0],limits[-1]+1):items.append(dict(vnum=v,shape=int(r[27])))
    # Wolf/polymorph shapes 100..103 are not wearable body appearances.
    wanted={0,1}|{r['shape'] for r in items if r['shape']<100 or r['shape']==201}
    for race,(script,pack,job) in enumerate(RACES):
        msm=GAME/'client/assets/root/msm'/(script+'.msm');text=msm.read_text(encoding='utf-8-sig');record(msm)
        base='ymir work/'+pack+'/'+job;body=disk_path(canonical(prop(block(text,'ShapeData00'),'Model',prop(text,'BaseModelFileName')),base))
        hair=block(text,'HairData00');hair_model=disk_path(canonical(prop(hair,'Model'),base));record(body);record(hair_model)
        shapes={}
        for name in re.findall(r'Group\s+(ShapeData\d+)',text):
            g=block(text,name);index=int(re.search(r'ShapeIndex\s+(\d+)',g).group(1))
            if index in wanted:
                if index in shapes:raise ValueError('ShapeIndex duplicado en MSM.')
                shapes[index]=g
        for shape in sorted(wanted):
            if shape not in shapes:unavailable.append(dict(race=race,shape=shape,reason='original_shape_missing'));continue
            g=shapes[shape];folder=canonical(prop(g,'SpecialPath',base).rstrip('/\\'))
            try:mesh=disk_path(canonical(prop(g,'Model',prop(text,'BaseModelFileName')),folder))
            except RuntimeError:unavailable.append(dict(race=race,shape=shape,reason='original_model_missing'));continue
            record(mesh);key=hashlib.sha256((str(race)+':'+mesh.relative_to(GAME).as_posix()).encode()).hexdigest()[:16]
            if key not in models:
                clips={};names=None;cutouts=None
                for clip,msa_name in CLIPS:
                    msa=disk_path(base+'/general/'+msa_name+'.msa');motion=disk_path(canonical(prop(msa.read_text(encoding='utf-8-sig'),'MotionFileName'),base));record(msa);record(motion)
                    dest=output/'models'/key/(clip+'.m2model');dest.parent.mkdir(parents=True,exist_ok=True);dest.unlink(missing_ok=True)
                    p=subprocess.run([str(exporter),str(dest),str(body),str(motion),str(hair_model),'--body',str(mesh)],capture_output=True,text=True,timeout=60)
                    if p.returncode:raise RuntimeError('Armor conversion failed: '+p.stderr.strip())
                    current=material_names(dest.read_bytes())
                    flags=[r['cutout'] for r in json.loads(dest.with_suffix('.m2model.json').read_bytes())['materials']]
                    if cutouts is not None and cutouts!=flags:raise ValueError('La opacidad cambia entre clips.')
                    cutouts=flags
                    if names is not None and names!=current:raise ValueError('Los materiales cambian entre clips.')
                    names=current;clips[clip]=dest.relative_to(output).as_posix();dest.with_suffix('.m2model.json').unlink(missing_ok=True)
                models[key]=dict(race=race,source=mesh.relative_to(GAME).as_posix(),clips=clips,materials=names,cutouts=cutouts)
                print('Armaduras: raza %d, geometrías %d'%(race,len(models)),flush=True)
            remaps={}
            for group,skin_base in ((g,folder),(hair,base)):
                for suffix in ('','2','3','4'):
                    source=prop(group,'SourceSkin'+suffix,'');target=prop(group,'TargetSkin'+suffix,'')
                    if source and target:remaps[canonical(source,skin_base)]=canonical(target,skin_base)
            skins={};missing=False
            for name in models[key]['materials']:
                entry=remaps.get(name,name)
                try:texture=disk_path(entry)
                except RuntimeError:missing=True;break
                record(texture);digest=sha(texture);target='textures/'+digest+texture.suffix.lower()
                if not valid_texture(target):raise ValueError('Formato de textura incompatible.')
                dest=output/target;dest.parent.mkdir(exist_ok=True);shutil.copyfile(texture,dest);textures[target]=dict(sha256=digest,source=texture.relative_to(GAME).as_posix());skins[name]=target
            if missing:unavailable.append(dict(race=race,shape=shape,reason='original_texture_missing'));continue
            appearances.append(dict(race=race,shape=shape,model=key,skins=skins))
    # Omit converted meshes/textures not referenced by an available appearance.
    models={k:r for k,r in models.items() if any(a['model']==k for a in appearances)}
    textures={k:r for k,r in textures.items() if any(k in a['skins'].values() for a in appearances)}
    wanted_files=[p for r in models.values() for p in r['clips'].values()]+list(textures)
    entries=[dict(file=n,bytes=(output/n).stat().st_size,sha256=sha(output/n)) for n in sorted(wanted_files)]
    m=dict(format='m2armors-v1',source_assets_modified=False,skeleton='Original base skeleton; armor and hair mesh bindings; same original 15 FPS idle/walk/run',converter_sha256=sha(exporter),items=items,models=models,appearances=appearances,textures=textures,files=entries,source_inputs=list(inputs.values()),unavailable=unavailable)
    (output/'manifest.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8');files(output)
    print('PASS armaduras:',len(models),'geometrías,',len(appearances),'apariencias,',len(items),'objetos;',sum(r['bytes'] for r in entries),'bytes')
if __name__=='__main__':generate()
