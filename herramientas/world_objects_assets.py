"""Original PRB/AreaData static buildings, SDK reference meshes and textures."""
import argparse,hashlib,json,math,re,shutil,struct,subprocess
from pathlib import Path
from skybox_assets import PROJECT,GAME,MAPS,outdoor,sha
ROOT=PROJECT/'dependencias/objetos-mundo'
def canonical(n):
    n=n.lower().replace('\\','/')
    if n.startswith('d:/'):n=n[3:]
    if not n.startswith('ymir work/zone/') or any(v in ('','.','..') for v in n.split('/')) or ':' in n:raise ValueError('Ruta original de objeto inválida: '+n)
    return n
def angles(text):
    def atoi(s):
        m=re.match(r'\s*[+-]?\d+',s);return int(m[0]) if m else 0
    if '#' not in text:return [0,0,atoi(text)]
    a=text.index('#');b=text.index('#',a+1)
    return [atoi(text[:a-1]),atoi(text[a+1:b]),atoi(text[b+1:])]
def placements(text,properties,cell,unavailable=()):
    if not text.lstrip().startswith('AreaDataFile'):raise ValueError('Cabecera de objetos inválida')
    found=re.findall(r'Start\s+Object(\d+)\s+([\s\S]*?)End\s+Object',text,re.I)
    if len(found)>8192 or len({i for i,_ in found})!=len(found):raise ValueError('Registros de área inválidos')
    out=[];skipped=0;missing=set()
    for _,body in found:
        words=body.split()
        if len(words)<4:raise ValueError('Objeto truncado')
        xyz=list(map(float,words[:3]));crc=int(words[3]);rotation=angles(words[4]) if len(words)>4 else [0,0,0]
        bias=float(words[5]) if len(words)>5 else 0
        if not 0<crc<=0xffffffff or any(not math.isfinite(v) or abs(v)>1000000 for v in xyz+[bias]) or any(abs(v)>36000 for v in rotation):raise ValueError('Objeto fuera de límites')
        if crc not in properties:
            skipped+=1
            if str(crc) in unavailable:missing.add(str(crc))
            continue
        xyz[2]+=bias
        out.append((crc,*cell,*xyz,*rotation))
    return out,skipped,missing
def scene_bytes(rows):
    if len(rows)>8192:raise ValueError('Demasiados objetos del mapa')
    return b'M2OBJ001'+struct.pack('<I',len(rows))+b''.join(struct.pack('<IHH6f',*r) for r in rows)
def files(root=ROOT):
    if root.is_symlink():raise ValueError('Dependencia de objetos enlazada')
    payload=(root/'manifest.json').read_bytes()
    if len(payload)>4*1024*1024:raise ValueError('Manifiesto de objetos demasiado grande')
    m=json.loads(payload)
    if m.get('format')!='m2world-objects-v1' or set(m.get('maps',{}))!=set(MAPS):raise ValueError('Catálogo de objetos incompatible')
    wanted=set();models=m.get('models',{})
    if not 1<=len(models)<=512:raise ValueError('Modelos de objetos fuera de límites')
    for crc,row in models.items():
        if not re.fullmatch(r'[1-9]\d{0,9}',crc) or int(crc)>0xffffffff or row['file']!='models/'+crc+'.m2model' or not isinstance(row.get('blend'),list) or not 1<=len(row['blend'])<=128 or any(type(v) is not bool for v in row['blend']):raise ValueError('Modelo de objeto inválido')
        wanted.add(row['file'])
    for name,row in m['maps'].items():
        if row['file']!=name+'.m2objects' or not 1<=row['count']<=8192:raise ValueError('Escena de objetos inválida')
        if not row['models'] or not set(map(str,row['models']))<=set(models):raise ValueError('Escena sin modelos')
        wanted.add(row['file'])
    for n in m.get('textures',[]):canonical(n);wanted.add(n)
    seen=set();result=[(root/'manifest.json','manifest.json')];total=0
    for row in m.get('files',[]):
        n=row['file']
        if n not in wanted or n in seen:raise ValueError('Ruta de objetos inválida')
        p=root/n
        if p.is_symlink() or not p.is_file() or not p.resolve().is_relative_to(root.resolve()) or p.stat().st_size!=row['bytes'] or not 1<=row['bytes']<=16*1024*1024 or sha(p)!=row['sha256']:raise ValueError('Recurso de objeto modificado: '+n)
        total+=row['bytes'];seen.add(n);result.append((p,n))
    if seen!=wanted or total>256*1024*1024:raise ValueError('Objetos incompletos o fuera de presupuesto')
    return m,result
def package_world_objects(archive):
    m,entries=files()
    for p,n in entries:archive.write(p,'assets/world-objects/'+n)
    return dict(format=m['format'],models=len(m['models']),maps=len(m['maps']),manifest_sha256=sha(ROOT/'manifest.json'),bytes=sum(p.stat().st_size for p,n in entries))
def generate():
    ROOT.mkdir(parents=True,exist_ok=True);properties={};unavailable={};referencedMissing=set();inputs={};sources={};scenes={};used=set();textures=set();output=set()
    exporter=PROJECT/'build/object-export28/Release/m2_object_export.exe';probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
    def record(p):
        n=p.relative_to(GAME).as_posix();inputs[n]=dict(path=n,bytes=p.stat().st_size,sha256=sha(p));return n
    def original(p,pack,entry):
        n=record(p)
        if n in sources:return
        r=subprocess.run([str(probe),str(GAME/'client/pack'/pack),entry],check=True,capture_output=True,text=True,timeout=30)
        if json.loads(r.stdout)['resource_sha256']!=sha(p):raise ValueError('Objeto distinto del PCK: '+entry)
        sources[n]=dict(source=n,pack=pack,entry=entry,sha256=sha(p))
    base=GAME/'client/assets/Property'
    for p in sorted(base.rglob('*.prb')):
        text=p.read_bytes().decode('latin1');lines=text.splitlines()
        if len(lines)<2 or not lines[1].strip().isdigit():continue
        match=re.search(r'(?im)^buildingfile\s+"([^"]+)"',text)
        if not match:continue
        crc=int(lines[1]);entry=match[1].lower().replace('\\','/')
        if crc in properties and properties[crc][1]!=entry:raise ValueError('CRC de propiedad ambiguo')
        properties.setdefault(crc,(p,entry))
    for crc,(p,entry) in list(properties.items()):
        try:resolved=canonical(entry)
        except ValueError:continue  # Unused properties outside this catalog are harmless.
        if not (GAME/'client/assets/Zone'/resolved).is_file():
            unavailable[str(crc)]=dict(property=p.relative_to(GAME).as_posix(),reference=entry)
            del properties[crc]
    for name in MAPS:
        stem=outdoor(name);base=GAME/'client/assets'/stem/name;rows=[];skipped=0
        for p in sorted(base.glob('*/areadata.txt')):
            if not re.fullmatch(r'\d{6}',p.parent.name):raise ValueError('Celda de objetos inválida')
            original(p,stem+'.pck',p.relative_to(base.parent).as_posix());cell=(int(p.parent.name[:3]),int(p.parent.name[3:]))
            batch,other,missing=placements(p.read_text(encoding='utf-8-sig'),properties,cell,unavailable);rows+=batch;skipped+=other;referencedMissing.update(missing)
        for row in rows:used.add(row[0])
        n=name+'.m2objects';(ROOT/n).write_bytes(scene_bytes(rows));output.add(n)
        scenes[name]=dict(file=n,count=len(rows),models=sorted({r[0] for r in rows}),unsupported_property_instances=skipped)
    unavailable={k:v for k,v in unavailable.items() if k in referencedMissing}
    for row in unavailable.values():
        p=GAME/row['property'];original(p,'Property.pck',p.relative_to(GAME/'client/assets/Property').as_posix())
    models={}
    for index,crc in enumerate(sorted(used)):
        prop,entry=properties[crc];entry=canonical(entry);original(prop,'Property.pck',prop.relative_to(GAME/'client/assets/Property').as_posix())
        source=GAME/'client/assets/Zone'/entry
        if not source.is_file():raise ValueError('Falta el modelo original '+entry)
        original(source,'Zone.pck','d:/'+entry);name='models/'+str(crc)+'.m2model';dest=ROOT/name;dest.parent.mkdir(exist_ok=True)
        r=subprocess.run([str(exporter),str(dest),str(source)],check=True,capture_output=True,text=True,timeout=30)
        meta=json.loads(dest.with_suffix('.m2model.json').read_bytes());models[str(crc)]=dict(file=name,source=entry,source_models=meta['source_models'],source_animations=meta['source_animations'],vertices=meta['vertices'],indices=meta['indices'],blend=[v['blend'] for v in meta['materials']]);output.add(name)
        for row in meta['materials']:
            tex=canonical(row['texture']);p=GAME/'client/assets/Zone'/tex
            if not p.is_file():raise ValueError('Falta textura original '+tex)
            original(p,'Zone.pck','d:/'+tex)
            target=ROOT/tex;target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(p,target);textures.add(tex);output.add(tex)
        if index%25==0:print('Objetos originales:',index+1,'/',len(used),flush=True)
    for p in (Path(__file__),Path(__file__).with_name('object_converter28')/'object_export.cpp',Path(__file__).with_name('object_converter28')/'CMakeLists.txt',Path(__file__).with_name('model_converter7')/'model_export.cpp',GAME/'client-src/extern/library/Granny/granny2_static.lib',GAME/'client-src/extern/include/granny.h',GAME/'client-src/src/GameLib/Area.cpp',GAME/'client-src/src/EterLib/GrpObjectInstance.cpp',GAME/'client-src/src/EterGrnLib/ModelInstanceUpdate.cpp',GAME/'client-src/src/EterGrnLib/Material.cpp'):record(p)
    m=dict(format='m2world-objects-v1',maps=scenes,models=models,textures=sorted(textures),files=[dict(file=n,bytes=(ROOT/n).stat().st_size,sha256=sha(ROOT/n)) for n in sorted(output)],source_inputs=list(inputs.values()),original_pack_sources=list(sources.values()),source_assets_modified=False,exporter_sha256=sha(exporter),unavailable_original_properties=unavailable,
           pose='Original SDK reference pose, all models/mesh bindings; identical compatibility samples, static renderer uses only the first. Source animations are inventoried, not played.',
           limits=['Building PRB references only; trees, effects and ambience excluded','Existing terrain navigation remains; detailed object collisions, walkable structure heights and occlusion-aware actor picking pending'])
    (ROOT/'manifest.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8');files();print('PASS objetos:',len(models),'modelos,',len(textures),'texturas,',sum(v['count'] for v in scenes.values()),'instancias',flush=True)
if __name__=='__main__':generate()
