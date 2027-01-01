"""Convert server-indexed PC regions into bounded, map-local Android assets."""
import hashlib, json, re, struct, subprocess, shutil
from pathlib import Path
from functools import lru_cache
from collections import Counter
import skybox_assets as sky
import terrain_shadow_assets as light
import fog_assets as fog
import world_objects_assets as objects
import tree_assets as trees
import collision_assets as collision

PROJECT=sky.PROJECT
SOURCE=sky.GAME/'client/assets'
SERVER=sky.GAME/'server/share/locale/english/map'
OUTPUT=PROJECT/'build/regions'
BASE={1,3,21,23,41,43}
CELL=25600

def fields(path):
    return {r[0].lower():r[1:] for s in path.read_text(errors='replace').splitlines()
            if (r:=s.split()) and not r[0].startswith('#')}

def index():
    atlas={}
    for line in (SOURCE/'root/atlasinfo.txt').read_text().splitlines():
        if not line.strip() or line.lstrip().startswith('#'):continue
        name,x,y,w,h=line.split()
        atlas[int(x),int(y)]=name
    for line in (SERVER/'index').read_text().splitlines():
        i,name=line.split()
        if not re.fullmatch('[a-zA-Z0-9_]+',name):raise ValueError(name)
        cfg=fields(SERVER/name/'Setting.txt')
        x,y=map(int,cfg['baseposition'])
        w,h=map(int,cfg['mapsize'])
        if not (0<w<=64 and 0<h<=64 and min(x,y)>=0):raise ValueError(name)
        yield dict(id=int(i),name=name,x=x,y=y,w=w,h=h,source=atlas.get((x,y),{100:'map_b_fielddungeon'}.get(int(i))))

# Local client IDs only. A registered server ID always takes precedence.
SUPPLEMENTAL = {
    74: 'metin2_map_n_flame_02',
    75: 'metin2_map_trent_a',
    76: 'metin2_map_trent02_a',
}


def client_index():
    rows=list(index())
    atlas={line.split()[0]:tuple(map(int,line.split()[1:]))
           for line in (SOURCE/'root/atlasinfo.txt').read_text().splitlines()
           if line.strip() and not line.lstrip().startswith('#')}
    for i,name in SUPPLEMENTAL.items():
        if any(r['name']==name for r in rows):
            continue
        key='season2/'+name
        cfg=fields(SERVER/name/'Setting.txt')
        x,y=map(int,cfg['baseposition'])
        w,h=map(int,cfg['mapsize'])
        if atlas.get(key)!=(x,y,w,h) or not (0<w<=64 and 0<h<=64 and min(x,y)>=0):
            raise ValueError('PC/server map mismatch: '+name)
        for other in rows:
            if other['id']==i or (other['x']<x+w*CELL and other['y']<y+h*CELL
                    and x<other['x']+other['w']*CELL and y<other['y']+other['h']*CELL):
                raise ValueError('Local map conflict: '+name)
        rows.append(dict(id=i,name=name,x=x,y=y,w=w,h=h,source=key,client_only=True))
    return rows


def directory_map():
    out={}
    for pattern in ('*/*/setting.txt','*/*/*/setting.txt'):
        for p in SOURCE.glob(pattern):
            out.setdefault('/'.join(p.relative_to(SOURCE).parts[1:-1]).lower(),[]).append(p.parent)
    return out

def resolve(row,dirs):
    name=row['source']
    if not name:return None
    if row['id']==72:
        return SOURCE/'season2/season2'/row['name']
    if row['id']==73:
        # This full release matches 35/36 server sectors. patch2 differs in 74271 flags.
        return SOURCE/'season1/season1'/row['name']
    if row['id'] in (6,26,46):
        parent=fields(SOURCE/'metin2_patch_eu4'/name/'mapproperty.txt')['parentmapname'][0]
        if parent!='metin2_guild_village':raise ValueError(parent)
        name=parent
    return max(dirs[name.lower()],key=lambda p:len(list(p.glob('*/height.raw'))))

def relative(name):
    name=name.lower().replace('\\','/').removeprefix('d:/')
    if ':' in name or any(i in ('','.','..') for i in name.split('/')):raise ValueError(name)
    return name

@lru_cache(None)
def find(asset):
    asset=relative(asset)
    for root in ('Terrain','textureset','ETC','Zone','Tree'):
        p=SOURCE/root/asset
        if p.is_file():return p
    return next((d/asset for d in sorted(SOURCE.iterdir()) if (d/asset).is_file()),None)

def encode(data):
    return json.dumps(data,sort_keys=True,separators=(',',':')).encode()

def digest(data):return hashlib.sha256(data).hexdigest()

def save(p,data):
    p.parent.mkdir(parents=True,exist_ok=True)
    if not p.exists() or p.read_bytes()!=data:p.write_bytes(data)
    return p

@lru_cache(None)
def tool_hash(tool):
    return bytes.fromhex(sky.sha(tool))

def export_model(crc,source,tree):
    ext='m2tree' if tree else 'm2model'
    tool=PROJECT/('build/tree-export30/Release/m2_tree_export.exe' if tree else 'build/object-export28/Release/m2_object_export.exe')
    folder='world-trees' if tree else 'world-objects'
    model='models/'+str(crc)+'.'+ext
    dest=OUTPUT/'cache'/digest(source.read_bytes()+tool_hash(tool))/model
    meta=Path(str(dest)+'.json')
    if not dest.exists() or not meta.exists():
        dest.parent.mkdir(parents=True,exist_ok=True)
        subprocess.run([tool,dest,source],capture_output=True,timeout=40,check=True)
    info=json.loads(meta.read_bytes())
    textures=info['textures'] if tree else [r['texture'] for r in info['materials']]
    result={folder+'/'+model:dest}
    for tex in textures:
        if not tex:continue
        name=trees.canonical(tex) if tree else relative(tex)
        if not name.startswith(('ymir work/zone/','ymir work/tree/','ymir work/terrainmaps/','ymir work/npc2/')):
            raise ValueError(name)
        path=find(name)
        if not path:raise ValueError(name)
        if not tree and path.suffix.lower()=='.dds':
            header=path.read_bytes()[:128]
            h,w,_,_,levels=struct.unpack_from('<5I',header,12)
            if h==w and w in (512,1024) and levels>=3:path=layer(path)
        result[folder+'/'+name]=path
    attr=source.with_suffix('.mdatr')
    raw=trees.attributes(info['collisions']) if tree else attr.read_bytes() if attr.exists() else collision.fallback(dest)
    collision.inspect(raw)
    result[('world-trees' if tree else 'world-collision')+'/models/'+str(crc)+'.mdatr']=save(dest.with_suffix('.mdatr'),raw)
    return result,{} if tree else dict(blend=[r['blend'] for r in info['materials']])

def properties():
    refs={}
    for root in sorted(SOURCE.iterdir()):
        if root.name.lower()!='property' and not root.name.lower().startswith(('metin2_patch','season')):continue
        for pattern,key in [('*.prb','buildingfile'),('*.prt','treefile'),('*.prd','dungeonblockfile')]:
            for p in root.rglob(pattern):
                text=p.read_bytes().decode('latin1')
                match=re.search(r'(?im)^'+key+r'\s+"([^"]+)"',text)
                if match and len(text.splitlines())>=2 and text.splitlines()[1].strip().isdigit():
                    try:refs[int(text.splitlines()[1])]=relative(match[1])
                    except ValueError:continue
    return refs

def add_scenery(scenes,assets,report):
    refs=properties()
    for tree,module,folder in [(False,objects,'world-objects'),(True,trees,'world-trees')]:
        old=json.loads((module.ROOT/'manifest.json').read_bytes())
        models=old['models']
        ids={int(k) for k in models}
        index=dict(format=old['format'],maps={},models={} if tree else {k:dict(blend=v['blend']) for k,v in models.items()})
        rejected={}
        for row,cells in scenes:
            rows=[]
            for code,base in cells:
                p=base/'areadata.txt'
                if not p.is_file():continue
                text=p.read_text(encoding='utf-8-sig',errors='replace')
                if not text.strip():continue
                try:batch=objects.placements(text,refs.keys()|ids,(int(code[:3]),int(code[3:])))[0]
                except ValueError:
                    row.setdefault('invalid_areas',[]).append(code)
                    continue
                for item in batch:
                    crc=item[0]
                    # Original room deck is at Z 16980.666, just under the
                    # black navigation surface at 16983.5. Lift only this mesh.
                    if not tree and row['id']==66 and crc==3023017124:
                        item=(*item[:5],item[5]+4.0,*item[6:])
                    if crc not in ids:
                        src=refs[crc]
                        if src.endswith('.spt')!=tree or crc in rejected:continue
                        try:
                            path=find(src)
                            if not path:raise ValueError(src)
                            files,meta=export_model(crc,path,tree)
                            for key,f in files.items():
                                if not (module.ROOT/key.split('/',1)[1]).is_file():assets[key]=f
                            ids.add(crc)
                            if not tree:index['models'][str(crc)]=meta
                        except (ValueError,KeyError,OSError,subprocess.SubprocessError) as exc:
                            rejected[crc]=src
                            continue
                    rows.append((*item[:6],0,0,0) if tree else item)
            name=row['name']
            if len(rows)>8192:raise ValueError(name+' over instance limit')
            row[folder]=len(rows)
            index['maps'][name]=dict(models=sorted({r[0] for r in rows}))
            key=folder+'/'+name+'.m2objects'
            assets[key]=save(OUTPUT/key,objects.scene_bytes(rows))
        report[folder]=dict(models=len(ids),unconverted=rejected)
        assets['regions/'+folder+'.json']=save(OUTPUT/(folder+'.json'),encode(index))
        if not tree:
            assets['regions/world-collision.json']=save(OUTPUT/'collision.json',encode(dict(world_manifest_sha256=digest(encode(index)))))

def layer(src):
    data=src.read_bytes()
    height,width,size,_,levels=struct.unpack_from('<5I',data,12)
    if (width,height)==(256,256):return src
    if width!=height or width not in (512,1024) or levels<2 or data[84:88] not in (b'DXT1',b'DXT3',b'DXT5'):
        raise ValueError(src)
    if size!=(width*height//2 if data[84:88]==b'DXT1' else width*height) or len(data)<128+size+size//4:
        raise ValueError(src)
    header=bytearray(data[:128])
    struct.pack_into('<III',header,12,width//2,height//2,size//4)
    struct.pack_into('<I',header,28,levels-1)
    return layer(save(OUTPUT/'mips'/(digest(data)+'.dds'),header+data[128+size:]))

def derived_shadow(path):
    data=path.read_bytes()
    header=struct.pack('<BBB9xHHBB',0,0,2,256,256,24,32)
    rgb=bytes(((v>>shift)&31)*255//31 for v, in struct.iter_unpack('<H',data) for shift in (0,5,10))
    return save(OUTPUT/'derived'/(digest(data)+'.tga'),header+rgb)

def occupancy_map(path):
    # PC catacomb cells omit minimaps. Derive a walkability overview from ATR.
    attr=path.read_bytes()
    if struct.unpack_from('<HHH',attr)!=(2634,256,256) or len(attr)!=65542:raise ValueError(path)
    data=struct.pack('<BBB9xHHBB',0,0,2,256,256,24,32)
    data+=b''.join(b'\x23\x20\x1d' if v&1 else b'\x70\x77\x82' for v in attr[6:])
    return save(OUTPUT/'derived'/(digest(attr)+'.tga'),data)

def materials(cfg,row,assets):
    name=relative(cfg['textureset'][0]).split('/')[-1]
    text=find('textureset/'+name).read_text(errors='replace')
    rows=[]
    table=bytearray(256)
    for index,tex,values in re.findall(r'Start\s+Texture(\d+)\s+"([^"]+)"\s+([\s\S]*?)End\s+Texture\d+',text,re.I):
        src=find(tex)
        if not src or src.suffix.lower()!='.dds':
            row.setdefault('missing_materials',[]).append(tex)
            continue
        if struct.unpack_from('<II',src.read_bytes(),12)==(128,128):
            row.setdefault('minimap_materials',[]).append(tex)
            continue
        src=layer(src)
        table[int(index)]=len(rows)+1
        key='textures/'+sky.sha(src)+'.dds'
        if not (PROJECT/'dependencias/materiales-terreno'/key).exists():assets['terrain-materials/'+key]=src
        rows.append(dict(index=len(rows)+1,file=key,uv=list(map(float,values.split()[:4]))))
    for key,path in list(assets.items()):
        if not key.endswith('/tile.raw'):continue
        raw=path.read_bytes()
        if raw.translate(table)!=raw:assets[key]=save(OUTPUT/key,raw.translate(table))
    return rows

def environment(cfg,row,assets,folder=None,overlay=None):
    # MapOutdoorLoad.cpp checks the map's own file before the global directory.
    name=cfg['environment'][0]
    if not re.fullmatch(r'[a-zA-Z0-9_.-]+\.msenv',name,re.I):raise ValueError('Nombre de entorno inválido')
    src=next((base/name for base in (overlay,folder) if base and (base/name).is_file()),None)
    if not src:src=find('ymir work/environment/'+name)
    if not src and row['name']=='metin2_map_t1' and name.lower()=='map_b_fielddungeon2.msenv':
        # Missing in the supplied PC data. Retain the explicit substitution in the report.
        src=find('ymir work/environment/t1.msenv')
        if src:row['environment_substitute']=src.name
    if src:row['environment_source']=src.relative_to(sky.GAME).as_posix()
    text=src.read_text(errors='replace') if src else ''
    cloud=re.search(r'CloudTextureFileName\s+"([^"]*)"',text,re.I)
    texture=find(cloud[1]) if cloud and cloud[1] else None
    if not texture:
        # An absent PC cloud layer is transparent, not a city sky.
        texture=save(OUTPUT/'clear.tga',struct.pack('<BBB9xHHBB',0,0,2,1,1,32,40)+bytes(4))
    assets['skybox/'+row['name']+'.cloud']=texture
    row['cloud']=texture.name
    for folder,ext,parser,root in [('skybox','.m2sky',sky.parse_environment,sky.ROOT),('fog','.m2fog',fog.parse_fog,fog.ROOT),
        ('terrain-shadows','.m2shadow',light.parse_light,light.ROOT),
        ('terrain-shadows','.character.m2shadow',lambda t:light.parse_light(t,'Character'),light.ROOT)]:
        try:
            if parser is sky.parse_environment:
                data=parser(text,allow_region_cloud=True)
            else:data=parser(text)
        except (ValueError,IndexError):
            row.setdefault('environment_fallback',[]).append(ext)
            data=(root/('metin2_map_a1'+ext)).read_bytes()
        if ext=='.m2sky' and data[:8]==b'M2SKY005':
            faces=sky.face_names(text)
            for index,name in enumerate(faces):
                path=find(name)
                if not path or path.stat().st_size!=524416:
                    raise ValueError('Falta la textura de cielo '+name)
                with path.open('rb') as stream:header=stream.read(128)
                if header[:4]!=b'DDS ' or header[84:88]!=b'DXT1' or struct.unpack_from('<II',header,12)!=(1024,1024):
                    raise ValueError('Formato de cielo incompatible '+name)
                assets['skybox/'+row['name']+'.face'+str(index)+'.dds']=path
            row['sky_faces']=len(faces)
        key=folder+'/'+row['name']+ext
        assets[key]=save(OUTPUT/key,data)

def portals(rows):
    warps={}
    for line in (sky.GAME/'server/share/conf/mob_proto.txt').read_text(errors='replace').splitlines():
        cols=line.split('\t')
        if len(cols)<4 or cols[3]!='WARP':continue
        dest=cols[1].split()
        if len(dest)>=3 and all(s.isdigit() for s in dest[-2:]):warps[cols[0]]=tuple(int(z)*100 for z in dest[-2:])
    routes=[]
    for r in rows:
        path=SERVER/r['name']/'npc.txt'
        if not path.exists():continue
        for line in path.read_text(errors='replace').splitlines():
            v=line.split('//')[0].split()
            if len(v)<11 or v[0].lower()!='m' or v[10] not in warps:continue
            x,y=warps[v[10]]
            to=[m for m in rows if m['x']<=x<m['x']+CELL*m['w'] and m['y']<=y<m['y']+CELL*m['h']]
            routes.append(dict(origin=r['id'],warp=int(v[10]),start=[r['x']+int(v[1])*100,r['y']+int(v[2])*100],
                goal=[x,y],destination=to[0]['id'] if len(to)==1 else None))
    return routes

def attribute_tool(cmake):
    build=OUTPUT/'tools'
    cmake=cmake or shutil.which('cmake')
    if not cmake:raise RuntimeError('CMake required for server_attr')
    subprocess.run([cmake,'-S',PROJECT/'herramientas/region_tools','-B',build,'-G','Visual Studio 17 2022','-A','x64'],check=True)
    subprocess.run([cmake,'--build',build,'--config','Release'],check=True)
    return build/'Release/region_attributes.exe'

def apply_walk_flags(raw,mask):
    if len(raw)!=65542 or len(mask)!=65536:raise ValueError('Invalid dungeon grid')
    flags=bytes((a&254)|(b&1) for a,b in zip(raw[6:],mask,strict=True))
    return raw[:6]+flags,sum(a!=b for a,b in zip(raw[6:],flags))

def dungeon_attributes(row,tool):
    # server_attr stores compressed 64 m blocks in row order, four per 256 m cell axis.
    data=(SERVER/row['name']/'server_attr').read_bytes()
    w,h=struct.unpack_from('<II',data)
    if (w,h)!=(4*row['w'],4*row['h']):raise ValueError(row['name'])
    groups={}
    pos=8
    for y in range(h):
        for x in range(w):
            length=4+struct.unpack_from('<I',data,pos)[0]
            if not 4<length<=70004 or pos+length>len(data):raise ValueError('Invalid server_attr block')
            code=f'{x//4:03}{y//4:03}'
            groups.setdefault(code,bytearray(struct.pack('<II',4,4))).extend(data[pos:pos+length])
            pos+=length
    if pos!=len(data):raise ValueError('Trailing server_attr data')
    result={}
    for code,block in groups.items():
        root=OUTPUT/'dungeons'/row['name']/code
        src=save(root/'server_attr',block)
        atr=root/'server.atr'
        subprocess.run([tool,src,atr],check=True)
        result[code]=atr.read_bytes()[6:]
    return result

def resource_zone(row,cmake=None):
    # Index 101 lacks PC AreaData. Preserve the server mask and the PC dungeon
    # mesh. Its placement is estimated from the walkable island, not surveyed.
    base=OUTPUT/'resource_zone'
    cell=base/'000000'
    cell.mkdir(parents=True,exist_ok=True)
    original=SERVER/row['name']
    attr=cell/'attr.atr'
    subprocess.run([attribute_tool(cmake),original/'server_attr',attr],check=True)
    mask=attr.read_bytes()[6:]
    free=[i for i,flag in enumerate(mask) if not flag&1]
    if not free:raise ValueError('Resource zone has no walkable floor')
    x,y=[50*(min(v)+max(v)+1) for v in ([i%256 for i in free],[i//256 for i in free])]
    row.update(reconstructed=True,placement=[x,-y,0],walkable_cells=len(free))
    save(base/'setting.txt',(original/'Setting.txt').read_bytes())
    save(cell/'areadata.txt',f'AreaDataFile\nStart Object000\n{x} {-y} 0\n3933209486\n0\n0\nEnd Object\nObjectCount 1\n'.encode())
    save(cell/'height.raw',bytes(131*131*2))
    save(cell/'tile.raw',bytes([1])*(258*258))
    save(cell/'minimap.dds',occupancy_map(attr).read_bytes())
    save(cell/'shadowmap.raw',b'\xff\x7f'*(256*256))
    save(cell/'water.wtr',struct.pack('<HHHB',5426,128,128,0)+b'\xff'*(128*128))
    return base

def convert(cmake=None):
    dirs=directory_map()
    rows=client_index()
    offline={row['id'] for row in rows if row.get('client_only')}
    report=dict(regions=rows,portals=portals(rows))
    for route in report['portals']:
        route['registered']=route['origin'] not in offline and route['destination'] is not None and route['destination'] not in offline
    assets={}
    scenes=[]
    catalogs={key:dict(format=fmt,maps={}) for key,fmt in [('terrain-materials','m2terrain-materials-v1'),
        ('world-water','m2water-v1'),('actor-shadows','m2actor-shadow-v1'),('terrain-shadows','m2terrain-shadow-v1')]}
    for row in rows:
        i,name=row['id'],row['name']
        if i in BASE:
            row['status']='city'
            continue
        p=resource_zone(row,cmake) if i==101 and not row['source'] else resolve(row,dirs)
        if p is None:
            row['status']='source_missing'
            continue
        row['folder']=p.relative_to(sky.GAME).as_posix()
        overlay=SOURCE/'season3_eu/season2'/name if i==72 else None
        if overlay:row['overlay']=overlay.relative_to(sky.GAME).as_posix()
        masks=dungeon_attributes(row,attribute_tool(cmake)) if i in (72,73) else {}
        cfg=fields(p/'setting.txt')
        if i==216:
            # Server reserves 8x8, the PC map declares 7x7. Exclude its unused fringe.
            row['server_size']=[row['w'],row['h']]
            row['w'],row['h']=map(int,cfg['mapsize'])
        cells=[]
        local={}
        for x in range(row['w']):
            for y in range(row['h']):
                code=f'{x:03}{y:03}'
                base=p/code
                def src(file):
                    if overlay and (overlay/code/file).is_file():return overlay/code/file
                    path=base/file
                    if path.is_file():return path
                    return SOURCE/(p.parent.name+'_texcache')/p.name/code/file
                files={'regions/'+name+'/'+code+'/'+f:src(f) for f in ('height.raw','attr.atr','tile.raw','minimap.dds')}
                if masks:
                    raw=src('attr.atr').read_bytes()
                    adjusted,changes=apply_walk_flags(raw,masks[code])
                    row['server_flags_adjusted']=row.get('server_flags_adjusted',0)+changes
                    if changes:
                        files[f'regions/{name}/{code}/attr.atr']=save(OUTPUT/'dungeons'/name/code/'attr.atr',adjusted)
                if i==216 and not src('minimap.dds').exists():
                    files['regions/'+name+'/'+code+'/minimap.dds']=occupancy_map(src('attr.atr'))
                    row.setdefault('derived_minimaps',[]).append(code)
                files['world-water/cells/'+name+'/'+code+'.wtr']=src('water.wtr')
                files['world-water/cells/'+name+'/'+code+'.height']=src('height.raw')
                files['terrain-shadows/cells/'+name+'/'+code+'.dds']=src('shadowmap.dds')
                files['actor-shadows/cells/'+name+'/'+code+'.raw']=src('shadowmap.raw')
                if not src('shadowmap.dds').exists() and src('shadowmap.raw').exists():
                    files['terrain-shadows/cells/'+name+'/'+code+'.dds']=derived_shadow(src('shadowmap.raw'))
                    row.setdefault('shadows_from_raw',[]).append(code)
                missing=[v.name for v in files.values() if not v.exists()]
                if missing:
                    row.setdefault('missing_cells',{})[code]=missing
                    continue
                local.update(files)
                cells.append((code,src('areadata.txt').parent if overlay else base))
        row['cells']=len(cells)
        if len(cells)!=row['w']*row['h']:
            row['status']='incomplete'
            continue
        mats=materials(cfg,row,local)
        if not mats:
            row['status']='no_materials'
            continue
        environment(cfg,row,local,p,overlay)
        data=('ScriptType MapSetting\nCellScale 200\nHeightScale '+cfg['heightscale'][0]+
              '\nMapSize {w} {h}\nBasePosition {x} {y}\n'.format(**row)).encode()
        key='regions/'+name+'/setting.txt'
        local[key]=save(OUTPUT/key,data)
        for cat in catalogs.values():cat['maps'][name]={}
        catalogs['terrain-materials']['maps'][name]=mats
        catalogs['world-water']['maps'][name]=dict(fog_split=int(cfg['viewradius'][0])*150)
        assets.update(local)
        scenes.append((row,cells))
        row['status']='converted'
    print(Counter(r['status'] for r in rows),flush=True)
    save(OUTPUT/'report.json',json.dumps(report,indent=2).encode())
    add_scenery(scenes,assets,report)
    for key,cat in catalogs.items():assets['regions/'+key+'.json']=save(OUTPUT/(key+'.json'),encode(cat))
    included=[r for r in rows if r['status'] in ('city','converted')]
    atlas=''.join('{name} {x} {y} {w} {h}\n'.format(**r) for r in included)
    assets['regions/atlas.txt']=save(OUTPUT/'atlas.txt',atlas.encode())
    table=''.join('        {' +str(r['id'])+',"'+r['name']+'","regions"},\n' for r in included if r['status']=='converted')
    save(PROJECT/'compartido/src/MapRegions.inc',table.encode())
    save(OUTPUT/'report.json',json.dumps(report,indent=2).encode())
    save(OUTPUT/'assets.json',encode({key:p.relative_to(sky.GAME).as_posix() for key,p in assets.items()}))
    print('Regions',len(included),'files',len(assets),'warps',len(report['portals']))
    return assets

def package(archive,assets):
    for key,src in sorted(assets.items()):
        archive.write(src,'assets/'+key)
    return dict(files=len(assets),atlas_sha256=sky.sha(assets['regions/atlas.txt']))

if __name__=='__main__':convert()
