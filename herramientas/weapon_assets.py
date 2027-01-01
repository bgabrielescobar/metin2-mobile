"""Offline original weapon geometry and hand tracks; Android needs no Granny."""
import ast,csv,hashlib,json,re,shutil,struct,subprocess,sys
from pathlib import Path
PROJECT=Path(__file__).resolve().parents[1];GAME=PROJECT.parent
sys.path.insert(0,str(PROJECT/'herramientas/model_converter7'))
from export_models import RACES,CLIPS,block,prop,canonical,disk_path
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def root():
    for p in (PROJECT/'build/weapon-assets-hito15',PROJECT/'dependencias/armas-android'):
        if (p/'manifest.json').is_file():return p
    raise RuntimeError('Falta armas-android; extrae la dependencia o ejecuta weapon_assets.py.')
def files(base):
    payload=(base/'manifest.json').read_bytes();m=json.loads(payload)
    if len(payload)>4*1024*1024 or m.get('format')!='m2weapons-v1' or len(m.get('tracks',[]))!=8:raise ValueError('Manifiesto de armas incompatible.')
    if not isinstance(m.get('models'),dict) or not 1<=len(m['models'])<=512 or not isinstance(m.get('items'),list) or not 1<=len(m['items'])<=20000:raise ValueError('Catálogo de armas inválido.')
    expected=set();vnums=set()
    for key,row in m['models'].items():
        if not re.fullmatch('[a-f0-9]{16}',key) or row.get('file')!='models/'+key+'.m2model':raise ValueError('Modelo de arma inválido.')
        expected.add(row['file'])
    for row in m['items']:
        if set(row)!={'vnum','model','hands'} or type(row['vnum']) is not int or not 1<=row['vnum']<=0xffffffff or row['vnum'] in vnums or row['model'] not in m['models'] or type(row['hands']) is not int or row['hands'] not in (1,2,3):raise ValueError('Objeto de arma inválido.')
        vnums.add(row['vnum'])
    if {r.get('race') for r in m['tracks']}!=set(range(8)):raise ValueError('Razas de arma incompletas.')
    for name,row in m['textures'].items():
        if not re.fullmatch('textures/'+row['sha256']+r'\.(dds|tga|png)',name):raise ValueError('Textura de arma incompatible.')
        expected.add(name)
    expected.update('race%d/%s.m2attach'%(race,clip) for race in range(8) for clip,_ in CLIPS)
    result=[(base/'manifest.json','manifest.json')];seen={'manifest.json'}
    for row in m['files']:
        name=row['file']
        if not isinstance(name,str) or not re.fullmatch(r'(?:models/[a-f0-9]{16}\.m2model|race[0-7]/(?:idle|walk|run)\.m2attach|textures/[a-f0-9]{64}\.(?:dds|tga|png))',name) or name in seen:raise ValueError('Ruta de arma inválida.')
        p=base/name
        if p.is_symlink() or not p.is_file() or not p.resolve().is_relative_to(base.resolve()) or p.stat().st_size!=row['bytes'] or row['bytes']>16*1024*1024 or sha(p)!=row['sha256']:raise ValueError('Arma modificada: '+name)
        seen.add(name);result.append((p,name))
    if seen-{'manifest.json'}!=expected:raise ValueError('Dependencia de armas incompleta.')
    return m,result
def package_weapons(archive):
    base=root();m,entries=files(base)
    for p,name in entries:archive.write(p,'assets/weapons/'+name)
    return dict(format=m['format'],models=len(m['models']),items=len(m['items']),tracks=24,files=len(entries),manifest_sha256=sha(base/'manifest.json'))
def attachment_bones(text):
    """Read literal native hand registrations without executing the PC script."""
    if len(text)>2*1024*1024:raise ValueError('Configuración de personajes demasiado grande.')
    try:tree=ast.parse(text)
    except (SyntaxError,ValueError) as error:raise ValueError('Configuración de personajes no analizable.') from error
    result={}
    def registration(node):
        return isinstance(node,ast.Call) and isinstance(node.func,ast.Attribute) and isinstance(node.func.value,ast.Name) and node.func.value.id=='chrmgr' and node.func.attr=='RegisterAttachingBoneName'
    for job,label in (('warrior','Warrior'),('assassin','Assassin'),('sura','Sura'),('shaman','Shaman')):
        functions=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name=='__LoadGame'+label+'Ex']
        if len(functions)!=1:raise ValueError('Función de configuración ausente o duplicada: '+job)
        function=functions[0];calls=[n.value for n in function.body if isinstance(n,ast.Expr) and registration(n.value)]
        if len(calls)!=sum(registration(n) for n in ast.walk(function)):raise ValueError('Registro condicional o anidado de arma: '+job)
        parts={}
        for call in calls:
            if len(call.args)!=2 or call.keywords:raise ValueError('Registro de arma no literal.')
            part,bone=call.args
            if not isinstance(part,ast.Attribute) or not isinstance(part.value,ast.Name) or part.value.id!='chr' or part.attr not in ('PART_WEAPON','PART_WEAPON_LEFT') or not isinstance(bone,ast.Constant) or not isinstance(bone.value,str) or not re.fullmatch('[A-Za-z0-9_]{1,64}',bone.value) or part.attr in parts:raise ValueError('Hueso de arma inválido o duplicado.')
            parts[part.attr]=bone.value
        order=('PART_WEAPON','PART_WEAPON_LEFT') if job in ('assassin','shaman') else ('PART_WEAPON',)
        if set(parts)!=set(order):raise ValueError('Faltan vínculos de arma: '+job)
        result[job]=[parts[p] for p in order]
    return result

def generate(output=None,work=None):
    output=Path(output) if output is not None else PROJECT/'build/weapon-assets-hito15';output.mkdir(parents=True,exist_ok=True)
    work=Path(work) if work is not None else PROJECT/'build/weapon-conversion15';work.mkdir(parents=True,exist_ok=True)
    exporter=PROJECT/'build/weapon-export15/Release/m2_weapon_export.exe'
    proto=GAME/'server/share/conf/item_proto.txt';listing=GAME/'client/assets/locale/locale/common/item_list.txt';settings=GAME/'client/assets/root/playersettingmodule.py'
    bones=attachment_bones(settings.read_text(encoding='utf-8-sig'))
    types={};labels=['WEAPON_SWORD','WEAPON_DAGGER','WEAPON_BOW','WEAPON_TWO_HANDED','WEAPON_BELL','WEAPON_FAN']
    for r in list(csv.reader(proto.read_text(encoding='utf-8-sig').splitlines(),delimiter='\t'))[1:]:
        if len(r)<4 or r[2]!='ITEM_WEAPON' or r[3] not in labels:continue
        ends=list(map(int,r[0].split('~')))
        for v in range(ends[0],ends[-1]+1):types[v]=labels.index(r[3])
    candidates={};items=[];unavailable=[]
    for r in csv.reader(listing.read_text(encoding='utf-8-sig').splitlines(),delimiter='\t'):
        if len(r)!=4 or not r[0].isdigit() or int(r[0]) not in types or r[1]!='WEAPON':continue
        entry=canonical(r[3]);key=hashlib.sha256(entry.encode()).hexdigest()[:16];candidates[key]=entry
        items.append(dict(vnum=int(r[0]),model=key,hands=3 if types[int(r[0])]==1 else 2 if types[int(r[0])]==2 else 1))
    textures={};models={};records={};inputs={}
    def record(path):
        rel=path.relative_to(GAME).as_posix();value=dict(path=rel,bytes=path.stat().st_size,sha256=sha(path));inputs[rel]=value;return value
    for p in (proto,listing,settings,Path(__file__),PROJECT/'herramientas/weapon_converter15/weapon_export.cpp'):record(p)
    def convert(dest,body,motion,attachments):
        command=[str(exporter),str(dest),str(body),str(motion)]
        for mesh,bone in attachments:command+=['--attach',str(mesh),bone]
        result=subprocess.run(command,capture_output=True,text=True,timeout=60)
        if result.returncode:raise RuntimeError('Original weapon conversion failed: '+result.stderr.strip())
        for p in (body,motion,*[p for p,_ in attachments]):record(p)
    def source(entry):
        p=GAME/'client/assets/item'/entry
        if not p.is_file() or p.is_symlink() or not p.resolve().is_relative_to((GAME/'client/assets/item').resolve()):raise ValueError('Modelo original de arma no disponible.')
        return p
    sample=source('ymir work/item/weapon/00010.gr2');body0=motion0=None
    tracks=[]
    for race,(script,pack,job) in enumerate(RACES):
        msm=GAME/'client/assets/root/msm'/(script+'.msm');text=msm.read_text(encoding='utf-8-sig');base='ymir work/'+pack+'/'+job
        body=disk_path(canonical(prop(block(text,'ShapeData00'),'Model',prop(text,'BaseModelFileName')),base));record(msm)
        names=bones[job]
        for clip,msa_name in CLIPS:
            msa=disk_path(base+'/general/'+msa_name+'.msa');record(msa);motion=disk_path(canonical(prop(msa.read_text(encoding='utf-8-sig'),'MotionFileName'),base))
            dest=work/('race%d-%s.m2model'%(race,clip));dest.unlink(missing_ok=True)
            convert(dest,body,motion,[(sample,bone) for bone in names])
            target=output/('race%d/%s.m2attach'%(race,clip));target.parent.mkdir(exist_ok=True);shutil.copyfile(dest.with_suffix('.m2attach'),target)
            if race==0 and clip=='idle':body0,motion0=body,motion
        tracks.append(dict(race=race,bones=names))
    for index,(key,entry) in enumerate(sorted(candidates.items())):
        try:mesh=source(entry)
        except ValueError:unavailable.append(dict(model=key,source=entry,reason='original_source_missing'));continue
        dest=work/(key+'.m2model');dest.unlink(missing_ok=True);convert(dest,body0,motion0,[(mesh,bones['warrior'][0])])
        payload=bytearray(dest.with_suffix('.static.m2model').read_bytes())
        # Replace original texture names with immutable, exact-byte assets.
        _,_,v,n,materials,frames=struct.unpack_from('<8s5I',payload);offset=48+v*8+n*4;tail=offset
        remapped=bytearray(payload[:offset]);original_textures=[]
        for _ in range(materials):
            first,count,size=struct.unpack_from('<3I',payload,tail);tail+=12;name=payload[tail:tail+size].decode();tail+=size
            texture=source(name);record(texture);suffix=texture.suffix.lower();digest=sha(texture);target='textures/'+digest+suffix
            if suffix not in ('.dds','.tga','.png'):raise ValueError('Formato de textura no compatible.')
            target_path=output/target;target_path.parent.mkdir(exist_ok=True);shutil.copyfile(texture,target_path);textures[target]=dict(source=name,sha256=digest)
            name_bytes=target.encode();remapped+=struct.pack('<3I',first,count,len(name_bytes))+name_bytes;original_textures.append(name)
        remapped+=payload[tail:];target='models/'+key+'.m2model';(output/'models').mkdir(exist_ok=True);(output/target).write_bytes(remapped)
        models[key]=dict(file=target,source=entry,vertices=v,indices=n,original_textures=original_textures)
        if index%25==0:print('Armas originales: %d/%d'%(index+1,len(candidates)),flush=True)
    items=[r for r in items if r['model'] in models]
    wanted=[r['file'] for r in models.values()]+list(textures)+['race%d/%s.m2attach'%(race,clip) for race in range(8) for clip,_ in CLIPS]
    entries=[dict(file=name,bytes=(output/name).stat().st_size,sha256=sha(output/name)) for name in sorted(wanted)]
    m=dict(format='m2weapons-v1',source_assets_modified=False,attachment_sampling='Original equip bones, GrannyGetWorldPose4x4; same 15 FPS/duration as body clips',
        converter_sha256=sha(exporter),items=items,models=models,tracks=tracks,textures=textures,files=entries,source_inputs=list(inputs.values()),unavailable=unavailable)
    (output/'manifest.json').write_text(json.dumps(m,ensure_ascii=False,indent=2)+'\n',encoding='utf-8');files(output)
    print('PASS armas:',len(models),'modelos,',len(items),'objetos, 24 trayectorias originales')
if __name__=='__main__':generate()
