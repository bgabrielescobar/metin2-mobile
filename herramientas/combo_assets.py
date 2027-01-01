"""Export and package original Warrior and Sura sword combos."""
import argparse,csv,json,math,re,shutil,struct,subprocess
from pathlib import Path
from weapon_assets import PROJECT,GAME,RACES,block,prop,canonical,disk_path,sha
CLIPS=('attack','attack2','attack3','attack4','dead')
TWO_HAND_CLIPS=tuple(clip.replace('attack','attack_twohand') for clip in CLIPS[:-1])
SWORD_TYPES=('WEAPON_SWORD','WEAPON_TWO_HANDED')
SURA_RACES=(2,6)
SURA_CLIPS=('attack',*(f'attack{i}' for i in range(2,8)))
SURA_ROOT=PROJECT/'dependencias/combos-sura'

def root():
    for p in (PROJECT/'dependencias/combos-android',PROJECT/'build/combo-assets-19'):
        if (p/'manifest.json').is_file():return p
    raise RuntimeError('Faltan los clips combos-android.')

def files(base):
    payload=(base/'manifest.json').read_bytes()
    if len(payload)>256*1024:raise ValueError('Manifiesto demasiado grande.')
    m=json.loads(payload)
    version=m.get('format')
    if version not in ('m2battle-v2','m2battle-v3'):raise ValueError('Catálogo de combos inválido.')
    expected=set()
    modes=[(m['races'],CLIPS,m['swords'])]
    if version=='m2battle-v3':
        modes.append((m['twohand'],TWO_HAND_CLIPS,m['greatswords']))
        if set(m['swords']) & set(m['greatswords']):raise ValueError('Arma en dos modos.')
    for races,clips,swords in modes:
        if set(races)!={'0','4'}:raise ValueError('Razas de combo incompletas.')
        for row in races.values():
            if set(row)!=set(clips):raise ValueError('Secuencia incompleta.')
            for clip,t in row.items():
                if set(t)!={'duration','impact','pre','direct','limit'} or any(type(v) not in (int,float) or not math.isfinite(v) for v in t.values()):raise ValueError('Tiempos no numéricos.')
                if not 0<t['duration']<=5 or not 0<=t['impact']<t['duration']:raise ValueError('Duración inválida.')
                if clip != 'dead' and not 0<t['impact']:raise ValueError('Falta el impacto.')
                if clip not in ('dead',clips[3]) and not (0<=t['pre']<=t['direct'] and t['impact']<t['direct']<=t['limit']<t['duration']):raise ValueError('Ventana inválida.')
        if not isinstance(swords,list) or not 1<=len(swords)<=20000 or any(type(v) is not int or not 0<v<=0xffffffff for v in swords) or len(set(swords))!=len(swords):raise ValueError('Espadas inválidas.')
        expected.update(f'race{race}/{clip}.{ext}' for race in races for clip in clips for ext in ('m2bones','m2attach'))
    seen=set()
    entries=[(base/'manifest.json','manifest.json')]
    for row in m['files']:
        n=row['file'];p=base/n
        if n not in expected or n in seen or p.is_symlink() or not p.resolve().is_relative_to(base.resolve()) or not p.is_file() or not 0<row['bytes']<=8*1024*1024 or p.stat().st_size!=row['bytes'] or sha(p)!=row['sha256']:raise ValueError('Clip modificado o inseguro.')
        seen.add(n);entries.append((p,n))
    if seen!=expected:raise ValueError('Clips ausentes.')
    return m,entries

def package_battle(archive):
    base=root();m,entries=files(base)
    if m['format']!='m2battle-v3':raise ValueError('Ejecuta combo_assets.py para exportar ambos combos.')
    for p,n in entries:archive.write(p,'assets/battle/'+n)
    return dict(format=m['format'],files=len(entries),races=[0,4],manifest_sha256=sha(base/'manifest.json'))

def sura_paths():
    return {f'race{race}/{clip}.{ext}' for race in SURA_RACES for clip in SURA_CLIPS
            for ext in ('m2bones','m2attach')}

def package_sura_battle(archive):
    manifest=SURA_ROOT/'manifest.json'
    catalog=json.loads(manifest.read_bytes())
    if catalog['format']!='m2sura-sword-v1' or set(catalog['files'])!=sura_paths():
        raise ValueError('Catálogo de combo del Sura incompleto.')
    for name,digest in catalog['files'].items():
        source=SURA_ROOT/name
        if source.is_symlink() or not source.resolve().is_relative_to(SURA_ROOT.resolve()) or sha(source)!=digest:
            raise ValueError(f'Clip del Sura modificado: {name}')
        archive.write(source,'assets/sura-battle/'+name)
    archive.write(manifest,'assets/sura-battle/manifest.json')
    return dict(files=len(catalog['files']),manifest_sha256=sha(manifest))

def generate_sura():
    from class_skill_assets import pc_asset

    work=PROJECT/'build/sura-combo-conversion'
    work.mkdir(parents=True,exist_ok=True)
    skin=PROJECT/'build/skin-export17/Release/m2_skin_export.exe'
    weapon=PROJECT/'build/weapon-export15/Release/m2_weapon_export.exe'
    sample=GAME/'client/assets/item/ymir work/item/weapon/00010.gr2'
    registration=GAME/'client/assets/root/playersettingmodule.py'
    sura_registration=registration.read_text(encoding='utf-8-sig').split('def __LoadGameSuraEx(',1)[1]
    sword_registration=sura_registration.split('## ONEHAND_SWORD BATTLE',1)[1].split('## FISHING',1)[0]
    if re.findall(r'chr\.MOTION_COMBO_ATTACK_(\d+),\s*"combo_(\d+)\.msa"',sword_registration)!=[(str(i),f'{i:02}') for i in range(1,8)]:
        raise ValueError('Cambió el registro de animaciones del Sura.')
    if re.findall(r'COMBO_TYPE_1, COMBO_INDEX_(\d+), chr\.MOTION_COMBO_ATTACK_(\d+)',sword_registration)!=[(str(i),str(i)) for i in range(1,5)]:
        raise ValueError('Cambió la secuencia básica del Sura.')

    sources={registration,sample}
    timings={}
    for race in SURA_RACES:
        script,pack,job=RACES[race]
        base=f'ymir work/{pack}/{job}'
        msm=GAME/'client/assets/root/msm'/(script+'.msm')
        text=msm.read_text(encoding='utf-8-sig')
        body=disk_path(canonical(prop(block(text,'ShapeData00'),'Model',prop(text,'BaseModelFileName')),base))
        hair=disk_path(canonical(prop(block(text,'HairData00'),'Model'),base))
        sources.update((msm,body,hair))
        out=SURA_ROOT/f'race{race}'
        out.mkdir(parents=True,exist_ok=True)
        for step,clip in enumerate(SURA_CLIPS,1):
            msa=pc_asset(f'{base}/onehand_sword/combo_{step:02}.msa')
            text=msa.read_text(encoding='utf-8-sig')
            motion=pc_asset(canonical(prop(text,'MotionFileName'),base))
            sources.update((msa,motion))
            keys=('MotionDuration','AttackingStartTime','PreInputTime','DirectInputTime','InputLimitTime')
            rows=dict(re.findall(r'(?m)^[ \t]*(\w+)[ \t]+([^\r\n]+)',text))
            timing={name:float(rows[key]) for name,key in zip(('duration','impact','pre','direct','limit'),keys)}
            timing['accumulation']=[float(value) for value in rows.get('Accumulation','0 0 0').split()]
            if timings.setdefault(clip,timing)!=timing:
                raise ValueError(f'Los tiempos del combo difieren entre razas: {clip}')
            dest=work/f'race{race}-{clip}.m2model'
            attach=work/f'hand{race}-{clip}.m2model'
            subprocess.run([skin,dest,body,motion,hair],check=True,timeout=60)
            subprocess.run([weapon,attach,body,motion,'--attach',sample,'equip_right'],check=True,timeout=60)
            shutil.copyfile(dest.with_suffix('.m2bones'),out/f'{clip}.m2bones')
            shutil.copyfile(attach.with_suffix('.m2attach'),out/f'{clip}.m2attach')
    data=dict(format='m2sura-sword-v1',timings=timings,
              sources={p.relative_to(GAME).as_posix():sha(p) for p in sorted(sources)},
              files={n:sha(SURA_ROOT/n) for n in sorted(sura_paths())})
    (SURA_ROOT/'manifest.json').write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')

def generate():
    out=PROJECT/'dependencias/combos-android';out.mkdir(exist_ok=True);work=PROJECT/'build/combo-conversion19';work.mkdir(exist_ok=True)
    skin=PROJECT/'build/skin-export17/Release/m2_skin_export.exe';weapon=PROJECT/'build/weapon-export15/Release/m2_weapon_export.exe'
    sample=GAME/'client/assets/item/ymir work/item/weapon/00010.gr2';inputs={};races={};twohand={}
    def record(p):inputs[p.relative_to(GAME).as_posix()]=dict(path=p.relative_to(GAME).as_posix(),sha256=sha(p),bytes=p.stat().st_size)
    for p in (sample,Path(__file__),PROJECT/'compartido/include/m2/input/SwordCombo.h',GAME/'client/assets/root/playersettingmodule.py'):record(p)
    for race in (0,4):
        script,pack,job=RACES[race];base='ymir work/'+pack+'/'+job;msm=GAME/'client/assets/root/msm'/(script+'.msm');text=msm.read_text(encoding='utf-8-sig')
        body=disk_path(canonical(prop(block(text,'ShapeData00'),'Model',prop(text,'BaseModelFileName')),base));hair=disk_path(canonical(prop(block(text,'HairData00'),'Model'),base))
        for p in (msm,body,hair):record(p)
        rows={}
        paths={'dead':'general/dead'}
        for prefix,clips in (('onehand_sword',CLIPS[:-1]),('twohand_sword',TWO_HAND_CLIPS)):
            paths.update((clip,f'{prefix}/combo_{index:02}') for index,clip in enumerate(clips,1))
        for clip,path in paths.items():
            msa=disk_path(base+'/'+path+'.msa');t=msa.read_text(encoding='utf-8-sig');motion=disk_path(canonical(prop(t,'MotionFileName'),base));record(msa);record(motion)
            dest=work/('race%d-%s.m2model'%(race,clip));attach=work/('track%d-%s.m2model'%(race,clip))
            for command in ([str(skin),str(dest),str(body),str(motion),str(hair)],[str(weapon),str(attach),str(body),str(motion),'--attach',str(sample),'equip_right_hand']):
                r=subprocess.run(command,capture_output=True,text=True,timeout=60)
                if r.returncode:raise RuntimeError(r.stderr)
            target=out/('race%d'%race);target.mkdir(exist_ok=True)
            for p,n in ((dest.with_suffix('.m2bones'),clip+'.m2bones'),(attach.with_suffix('.m2attach'),clip+'.m2attach')):shutil.copyfile(p,target/n)
            duration=struct.unpack_from('<f',dest.with_suffix('.m2bones').read_bytes(),24)[0]
            def number(name):return float(re.search(r'\b'+name+r'\s+([\d.]+)',t).group(1))
            if clip=='dead':rows[clip]=dict(duration=duration,impact=0,pre=0,direct=0,limit=0)
            else:
                impact=number('AttackingStartTime')
                if impact==0:
                    event=block(t,'Event01')
                    if not re.search(r'MotionEventType\s+4\b',event):raise ValueError('Evento final de daño desconocido.')
                    impact=float(re.search(r'StartingTime\s+([\d.]+)',event).group(1))
                rows[clip]=dict(duration=duration,impact=impact,pre=number('PreInputTime'),direct=number('DirectInputTime'),limit=number('InputLimitTime'))
        races[str(race)]={clip:rows[clip] for clip in CLIPS}
        twohand[str(race)]={clip:rows[clip] for clip in TWO_HAND_CLIPS}
    proto=GAME/'server/share/conf/item_proto.txt'
    record(proto)
    swords={kind:set() for kind in SWORD_TYPES}
    for row in csv.reader(proto.read_text(encoding='utf-8-sig').splitlines(),delimiter='\t'):
        if len(row)>3 and row[2]=='ITEM_WEAPON' and row[3] in swords:
            bounds=list(map(int,row[0].split('~')))
            swords[row[3]].update(range(bounds[0],bounds[-1]+1))
    names=['race%d/%s.%s'%(r,c,ext) for r in (0,4) for c in (*CLIPS,*TWO_HAND_CLIPS) for ext in ('m2bones','m2attach')]
    m=dict(format='m2battle-v3',races=races,twohand=twohand,swords=sorted(swords['WEAPON_SWORD']),
           greatswords=sorted(swords['WEAPON_TWO_HANDED']),source_assets_modified=False,source_inputs=list(inputs.values()),
           converters=[dict(sha256=sha(p),file=p.name) for p in (skin,weapon)],
           files=[dict(file=n,sha256=sha(out/n),bytes=(out/n).stat().st_size) for n in names])
    (out/'manifest.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8');files(out)
    print(json.dumps(dict(success=True,clips=len(names)//2,files=len(names),bytes=sum(r['bytes'] for r in m['files']))))

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sura',action='store_true')
    (generate_sura if parser.parse_args().sura else generate)()
