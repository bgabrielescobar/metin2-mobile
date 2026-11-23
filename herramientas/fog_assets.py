"""Original map fog and MapManager default quality, as portable bounded data."""
import hashlib,json,math,re,struct,subprocess
from pathlib import Path
from skybox_assets import PROJECT,GAME,MAPS,outdoor,block,sha
ROOT=PROJECT/'dependencias/niebla-android'
def parse_fog(text):
    text=block(text,'Group','Fog')
    def values(name,count,default):
        rows=re.findall(r'^\s*'+name+r'\s+([^\r\n]+)',text,re.M|re.I)
        if not rows:return default
        if len(rows)!=1:raise ValueError('Parámetro de niebla duplicado')
        out=list(map(float,rows[0].split()))
        if len(out)!=count or any(not math.isfinite(v) for v in out):raise ValueError('Valor de niebla inválido')
        return out
    color=values('Color',4,[.5,.5,.5,1])
    if any(not 0<=c<=1 for c in color):raise ValueError('Color de niebla fuera de límites')
    level=values('foglevel',1,None);near,=values('NearDistance',1,[12800]);far,=values('FarDistance',1,[17920])
    if not 0<=near<far<=1000000:raise ValueError('Distancias de niebla fuera de límites')
    mode=2;density=0
    if level is not None:
        level,=level
        if not level.is_integer() or not 0<=level<=255:raise ValueError('Nivel de niebla fuera de límites')
        if level:mode=1;density=level*.000006
    else:
        enable,=values('Enable',1,[1])
        if enable not in (0,1):raise ValueError('Enable de niebla inválido')
        if not enable:mode=0
    if mode!=1:near*=.75;far*=.75
    return b'M2FOG001'+struct.pack('<I6f',mode,*color[:3],density,near,far)
def files(root=ROOT):
    if root.is_symlink():raise ValueError('Dependencia de niebla enlazada')
    payload=(root/'manifest.json').read_bytes()
    if len(payload)>65536:raise ValueError('Manifiesto de niebla demasiado grande')
    m=json.loads(payload);wanted={n+'.m2fog' for n in MAPS}
    if m.get('format')!='m2fog-v1' or m.get('maps')!={n:n+'.m2fog' for n in MAPS}:raise ValueError('Catálogo de niebla incompatible')
    result=[(root/'manifest.json','manifest.json')];seen=set()
    for row in m.get('files',[]):
        n=row['file']
        if n not in wanted or n in seen:raise ValueError('Ruta de niebla inválida')
        p=root/n
        if p.is_symlink() or not p.is_file() or not p.resolve().is_relative_to(root.resolve()) or p.stat().st_size!=36 or row['bytes']!=36 or sha(p)!=row['sha256']:raise ValueError('Recurso de niebla modificado')
        result.append((p,n));seen.add(n)
    if seen!=wanted:raise ValueError('Recursos de niebla incompletos')
    return m,result
def package_fog(archive):
    m,entries=files()
    for p,n in entries:archive.write(p,'assets/fog/'+n)
    return dict(format=m['format'],maps=len(m['maps']),manifest_sha256=sha(ROOT/'manifest.json'),files=len(m['files']))
def generate():
    ROOT.mkdir(parents=True,exist_ok=True);inputs={};original=[];entries=[]
    def record(p):
        n=p.relative_to(GAME).as_posix();inputs[n]=dict(path=n,sha256=sha(p),bytes=p.stat().st_size)
    def original_pack(p,pack,entry):
        record(p);probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
        r=subprocess.run([str(probe),str(GAME/'client/pack'/pack),entry],check=True,capture_output=True,text=True,timeout=30)
        if json.loads(r.stdout)['resource_sha256']!=sha(p):raise ValueError('Niebla distinta del PCK original')
        original.append(dict(source=p.relative_to(GAME).as_posix(),pack=pack,entry=entry,sha256=sha(p)))
    for name in MAPS:
        stem=outdoor(name);setting=GAME/'client/assets'/stem/name/'setting.txt'
        original_pack(setting,stem+'.pck',name+'/setting.txt')
        env=re.findall(r'^\s*Environment\s+(\S+)',setting.read_text(encoding='utf-8-sig'),re.M)
        if len(env)!=1 or env[0].lower()!=name[-2:]+'.msenv':raise ValueError('Environment no coincide')
        p=GAME/'client/assets/ETC/ymir work/environment'/env[0].lower();original_pack(p,'ETC.pck','d:/ymir work/environment/'+env[0].lower())
        n=name+'.m2fog';(ROOT/n).write_bytes(parse_fog(p.read_text(encoding='utf-8-sig')));entries.append(dict(file=n,bytes=36,sha256=sha(ROOT/n)))
    for n in ('GameLib/MapUtil.cpp','GameLib/MapManager.cpp','UserInterface/PythonSystem.cpp'):record(GAME/'client-src/src'/n)
    record(Path(__file__))
    m=dict(format='m2fog-v1',maps={n:n+'.m2fog' for n in MAPS},files=entries,source_inputs=list(inputs.values()),original_pack_sources=original,source_assets_modified=False,
           quality_index=0,quality_source='PythonSystem.cpp default iFogLevel=0; MapManager.cpp indexed constants, regardless of its reversed prose comment',
           density_multiplier=.000006,coordinate='Positive camera-space forward distance, original vertex fog; sky and additive effects retain fog disabled')
    (ROOT/'manifest.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8');files();print('PASS niebla:',len(MAPS),'mapas,',len(original),'fuentes PCK originales')
if __name__=='__main__':generate()
