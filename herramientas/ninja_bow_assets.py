"""Export PC Ninja bow attacks, locomotion, both hands and the original arrow mesh."""
import json
import re
import shutil
import struct
import subprocess
from pathlib import Path

from class_skill_assets import pc_asset
from flat_effect_assets import block, scalar
from weapon_assets import GAME, PROJECT, RACES, canonical, disk_path, prop, sha

ROOT = PROJECT/'dependencias/ataque-arco-ninja'
LOCOMOTION = {'idle_bow':'wait','idle_bow_alt':'wait_1','walk_bow':'walk','run_bow':'run'}
REFERENCE_FILES = {f'race{race}/{clip}.{ext}' for race in (1,5) for clip in ('attack_bow',*LOCOMOTION) for ext in ('m2bones','m2attach')}
FILES = {f'race{race}/{clip}.m2local' for race in (1,5) for clip in ('attack_bow',*LOCOMOTION)}
FILES |= {'arrow_01.msf','arrow_01.mse','arrow_01.mde','arrow_01.tga'}
FILES |= {f'race{race}/{clip}.m2root' for race in (1,5) for clip in ('walk_bow','run_bow')}


def generate():
    work = PROJECT/'build/ninja-bow-conversion'
    work.mkdir(parents=True,exist_ok=True)
    ROOT.mkdir(parents=True,exist_ok=True)
    skin = PROJECT/'build/skin-export17/Release/m2_skin_export.exe'
    weapon = PROJECT/'build/weapon-export15/Release/m2_weapon_export.exe'
    root_export = PROJECT/'build/root-motion-export/Release/m2_root_motion_export.exe'
    local_export = PROJECT/'build/root-motion-export/Release/m2_local_pose_export.exe'
    sample = GAME/'client/assets/item/ymir work/item/weapon/00010.gr2'
    registration = GAME/'client/assets/root/playersettingmodule.py'
    section = registration.read_text(encoding='utf-8-sig').split('def __LoadGameAssassinEx(',1)[1]
    section = section.split('## BOW BATTLE',1)[1].split('##',1)[0]
    if not re.search(r'chr\.MOTION_COMBO_ATTACK_1,\s*"attack.msa"',section):
        raise ValueError('PC bow combo registration changed')
    for motion,script,weight in (('WAIT','wait',70),('WAIT','wait_1',30),('WALK','walk',None),('RUN','run',None)):
        pattern=rf'chr\.MOTION_{motion},\s*"{script}\.msa"'+(rf',\s*{weight}\)' if weight else r'\)')
        if not re.search(pattern,section):raise ValueError('PC bow locomotion registration changed')
    sources = {sample,registration,PROJECT/'herramientas/root_motion_converter/root_motion_export.cpp',
               PROJECT/'herramientas/root_motion_converter/local_pose_export.cpp',
               PROJECT/'compartido/src/LocalPose.cpp',PROJECT/'compartido/include/m2/model/LocalPose.h'}
    timings = {};locomotion = {};root_motion = {}
    for race in (1,5):
        script,pack,job = RACES[race]
        base = f'ymir work/{pack}/{job}'
        msm = GAME/'client/assets/root/msm'/(script+'.msm')
        text = msm.read_text(encoding='utf-8-sig')
        from weapon_assets import block as msm_block
        body = disk_path(canonical(prop(msm_block(text,'ShapeData00'),'Model',prop(text,'BaseModelFileName')),base))
        hair = disk_path(canonical(prop(msm_block(text,'HairData00'),'Model'),base))
        msa = pc_asset(f'{base}/bow/attack.msa')
        text = msa.read_text(encoding='utf-8-sig')
        event = block(block(text,'MotionEventData'),'Event00')
        if scalar(event,'MotionEventType')!=6 or prop(event,'AttachingBoneName')!='equip_right':
            raise ValueError('PC bow release event changed')
        motion = pc_asset(canonical(prop(text,'MotionFileName'),base))
        sources.update((msm,body,hair,msa,motion))
        dest = work/f'race{race}.m2model'
        attach = work/f'hand{race}.m2model'
        subprocess.run([skin,dest,body,motion,hair],check=True,timeout=60)
        subprocess.run([weapon,attach,body,motion,'--attach',sample,'equip_right','--attach',sample,'equip_left'],check=True,timeout=60)
        out = ROOT/f'race{race}'
        out.mkdir(exist_ok=True)
        for source,ext in ((dest,'m2bones'),(attach,'m2attach')):
            shutil.copyfile(source.with_suffix('.'+ext),out/f'attack_bow.{ext}')
        subprocess.run([local_export,out/'attack_bow.m2local',body,motion,'--once'],check=True,timeout=60)
        timings[str(race)] = dict(duration=struct.unpack_from('<f',dest.with_suffix('.m2bones').read_bytes(),24)[0],
                                 msa_duration=scalar(text,'MotionDuration'),release=scalar(event,'StartingTime'))
        locomotion[str(race)] = {};root_motion[str(race)] = {}
        for clip,script in LOCOMOTION.items():
            msa=pc_asset(f'{base}/bow/{script}.msa');text=msa.read_text(encoding='utf-8-sig')
            motion=pc_asset(canonical(prop(text,'MotionFileName'),base));sources.update((msa,motion))
            subprocess.run([local_export,out/f'{clip}.m2local',body,motion],check=True,timeout=60)
            dest=work/f'race{race}-{clip}.m2model';attach=work/f'hand{race}-{clip}.m2model'
            subprocess.run([skin,dest,body,motion,hair],check=True,timeout=60)
            subprocess.run([weapon,attach,body,motion,'--attach',sample,'equip_right','--attach',sample,'equip_left'],check=True,timeout=60)
            for source,ext in ((dest,'m2bones'),(attach,'m2attach')):
                shutil.copyfile(source.with_suffix('.'+ext),out/f'{clip}.{ext}')
            accumulation=list(map(float,next(iter(re.findall(r'(?m)^Accumulation[ \t]+([^\r\n]+)',text)),'0 0 0').split()))
            duration=scalar(text,'MotionDuration')
            locomotion[str(race)][clip]=dict(duration=struct.unpack_from('<f',dest.with_suffix('.m2bones').read_bytes(),24)[0],
                msa_duration=duration,accumulation=accumulation,
                speed=(accumulation[0]**2+accumulation[1]**2)**.5/duration)
            if script in ('walk','run'):
                profile=out/f'{clip}.m2root'
                subprocess.run([root_export,profile,body,motion],check=True,timeout=60)
                report=Path(str(profile)+'.json')
                root_motion[str(race)][clip]=json.loads(report.read_bytes());report.unlink()
    for name in ('arrow_01.msf','arrow_01.mse','arrow_01.mde','arrow_01.tga'):
        source = pc_asset('ymir work/pc/assassin/effect/'+name)
        sources.add(source)
        shutil.copyfile(source,ROOT/name)
    data = dict(format='m2ninja-bow-v6',timings=timings,locomotion=locomotion,root_motion=root_motion,idle_weights=[70,30],
                sources={p.relative_to(GAME).as_posix():sha(p) for p in sorted(sources)},
                reference_files={n:sha(ROOT/n) for n in sorted(REFERENCE_FILES)},
                files={n:sha(ROOT/n) for n in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')


def package_ninja_bow(archive):
    manifest = ROOT/'manifest.json'
    data = json.loads(manifest.read_bytes())
    if data['format']!='m2ninja-bow-v6' or set(data['files'])!=FILES:
        raise ValueError('Incomplete Ninja bow assets')
    for name,digest in data['files'].items():
        source = ROOT/name
        if source.is_symlink() or not source.resolve().is_relative_to(ROOT.resolve()) or sha(source)!=digest:
            raise ValueError('Modified Ninja bow resource: '+name)
        archive.write(source,'assets/ninja-bow/'+name)
    archive.write(manifest,'assets/ninja-bow/manifest.json')
    return dict(files=len(FILES),manifest_sha256=sha(manifest))


if __name__=='__main__':
    generate()
