"""Audit every original WTR, padded height map, texture and APK water byte."""
import json,subprocess,zipfile
from water_assets import ROOT,PROJECT,GAME,files,counts,sha

def main():
    m,entries=files();probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
    for row in m['source_inputs']:
        if sha(GAME/row['path'])!=row['sha256']:raise RuntimeError('Fuente de agua modificada: '+row['path'])
    texture_bytes=0
    for row in m['original_pack_sources']:
        out=subprocess.run([str(probe),str(GAME/'client/pack'/row['pack']),row['entry']],capture_output=True,text=True,check=True,timeout=30);r=json.loads(out.stdout)
        if r['resource_sha256']!=row['sha256']:raise RuntimeError('Agua distinta del PCK original')
        if row['entry'].endswith('.dds'):
            if not r.get('image') or r.get('width')!=256 or r.get('height')!=256:raise RuntimeError('Fotograma de agua incompatible')
            texture_bytes+=sum((256>>i)**2*4 for i in range(9))
    if texture_bytes!=10485720:raise RuntimeError('Texturas de agua incompletas')
    test=PROJECT/'build/windows/compartido/Release/m2_water_geometry_test.exe'
    output=subprocess.run([str(test),str(ROOT)],capture_output=True,text=True,check=True,timeout=60).stdout;observed={}
    for line in output.splitlines():
        if line.startswith('metin2_map_'):
            name,*values=line.split();observed[name]={k:int(v) for k,v in (s.split('=') for s in values)}
    maps={};expected=set()
    for name,row in m['maps'].items():
        totals=dict(vertices=0,patches=0,wet_quads=0,dry_quads=0)
        for code,cell in row['cells'].items():
            key=name+'/'+code;expected.add(key);want=counts((ROOT/cell['water']).read_bytes(),(ROOT/cell['height']).read_bytes())
            if observed.get(key)!=want or any(cell[k]!=want[k] for k in want):raise RuntimeError('Orilla o geometría original distinta: '+key)
            for k,v in want.items():totals[k]+=v
        windows=[]
        for code in row['cells']:
            x,y=int(code[:3]),int(code[3:]);vertices=sum(c['vertices'] for n,c in row['cells'].items() if abs(int(n[:3])-x)<=1 and abs(int(n[3:])-y)<=1);windows.append(vertices*16)
        if max(windows)+texture_bytes>32*1024*1024:raise RuntimeError('Ventana de agua fuera de presupuesto')
        maps[name]=dict(cells=len(row['cells']),**totals,maximum_window_geometry_bytes=max(windows),texture_bytes=texture_bytes)
    if set(observed)!=expected or 'fixtures=60' not in output:raise RuntimeError('Celdas de agua incompletas')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    with zipfile.ZipFile(apk) as z:
        if {n for n in z.namelist() if n.startswith('assets/world-water/')}!={'assets/world-water/'+n for p,n in entries}:raise RuntimeError('Agua incompleta en APK')
        for p,n in entries:
            if z.read('assets/world-water/'+n)!=p.read_bytes():raise RuntimeError('Agua distinta en APK')
    report=dict(success=True,apk_sha256=sha(apk),manifest_sha256=sha(ROOT/'manifest.json'),files=len(entries),frames=30,cells=len(expected),original_pack_sources=len(m['original_pack_sources']),all_textures_decoded=True,all_cell_geometry_verified=True,source_assets_modified=False,maps=maps)
    (PROJECT/'build/resultado-recursos-agua.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report))
if __name__=='__main__':main()
