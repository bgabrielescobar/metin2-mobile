"""Original WTR/height resources and the thirty native 70-ms water textures."""
import json,math,re,shutil,struct,subprocess
from pathlib import Path
from skybox_assets import PROJECT,GAME,MAPS,outdoor,cell_codes,sha
ROOT=PROJECT/'dependencias/agua-mundo'

def inspect_water(data):
    if not 16391<=len(data)<=17411 or struct.unpack_from('<3H',data)!=(5426,128,128):raise ValueError('WTR incompatible')
    n=data[6];rest=len(data)-16391
    if rest not in (n*2,n*4):raise ValueError('Alturas WTR truncadas o sobrantes')
    heights=struct.unpack_from('<'+('H' if n and rest==n*2 else 'i')*n,data,16391)
    if any(v<-1 or v>2000000 for v in heights) or any(v!=255 and v>=n for v in data[7:16391]):raise ValueError('Capa WTR inválida')
    return data[7:16391],heights

def counts(water,height):
    ids,levels=inspect_water(water)
    if len(height)!=131*131*2:raise ValueError('Mapa de alturas inválido')
    h=struct.unpack('<17161H',height);wet=dry=0;patches=set()
    for y in range(128):
        for x in range(128):
            layer=ids[y*128+x]
            if layer==255 or levels[layer]==-1:continue
            wet+=1;at=(y+1)*131+x+1
            if max(levels[layer]-h[i] for i in (at,at+1,at+131,at+132))<2:dry+=1
            else:patches.add((x//16,y//16))
    return dict(wet_quads=wet,dry_quads=dry,vertices=(wet-dry)*6,patches=len(patches))

def files(root=ROOT):
    if root.is_symlink():raise ValueError('Dependencia de agua enlazada')
    raw=(root/'manifest.json').read_bytes()
    if len(raw)>2*1024*1024:raise ValueError('Catálogo de agua demasiado grande')
    m=json.loads(raw)
    if m.get('format')!='m2water-v1' or set(m.get('maps',{}))!=set(MAPS) or m.get('frame_ms')!=70 or m.get('opaque_depth')!=400 or m.get('uv_scale')!=1/800 or m.get('frames')!=['frames/%02d.dds'%i for i in range(1,31)]:raise ValueError('Catálogo de agua incompatible')
    wanted=set(m['frames'])
    for name,maprow in m['maps'].items():
        if not 0<maprow['height_scale']<=100 or maprow['fog_split']!=maprow['view_radius']*200*.75 or set(maprow['cells'])!=cell_codes(name):raise ValueError('Mapa de agua incompatible')
        for code,row in maprow['cells'].items():
            if not re.fullmatch('[0-9]{6}',code) or int(code[:3])>=64 or int(code[3:])>=64 or row['water']!='cells/'+name+'/'+code+'.wtr' or row['height']!='cells/'+name+'/'+code+'.height':raise ValueError('Celda de agua inválida')
            wanted.update((row['water'],row['height']))
    seen=set();out=[(root/'manifest.json','manifest.json')];size=0
    for row in m.get('files',[]):
        n=row['file'];p=root/n
        if n not in wanted or n in seen or p.is_symlink() or not p.is_file() or not p.resolve().is_relative_to(root.resolve()) or p.stat().st_size!=row['bytes'] or not 1<=row['bytes']<=1024*1024 or sha(p)!=row['sha256']:raise ValueError('Recurso de agua modificado: '+n)
        size+=row['bytes'];seen.add(n);out.append((p,n))
    if seen!=wanted or size>32*1024*1024:raise ValueError('Agua incompleta o fuera de presupuesto')
    return m,out

def package_water(archive):
    m,entries=files()
    for p,n in entries:archive.write(p,'assets/world-water/'+n)
    return dict(format=m['format'],manifest_sha256=sha(ROOT/'manifest.json'),frames=30,cells=sum(len(r['cells']) for r in m['maps'].values()),bytes=sum(p.stat().st_size for p,n in entries))

def bank_fixture():
    """Find a dry walkable shore using original attributes, away from props."""
    import world_objects_assets as objects
    import tree_assets as trees
    positions=[]
    for root in (objects.ROOT,trees.ROOT):
        b=(root/'metin2_map_a1.m2objects').read_bytes()
        for i in range(struct.unpack_from('<I',b,8)[0]):
            x,y=struct.unpack_from('<2f',b,12+i*32+8);positions.append((x,-y))
    base=GAME/'client/assets/OutdoorA1/metin2_map_a1';candidates=[]
    for p in sorted(base.glob('*/water.wtr')):
        cx,cy=int(p.parent.name[:3]),int(p.parent.name[3:]);ids,levels=inspect_water(p.read_bytes());h=struct.unpack('<17161H',(p.parent/'height.raw').read_bytes());attr=(p.parent/'attr.atr').read_bytes()[6:]
        for y in range(3,125,2):
            for x in range(3,125,2):
                layer=ids[y*128+x]
                if layer==255 or levels[layer]<0:continue
                level=levels[layer];at=(y+1)*131+x+1
                if level-h[at]<80:continue
                for dx,dy in ((3,0),(-3,0),(0,3),(0,-3)):
                    bx,by=x+dx,y+dy;bank=(by+1)*131+bx+1;shore=[h[i] for i in (bank,bank+1,bank+131,bank+132)]
                    if min(shore)<level+20 or max(shore)>level+320 or attr[(by*2+1)*256+bx*2+1]&1:continue
                    px,py=cx*25600+bx*200+100,cy*25600+by*200+100
                    if min((px-a)**2+(py-b)**2 for a,b in positions)<1800**2:continue
                    candidates.append((abs(px-67800)+abs(py-57100),px,py,cx*25600+x*200+100,cy*25600+y*200+100,level*.5))
    if not candidates:raise ValueError('No hay una orilla segura para la prueba QA')
    _,x,y,wx,wy,z=min(candidates)
    return dict(x=x+409600,y=y+896000,map_index=1,expected_kind='water',suffix='water',water_x=wx,water_y=wy,water_z=z)

def generate():
    ROOT.mkdir(parents=True,exist_ok=True);sources={};inputs={};output=set();maps={};probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
    def record(p):
        n=p.resolve().relative_to(GAME).as_posix();inputs[n]=dict(path=n,sha256=sha(p));return n
    def original(p,pack,entry):
        n=record(p)
        if n in sources:return
        r=subprocess.run([str(probe),str(GAME/'client/pack'/pack),entry],capture_output=True,text=True,check=True,timeout=30)
        if json.loads(r.stdout)['resource_sha256']!=sha(p):raise ValueError('Agua distinta del PCK: '+entry)
        sources[n]=dict(path=n,pack=pack,entry=entry,sha256=sha(p))
    def copy(p,n):
        dest=ROOT/n;dest.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(p,dest);output.add(n)
    frames=[]
    for i in range(1,31):
        n='frames/%02d.dds'%i;p=GAME/'client/assets/ETC/ymir work/special/water'/('%02d.dds'%i);original(p,'ETC.pck','d:/ymir work/special/water/%02d.dds'%i);copy(p,n);frames.append(n)
    for name in MAPS:
        stem=outdoor(name);base=GAME/'client/assets'/stem/name;original(base/'setting.txt',stem+'.pck',name+'/setting.txt');text=(base/'setting.txt').read_text();scale=float(re.search(r'HeightScale\s+(\S+)',text)[1]);radius=int(re.search(r'ViewRadius\s+(\d+)',text)[1]);cells={}
        for p in sorted(base.glob('*/water.wtr')):
            code=p.parent.name
            if not re.fullmatch('[0-9]{6}',code):raise ValueError('Celda original inválida')
            row=dict(water='cells/'+name+'/'+code+'.wtr',height='cells/'+name+'/'+code+'.height',**counts(p.read_bytes(),p.with_name('height.raw').read_bytes()))
            for src,n in ((p,row['water']),(p.with_name('height.raw'),row['height'])):original(src,stem+'.pck',src.relative_to(base.parent).as_posix());copy(src,n)
            cells[code]=row
        if set(cells)!=cell_codes(name):raise ValueError('Celdas de agua incompletas: '+name)
        maps[name]=dict(height_scale=scale,view_radius=radius,fog_split=radius*200*.75,cells=cells)
    for n in ('src/GameLib/MapOutdoorWater.cpp','src/GameLib/AreaTerrain.cpp','src/GameLib/MapOutdoor.cpp','src/GameLib/MapOutdoorRender.cpp','src/GameLib/MapOutdoorLoad.cpp','src/PRTerrainLib/Terrain.cpp','src/PRTerrainLib/TerrainType.h'):record(GAME/'client-src'/n)
    record(Path(__file__));record(PROJECT/'compartido/src/WaterGeometry.cpp')
    m=dict(format='m2water-v1',frame_ms=70,opaque_depth=400,uv_scale=1/800,frames=frames,maps=maps,qa_bank=bank_fixture(),files=[dict(file=n,bytes=(ROOT/n).stat().st_size,sha256=sha(ROOT/n)) for n in sorted(output)],source_inputs=list(inputs.values()),original_pack_sources=list(sources.values()),source_assets_modified=False)
    (ROOT/'manifest.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8');files();print(json.dumps(dict(success=True,frames=30,cells=sum(len(r['cells']) for r in maps.values()),qa_bank=m['qa_bank'])))
if __name__=='__main__':generate()
