"""Export the two PC Ninja bow attack clips, hand tracks and original arrow mesh."""
import json
import re
import shutil
import struct
import subprocess

from class_skill_assets import pc_asset
from flat_effect_assets import block, scalar
from weapon_assets import GAME, PROJECT, RACES, canonical, disk_path, prop, sha

ROOT = PROJECT/'dependencias/ataque-arco-ninja'
FILES = {f'race{race}/attack_bow.{ext}' for race in (1,5) for ext in ('m2bones','m2attach')}
FILES |= {'arrow_01.msf','arrow_01.mse','arrow_01.mde','arrow_01.tga'}


def generate():
    work = PROJECT/'build/ninja-bow-conversion'
    work.mkdir(parents=True,exist_ok=True)
    ROOT.mkdir(parents=True,exist_ok=True)
    skin = PROJECT/'build/skin-export17/Release/m2_skin_export.exe'
    weapon = PROJECT/'build/weapon-export15/Release/m2_weapon_export.exe'
    sample = GAME/'client/assets/item/ymir work/item/weapon/00010.gr2'
    registration = GAME/'client/assets/root/playersettingmodule.py'
    section = registration.read_text(encoding='utf-8-sig').split('def __LoadGameAssassinEx(',1)[1]
    section = section.split('## BOW BATTLE',1)[1].split('##',1)[0]
    if not re.search(r'chr\.MOTION_COMBO_ATTACK_1,\s*"attack.msa"',section):
        raise ValueError('PC bow combo registration changed')
    sources = {sample,registration}
    timings = {}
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
        timings[str(race)] = dict(duration=struct.unpack_from('<f',dest.with_suffix('.m2bones').read_bytes(),24)[0],
                                 msa_duration=scalar(text,'MotionDuration'),release=scalar(event,'StartingTime'))
    for name in ('arrow_01.msf','arrow_01.mse','arrow_01.mde','arrow_01.tga'):
        source = pc_asset('ymir work/pc/assassin/effect/'+name)
        sources.add(source)
        shutil.copyfile(source,ROOT/name)
    data = dict(format='m2ninja-bow-v1',timings=timings,
                sources={p.relative_to(GAME).as_posix():sha(p) for p in sorted(sources)},
                files={n:sha(ROOT/n) for n in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')


def package_ninja_bow(archive):
    manifest = ROOT/'manifest.json'
    data = json.loads(manifest.read_bytes())
    if data['format']!='m2ninja-bow-v1' or set(data['files'])!=FILES:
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
