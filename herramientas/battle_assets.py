"""Original warrior sword strike/death skeletons and matching hand tracks."""
import csv,json,re,shutil,struct,subprocess
from pathlib import Path
from weapon_assets import PROJECT,GAME,RACES,block,prop,canonical,disk_path,sha

def root():
    for p in (PROJECT/'build/battle-assets-18',PROJECT/'dependencias/combate-android'):
        if (p/'manifest.json').is_file():return p
    raise RuntimeError('Falta la dependencia combate-android.')

def files(base):
    m=json.loads((base/'manifest.json').read_bytes())
    if m.get('format')!='m2battle-v1' or set(m.get('races',{}))!={'0','4'}:raise ValueError('Catálogo de combate inválido.')
    expected={'race%d/%s.%s'%(r,c,s) for r in (0,4) for c in ('attack','dead') for s in ('m2bones','m2attach')}
    for row in m['races'].values():
        if not 0<float(row['impact'])<float(row['duration'])<=5:raise ValueError('Tiempo de impacto inválido.')
    if not m.get('swords') or len(set(m['swords']))!=len(m['swords']) or any(type(v) is not int or not 0<v<=0xffffffff for v in m['swords']):raise ValueError('Espadas inválidas.')
    found=set();entries=[(base/'manifest.json','manifest.json')]
    for row in m['files']:
        name=row['file'];p=base/name
        if name not in expected or name in found or p.is_symlink() or not p.is_file() or p.stat().st_size!=row['bytes'] or sha(p)!=row['sha256']:raise ValueError('Recurso de combate inválido.')
        found.add(name);entries.append((p,name))
    if found!=expected:raise ValueError('Combate incompleto.')
    return m,entries

def package_battle(archive):
    base=root();m,entries=files(base)
    for p,n in entries:archive.write(p,'assets/battle/'+n)
    return dict(format=m['format'],files=len(entries),races=[0,4],manifest_sha256=sha(base/'manifest.json'))

def generate():
    out=PROJECT/'build/battle-assets-18';out.mkdir(exist_ok=True)
    work=PROJECT/'build/battle-conversion18';work.mkdir(exist_ok=True)
    skin=PROJECT/'build/skin-export17/Release/m2_skin_export.exe'
    weapon=PROJECT/'build/weapon-export15/Release/m2_weapon_export.exe'
    sample=GAME/'client/assets/item/ymir work/item/weapon/00010.gr2'
    inputs={}
    def record(p):inputs[p.relative_to(GAME).as_posix()]=dict(path=p.relative_to(GAME).as_posix(),sha256=sha(p),bytes=p.stat().st_size)
    for p in (sample,Path(__file__)):record(p)
    races={}
    for race in (0,4):
        script,pack,job=RACES[race];base='ymir work/'+pack+'/'+job
        msm=GAME/'client/assets/root/msm'/(script+'.msm');text=msm.read_text(encoding='utf-8-sig')
        body=disk_path(canonical(prop(block(text,'ShapeData00'),'Model',prop(text,'BaseModelFileName')),base))
        hair=disk_path(canonical(prop(block(text,'HairData00'),'Model'),base))
        for p in (msm,body,hair):record(p)
        for clip,path in (('attack','onehand_sword/combo_01'),('dead','general/dead')):
            msa=disk_path(base+'/'+path+'.msa');t=msa.read_text(encoding='utf-8-sig');motion=disk_path(canonical(prop(t,'MotionFileName'),base))
            record(msa);record(motion)
            dest=work/('race%d-%s.m2model'%(race,clip));attach=work/('track%d-%s.m2model'%(race,clip))
            for command in ([str(skin),str(dest),str(body),str(motion),str(hair)],
                            [str(weapon),str(attach),str(body),str(motion),'--attach',str(sample),'equip_right_hand']):
                result=subprocess.run(command,capture_output=True,text=True,timeout=60)
                if result.returncode:raise RuntimeError(result.stderr)
            target=out/('race%d'%race);target.mkdir(exist_ok=True)
            shutil.copyfile(dest.with_suffix('.m2bones'),target/(clip+'.m2bones'))
            shutil.copyfile(attach.with_suffix('.m2attach'),target/(clip+'.m2attach'))
            duration=struct.unpack_from('<f',dest.with_suffix('.m2bones').read_bytes(),24)[0]
            if clip=='attack':
                impact=float(re.search(r'AttackingStartTime\s+([\d.]+)',t).group(1))
                races[str(race)]=dict(duration=duration,impact=impact,motion=path)
    proto=GAME/'server/share/conf/item_proto.txt';record(proto);swords=[]
    for row in csv.reader(proto.read_text(encoding='utf-8-sig').splitlines(),delimiter='\t'):
        if len(row)>3 and row[2:4]==['ITEM_WEAPON','WEAPON_SWORD']:
            bounds=list(map(int,row[0].split('~')));swords.extend(range(bounds[0],bounds[-1]+1))
    names=['race%d/%s.%s'%(r,c,s) for r in (0,4) for c in ('attack','dead') for s in ('m2bones','m2attach')]
    m=dict(format='m2battle-v1',races=races,swords=sorted(set(swords)),source_assets_modified=False,
           source_inputs=list(inputs.values()),converters=[dict(sha256=sha(p),file=p.name) for p in (skin,weapon)],
           files=[dict(file=n,sha256=sha(out/n),bytes=(out/n).stat().st_size) for n in names])
    (out/'manifest.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8');files(out)
    print(json.dumps(dict(success=True,races=races,files=8,bytes=sum(r['bytes'] for r in m['files']))))

if __name__=='__main__':generate()
