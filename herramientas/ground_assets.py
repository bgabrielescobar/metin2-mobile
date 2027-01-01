"""Original ground-item models, reusing the verified Android weapon conversion."""
import csv,hashlib,json,re,shutil,struct,subprocess
from pathlib import Path
PROJECT=Path(__file__).resolve().parents[1];GAME=PROJECT.parent
ROOT=PROJECT/'dependencias/drops-android'
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def canonical(value):
    value=value.lower().replace('\\','/')
    if value.startswith('d:/'):value=value[3:]
    if not value.startswith('ymir work/item/') or ':' in value or any(part in ('','.','..') for part in value.split('/')):
        raise ValueError('Ruta original de drop inválida: '+value)
    return value
def source(entry):
    base=(GAME/'client/assets/item').resolve();path=GAME/'client/assets/item'/entry
    if path.is_symlink() or not path.is_file() or not path.resolve().is_relative_to(base):raise ValueError('Recurso original de drop ausente: '+entry)
    return path
def files(root=ROOT):
    payload=(root/'manifest.json').read_bytes()
    if len(payload)>4*1024*1024:raise ValueError('Manifiesto de drops demasiado grande')
    manifest=json.loads(payload)
    if manifest.get('format')!='m2ground-items-v1' or manifest.get('source_assets_modified') is not False:raise ValueError('Catálogo de drops incompatible')
    models=manifest.get('models',{});items=manifest.get('items',[])
    if not 2<=len(models)<=256 or not 2<=len(items)<=20000:raise ValueError('Catálogo de drops fuera de límites')
    expected=set();vnums=set()
    for key,row in models.items():
        if not re.fullmatch('[a-f0-9]{16}',key) or row.get('file')!='models/'+key+'.m2model' or row.get('package') not in ('drops','weapons'):raise ValueError('Modelo de drop inválido')
        if row['package']=='drops':expected.add(row['file'])
    for row in items:
        if set(row)!={'vnum','model'} or type(row['vnum']) is not int or not 1<=row['vnum']<=0xffffffff or row['vnum'] in vnums or row['model'] not in models:raise ValueError('Objeto de drop inválido')
        vnums.add(row['vnum'])
    if 1 not in vnums or manifest.get('fallback') not in models:raise ValueError('Faltan Yang o el modelo de respaldo')
    for name,row in manifest.get('textures',{}).items():
        if not re.fullmatch('textures/'+row['sha256']+r'\.(dds|tga|png)',name):raise ValueError('Textura de drop inválida')
        expected.add(name)
    result=[(root/'manifest.json','manifest.json')];seen={'manifest.json'};total=len(payload)
    for row in manifest.get('files',[]):
        name=row.get('file')
        if name not in expected or name in seen:raise ValueError('Ruta de drop inválida')
        path=root/name
        if path.is_symlink() or not path.is_file() or not path.resolve().is_relative_to(root.resolve()) or path.stat().st_size!=row['bytes'] or not 1<=row['bytes']<=16*1024*1024 or sha(path)!=row['sha256']:raise ValueError('Recurso de drop modificado: '+name)
        seen.add(name);total+=row['bytes'];result.append((path,name))
    if seen-{'manifest.json'}!=expected or total>128*1024*1024:raise ValueError('Drops incompletos o fuera de presupuesto')
    return manifest,result
def package_ground_items(archive):
    manifest,entries=files()
    for path,name in entries:archive.write(path,'assets/drops/'+name)
    return dict(format=manifest['format'],models=len(manifest['models']),items=len(manifest['items']),files=len(entries),manifest_sha256=sha(ROOT/'manifest.json'))
def generate(output=None):
    output=Path(output) if output is not None else ROOT
    output.mkdir(parents=True,exist_ok=True);work=PROJECT/'build/ground-conversion39';work.mkdir(parents=True,exist_ok=True)
    exporter=PROJECT/'build/object-export28/Release/m2_object_export.exe'
    listing=GAME/'client/assets/locale/locale/common/item_list.txt'
    weapons_base=PROJECT/'dependencias/armas-android'
    if not (weapons_base/'manifest.json').is_file():
        from weapon_assets import root as weapon_root
        weapons_base=weapon_root()
    weapon_manifest_path=weapons_base/'manifest.json'
    weapons=json.loads(weapon_manifest_path.read_text(encoding='utf-8'))
    if weapons.get('format')!='m2weapons-v1':raise ValueError('Manifiesto de armas incompatible')
    weapon_models={canonical(row['source']):dict(file=row['file'],package='weapons',source=canonical(row['source'])) for row in weapons['models'].values()}
    inputs={}
    def record(path):
        name=path.relative_to(GAME).as_posix();inputs[name]=dict(path=name,bytes=path.stat().st_size,sha256=sha(path));return name
    for path in (listing,weapon_manifest_path,Path(__file__),PROJECT/'herramientas/object_converter28/object_export.cpp',PROJECT/'herramientas/object_converter28/CMakeLists.txt'):record(path)
    rows=list(csv.reader(listing.read_text(encoding='utf-8-sig').splitlines(),delimiter='\t'));models=dict(weapon_models);items=[];fallback_key=None;money_key=None
    references={1:'ymir work/item/etc/money.gr2'}
    for row in rows:
        if len(row)!=4 or not row[0].isdigit():continue
        vnum=int(row[0])
        if not 1<=vnum<=0xffffffff:raise ValueError('VNUM de drop inválido')
        try:entry=canonical(row[3])
        except ValueError:entry='ymir work/item/etc/item_bag.gr2'
        if vnum in references and references[vnum]!=entry:raise ValueError('VNUM de drop duplicado')
        references[vnum]=entry
    used_textures=set();unavailable=[]
    def convert(entry):
        key=hashlib.sha256(entry.encode()).hexdigest()[:16];mesh=source(entry);destination=work/(key+'.m2model');destination.unlink(missing_ok=True)
        result=subprocess.run([str(exporter),str(destination),str(mesh)],capture_output=True,text=True,timeout=60)
        if result.returncode:raise RuntimeError('Conversión original de drop falló: '+result.stderr.strip())
        record(mesh);payload=bytearray(destination.read_bytes());_,_,vertices,indices,materials,frames=struct.unpack_from('<8s5I',payload)
        offset=48+vertices*8+indices*4;tail=offset;remapped=bytearray(payload[:offset]);original_textures=[];model_textures=set()
        for _ in range(materials):
            first,count,size=struct.unpack_from('<3I',payload,tail);tail+=12;name=payload[tail:tail+size].decode();tail+=size
            texture=source(canonical(name));record(texture);suffix=texture.suffix.lower();digest=sha(texture)
            if suffix not in ('.dds','.tga','.png'):raise ValueError('Formato de textura de drop incompatible')
            target='textures/'+digest+suffix;target_path=output/target;target_path.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(texture,target_path)
            name_bytes=target.encode();remapped+=struct.pack('<3I',first,count,len(name_bytes))+name_bytes;original_textures.append(name);model_textures.add(target)
        remapped+=payload[tail:];target='models/'+key+'.m2model';(output/'models').mkdir(exist_ok=True);(output/target).write_bytes(remapped)
        models[entry]=dict(file=target,package='drops',source=entry,vertices=vertices,indices=indices,original_textures=original_textures);used_textures.update(model_textures)
    for vnum,entry in sorted(references.items()):
        if entry not in models:
            try:convert(entry)
            except ValueError:
                unavailable.append(dict(vnum=vnum,source=entry));entry='ymir work/item/etc/item_bag.gr2'
                if entry not in models:convert(entry)
        key=hashlib.sha256(entry.encode()).hexdigest()[:16];items.append(dict(vnum=vnum,model=key))
        if vnum==1:money_key=key
        if entry=='ymir work/item/etc/item_bag.gr2':fallback_key=key
    if not money_key or not fallback_key:raise ValueError('No se generaron los modelos obligatorios de drops')
    textures={name:dict(sha256=sha(output/name)) for name in sorted(used_textures)}
    wanted={row['file'] for row in models.values() if row['package']=='drops'}|set(textures)
    entries=[dict(file=name,bytes=(output/name).stat().st_size,sha256=sha(output/name)) for name in sorted(wanted)]
    for row in models.values():
        base=weapons_base if row['package']=='weapons' else output;payload=(base/row['file']).read_bytes()
        vertices,indices,materials=struct.unpack_from('<3I',payload,12);tail=48+vertices*8+indices*4
        for _ in range(materials):
            first,count,size=struct.unpack_from('<3I',payload,tail);tail+=12+size
        points=list(struct.iter_unpack('<6f',payload[tail:tail+vertices*24]));row['minimum']=[min(p[axis] for p in points) for axis in range(3)];row['maximum']=[max(p[axis] for p in points) for axis in range(3)]
    manifest=dict(format='m2ground-items-v1',source_assets_modified=False,converter_sha256=sha(exporter),fallback=fallback_key,money=money_key,unavailable_originals=unavailable,
                  items=items,models={hashlib.sha256(entry.encode()).hexdigest()[:16]:row for entry,row in sorted(models.items())},textures=textures,files=entries,
                  source_inputs=list(inputs.values()),pose='Original SDK reference pose, two identical samples; static ground rendering only',
                  behavior='Server ADD/DEL owns lifetime; terrain height plus original 10-unit drop offset; no pickup or balance changes')
    (output/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2)+'\n',encoding='utf-8');files(output)
    print('PASS drops:',len(models),'modelos,',len(items),'objetos,',len(entries),'archivos nuevos',flush=True)
if __name__=='__main__':generate()
