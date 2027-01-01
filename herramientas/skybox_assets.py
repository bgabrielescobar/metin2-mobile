"""Export exact city MSENV gradients/cloud parameters and original cloud TGA."""
import hashlib,json,math,re,struct,subprocess
from pathlib import Path
PROJECT=Path(__file__).resolve().parents[1];GAME=PROJECT.parent
ROOT=PROJECT/'dependencias/cielos-android'
MAPS=('metin2_map_a1','metin2_map_b1','metin2_map_c1','metin2_map_a3','metin2_map_b3','metin2_map_c3')

def outdoor(map_name):
    return 'Outdoor'+map_name[-2:].upper()

def cell_codes(map_name):
    height=4 if map_name.endswith('3') else 5
    return {f'{x:03d}{y:03d}' for x in range(4) for y in range(height)}

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def block(text,kind,name):
    found=re.findall(r'\b'+kind+r'\s+'+name+r'\s*\{([^{}]*)\}',text,re.I)
    if len(found)!=1:raise ValueError('Sección de cielo ausente o duplicada: '+name)
    return found[0]
def parse_environment(text,allow_region_cloud=False):
    # Lists are nested; locate the whole SkyBox group before its next group.
    match=re.search(r'Group\s+SkyBox\s*\{([\s\S]*?)\n\}\s*(?:Group|$)',text,re.I)
    if not match:raise ValueError('Falta SkyBox')
    text=match[1]
    def values(name,count):
        rows=re.findall(r'^\s*'+name+r'\s+([^\r\n]+)',text,re.M|re.I)
        if len(rows)!=1:raise ValueError('Parámetro ausente o duplicado: '+name)
        result=list(map(float,rows[0].split()))
        if len(result)!=count or not all(math.isfinite(v) for v in result):raise ValueError('Parámetro inválido: '+name)
        return result
    texture_mode=re.findall(r'^\s*bTextureRenderMode\s+(\d+)',text,re.M|re.I)
    textured=texture_mode==['1'] and allow_region_cloud
    if texture_mode and texture_mode!=['0'] and not textured:raise ValueError('Esta fase requiere cielo de color original')
    if textured:face_names(text)
    upper,=values('GradientLevelUpper',1);lower,=values('GradientLevelLower',1)
    if not upper.is_integer() or not lower.is_integer() or not 1<=upper<=16 or not 1<=lower<=16:raise ValueError('Bandas fuera de límites')
    gradient=list(map(float,block(text,'List','Gradient').split()));cloud=list(map(float,block(text,'List','CloudColor').split()))
    if len(gradient)!=8*(upper+lower) or len(cloud)!=8 or any(not math.isfinite(v) or not 0<=v<=1 for v in gradient+cloud):raise ValueError('Colores inválidos')
    scale=values('Scale',3);cloud_scale=values('CloudScale',2);height=values('CloudHeight',1);uv=values('CloudTextureScale',2);speed=values('CloudSpeed',2)
    if any(not 1<=v<=1000000 for v in scale+cloud_scale+height) or any(not .001<=v<=64 for v in uv) or any(not -1<=v<=1 for v in speed):raise ValueError('Escalas fuera de límites')
    names=re.findall(r'CloudTextureFileName\s+"([^"]+)"',text,re.I)
    if not allow_region_cloud and names!=['d:/ymir work/environment/clouds_zone01.tga']:raise ValueError('Textura original no compatible')
    return (b'M2SKY005' if textured else b'M2SKY001')+struct.pack('<II',int(upper),int(lower))+struct.pack('<'+'f'*(18+len(gradient)),*(scale+cloud_scale+height+uv+speed+cloud+gradient))
def face_names(text):
    # PC CSkyBox order. The four textured regions have an empty bottom face.
    names=[]
    for face in ('Front','Back','Left','Right','Top','Bottom'):
        rows=re.findall(r'^\s*'+face+r'FaceFileName[ \t]+"([^"\r\n]*)"[ \t]*$',text,re.M|re.I)
        if len(rows)!=1:raise ValueError('Cara de cielo ausente o duplicada')
        path=rows[0].replace('\\','/').lower()
        if face=='Bottom':
            if path:raise ValueError('El cielo necesita una sexta cara')
        else:
            if not re.fullmatch(r'd:/ymir work/environment/skybox/[a-z0-9_-]+\.dds',path):
                raise ValueError('Ruta de cielo no válida')
            names.append(path)
    if len(set(names))!=5:raise ValueError('Caras de cielo repetidas')
    return names

def files(root=ROOT):
    if root.is_symlink():raise ValueError('Dependencia de cielo enlazada')
    payload=(root/'manifest.json').read_bytes()
    if len(payload)>65536:raise ValueError('Manifiesto demasiado grande')
    m=json.loads(payload)
    if m.get('format')!='m2sky-v1' or set(m.get('maps',{}))!=set(MAPS) or m.get('cloud')!='clouds_zone01.tga':raise ValueError('Catálogo incompatible')
    wanted={n+'.m2sky' for n in MAPS}|{'clouds_zone01.tga'}
    if m['maps']!={n:n+'.m2sky' for n in MAPS}:raise ValueError('Mapas de cielo incompatibles')
    result=[(root/'manifest.json','manifest.json')];seen=set()
    for r in m.get('files',[]):
        name=r['file']
        if name not in wanted or name in seen:raise ValueError('Ruta de cielo inválida')
        p=root/name
        if p.is_symlink() or not p.is_file() or not p.resolve().is_relative_to(root.resolve()) or not 1<=p.stat().st_size<=1024*1024 or p.stat().st_size!=r['bytes'] or sha(p)!=r['sha256']:raise ValueError('Recurso de cielo modificado')
        result.append((p,name));seen.add(name)
    if seen!=wanted:raise ValueError('Recursos de cielo incompletos')
    return m,result
def package_skybox(archive):
    m,entries=files()
    for p,n in entries:archive.write(p,'assets/skybox/'+n)
    return dict(format=m['format'],maps=len(m['maps']),manifest_sha256=sha(ROOT/'manifest.json'),files=len(m['files']))
def generate():
    ROOT.mkdir(parents=True,exist_ok=True);inputs={};original=[];out=[]
    def record(p):
        n=p.relative_to(GAME).as_posix();inputs[n]=dict(path=n,bytes=p.stat().st_size,sha256=sha(p))
    def original_pack(source,pack,entry):
        record(source);probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
        result=subprocess.run([str(probe),str(GAME/'client/pack'/pack),entry],check=True,capture_output=True,text=True,timeout=30)
        if json.loads(result.stdout).get('resource_sha256')!=sha(source):raise ValueError('Recurso distinto del PCK original')
        original.append(dict(source=source.relative_to(GAME).as_posix(),pack=pack,entry=entry,sha256=sha(source)))
    def save(name,data):
        (ROOT/name).write_bytes(data);out.append(dict(file=name,bytes=len(data),sha256=hashlib.sha256(data).hexdigest()))
    for name in MAPS:
        stem=outdoor(name);setting=GAME/'client/assets'/stem/name/'setting.txt'
        original_pack(setting,stem+'.pck',name+'/setting.txt')
        env=re.findall(r'^\s*Environment\s+(\S+)',setting.read_text(encoding='utf-8-sig'),re.M)
        if len(env)!=1 or env[0].lower()!=name[-2:]+'.msenv':raise ValueError('Environment del mapa no coincide')
        source=GAME/'client/assets/ETC/ymir work/environment'/env[0].lower()
        original_pack(source,'ETC.pck','d:/ymir work/environment/'+env[0].lower())
        save(name+'.m2sky',parse_environment(source.read_text(encoding='utf-8-sig')))
    source=GAME/'client/assets/ETC/ymir work/environment/clouds_zone01.tga'
    original_pack(source,'ETC.pck','d:/ymir work/environment/clouds_zone01.tga');save('clouds_zone01.tga',source.read_bytes())
    for name in ('EterLib/SkyBox.cpp','GameLib/MapUtil.cpp','GameLib/MapOutdoor.cpp'):record(GAME/'client-src/src'/name)
    record(Path(__file__))
    m=dict(format='m2sky-v1',maps={n:n+'.m2sky' for n in MAPS},cloud='clouds_zone01.tga',files=out,source_inputs=list(inputs.values()),original_pack_sources=original,source_assets_modified=False,
           rendering='Original diffuse cube + scrolling cloud plane. Screen blend reproduces MODULATEINVALPHA_ADDCOLOR / ONE / INVSRCCOLOR. Projection adapts to mobile aspect/FOV; sky depth is pinned behind world geometry.')
    (ROOT/'manifest.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8');files()
    print('PASS cielo:',len(MAPS),'mapas,',len(original),'fuentes PCK,',len(out),'archivos originales/derivados')
if __name__=='__main__':generate()
