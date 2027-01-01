"""Bake original mounted melee clips offline for the next Android combat integration."""
import json
import math
import re
import struct
import subprocess

from companion_assets import PROJECT,GAME,RACES,canonical,disk_path,block,prop,digest
from weapon_assets import attachment_bones

OUTPUT=PROJECT/'build/mounted-combos'
STYLES={'warrior':('onehand_sword','twohand_sword'),'assassin':('onehand_sword','dualhand_sword'),
        'sura':('onehand_sword',),'shaman':('bell','fan')}
FIELDS=('MotionDuration','PreInputTime','DirectInputTime','InputLimitTime','AttackingStartTime','AttackingEndTime')


def timing(text):
    values={}
    for key in (*FIELDS,'HitDataCount'):
        raw,=re.findall(r'^[ \t]*'+key+r'[ \t]+(\S+)',text,re.M)
        values[key]=float(raw)
    duration,pre,direct,limit,start,end=(values[k] for k in FIELDS)
    if not (all(map(math.isfinite,values.values())) and values['HitDataCount']==1 and
            0<=pre<=limit<=duration and pre<=direct<=duration and 0<=start<end<=duration):
        raise ValueError('Invalid mounted combo timeline')
    # On one original swing the queue closes before the next motion can begin.
    # Never sort or clamp these two independent timestamps.
    return values


def verify_tracks(bones,hands,timeline):
    times=[]
    for path,magic in ((bones,b'M2BONES\0'),(hands,b'M2ATTACH')):
        data=path.read_bytes()
        tag,version,frames,count,rate,seconds,_=struct.unpack_from('<8sIIIffI',data)
        if (tag!=magic or version!=1 or frames<2 or not 0<rate<=30 or
                not 0<seconds<=30 or not count or
                (path==hands and count>2) or len(data)!=32+frames*count*64):
            raise ValueError(f'Incompatible mounted clip {path}')
        times.append((frames,rate,seconds))
    if times[0]!=times[1]:
        raise ValueError('Mounted body and hand tracks diverge')
    seconds=times[0][2]
    if max(timeline[k] for k in FIELDS[1:])>seconds+1e-5:
        raise ValueError(f'Mounted timeline exceeds GR2 duration {bones}')
    if not math.isclose(seconds,timeline['MotionDuration'],abs_tol=1e-5):
        print(bones.parent.name,bones.stem,'MSA',timeline['MotionDuration'],'GR2',seconds)
    return seconds


def export():
    skin=PROJECT/'build/skin-export17/Release/m2_skin_export.exe'
    attach=PROJECT/'build/weapon-export15/Release/m2_weapon_export.exe'
    probe=GAME/'client/assets/item/ymir work/item/weapon/00010.gr2'
    hands=attachment_bones((GAME/'client/assets/root/playersettingmodule.py').read_text(encoding='utf-8-sig'))
    entries={}
    for race,(name,pack,job) in enumerate(RACES):
        base='ymir work/'+pack+'/'+job
        msm=(GAME/'client/assets/root/msm'/(name+'.msm')).read_text(encoding='utf-8-sig')
        body=disk_path(canonical(prop(block(msm,'ShapeData00'),'Model',prop(msm,'BaseModelFileName')),base))
        head=disk_path(canonical(prop(block(msm,'HairData00'),'Model'),base))
        dest=OUTPUT/f'race{race}'
        dest.mkdir(exist_ok=True,parents=True)
        args=[arg for bone in hands[job] for arg in ('--attach',probe,bone)]
        for style in STYLES[job]:
            folder=base+'/horse_'+style
            for step in (1,2,3):
                msa=disk_path(folder+f'/combo_{step:02}.msa')
                text=msa.read_text(encoding='utf-8-sig')
                motion=disk_path(canonical(prop(text,'MotionFileName'),folder))
                times=timing(text)
                name=f'ride_attack_{style}_{step}'
                out=dest/(name+'.m2model')
                for cmd in ([skin,out,body,motion,head],[attach,out,body,motion,*args]):
                    subprocess.run(cmd,check=True,stdout=subprocess.DEVNULL,timeout=60)
                bones,track=out.with_suffix('.m2bones'),out.with_suffix('.m2attach')
                times['GR2Duration']=verify_tracks(bones,track,times)
                entries[f'race{race}/{name}']=dict(timing=times,step=step,style=style,
                    sources={p.relative_to(GAME).as_posix():digest(p) for p in (msa,motion,body,head)},
                    bones=digest(bones),hands=digest(track))
    if len(entries)!=42:raise ValueError('Incomplete mounted melee export')
    (OUTPUT/'manifest.json').write_text(json.dumps(entries,indent=2),encoding='utf-8')
    print('PASS',len(entries),'mounted melee animations with synchronized hand tracks')


LABELS={'onehand_sword':'One','twohand_sword':'Two','dualhand_sword':'Dual','bell':'Bell','fan':'Fan'}


def mounted_tables(entries):
    tables=[]
    for race,(_,_,job) in enumerate(RACES):
        for style in STYLES[job]:
            label=LABELS[style]
            rows=[]
            for step in (1,2,3):
                t=entries[f'race{race}/ride_attack_{style}_{step}']['timing']
                fields=('GR2Duration','AttackingStartTime','PreInputTime','DirectInputTime','InputLimitTime','AttackingEndTime')
                rows.append('    {'+', '.join(f'{t[k]:.7f}' for k in fields)+'},')
            tables.append('inline constexpr std::array<SwordStrike,4> Riding'+label+str(race)+'{{\n'+'\n'.join(rows)+'\n    {}\n}};')
    return '\n'.join(tables)


def package_mounted(archive):
    if not (OUTPUT/'manifest.json').exists():
        export()
    entries=json.loads((OUTPUT/'manifest.json').read_bytes())
    header=(PROJECT/'compartido/include/m2/input/SwordCombo.h').read_text(encoding='utf-8')
    if mounted_tables(entries) not in header:
        raise ValueError('Mounted animation tables out of sync')
    for race,(_,_,job) in enumerate(RACES):
        for style in STYLES[job]:
            for step in (1,2,3):
                key=f'race{race}/ride_attack_{style}_{step}'
                entry=entries[key]
                for name,expected in entry['sources'].items():
                    if digest(GAME/name)!=expected:raise ValueError('Stale mounted source '+name)
                body,track=(OUTPUT/(key+ext) for ext in ('.m2bones','.m2attach'))
                verify_tracks(body,track,entry['timing'])
                for path,field in ((body,'bones'),(track,'hands')):
                    if digest(path)!=entry[field]:raise ValueError('Invalid mounted animation '+key)
                    archive.write(path,f'assets/mounted/race{race}/attack_ride_{style}_{step}'+path.suffix)


if __name__=='__main__':
    export()
