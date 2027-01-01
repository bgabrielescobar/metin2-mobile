"""Export the PC Assassin dualhand dagger motions for both Ninja models."""
import json
import re
import shutil
import struct
import subprocess

from class_skill_assets import pc_asset
from flat_effect_assets import block, scalar
from weapon_assets import PROJECT, GAME, RACES, canonical, disk_path, prop, sha

ROOT = PROJECT / 'dependencias/combos-dagas-ninja'
RACE_IDS = (1, 5)
CLIPS = ('attack_dagger', *(f'attack_dagger{i}' for i in range(2, 9)))
FILES = {f'race{race}/{clip}.{ext}' for race in RACE_IDS for clip in CLIPS
         for ext in ('m2bones', 'm2attach')}


def motion_timing(text):
    attacking = block(text, 'AttackingData')
    count = int(scalar(attacking, 'HitDataCount'))
    contacts = []
    for index in range(count):
        hit = block(attacking, f'HitData{index:02}')
        contacts.append(dict(begin=scalar(hit, 'AttackingStartTime'),
                             end=scalar(hit, 'AttackingEndTime'),
                             bone=prop(hit, 'AttackingBone')))
    contacts.sort(key=lambda hit: (hit['begin'], hit['bone']))
    if not 1 <= len(contacts) <= 2:
        raise ValueError('Unsupported dagger contacts')
    return dict(duration=scalar(text, 'MotionDuration'), impact=contacts[0]['begin'],
                pre=scalar(block(text, 'ComboInputData'), 'PreInputTime'),
                direct=scalar(block(text, 'ComboInputData'), 'DirectInputTime'),
                limit=scalar(block(text, 'ComboInputData'), 'InputLimitTime'),
                contacts=contacts,
                accumulation=[float(v) for v in re.findall(r'(?m)^Accumulation[ \t]+([^\r\n]+)', text)[0].split()])


def package_ninja_dagger(archive):
    manifest = ROOT / 'manifest.json'
    data = json.loads(manifest.read_bytes())
    if data['format'] != 'm2ninja-dagger-v1' or set(data['files']) != FILES:
        raise ValueError('Incomplete Ninja dagger catalog')
    for name, digest in data['files'].items():
        source = ROOT / name
        if source.is_symlink() or not source.resolve().is_relative_to(ROOT.resolve()) or sha(source) != digest:
            raise ValueError(f'Modified Ninja dagger motion: {name}')
        archive.write(source, 'assets/ninja-dagger-battle/' + name)
    archive.write(manifest, 'assets/ninja-dagger-battle/manifest.json')
    return dict(files=len(FILES), manifest_sha256=sha(manifest))


def generate():
    work = PROJECT / 'build/ninja-dagger-conversion'
    work.mkdir(parents=True, exist_ok=True)
    skin = PROJECT / 'build/skin-export17/Release/m2_skin_export.exe'
    weapon = PROJECT / 'build/weapon-export15/Release/m2_weapon_export.exe'
    sample = GAME / 'client/assets/item/ymir work/item/weapon/00010.gr2'
    registration = GAME / 'client/assets/root/playersettingmodule.py'
    section = registration.read_text(encoding='utf-8-sig').split('def __LoadGameAssassinEx(', 1)[1]
    section = section.split('## DUALHAND_SWORD BATTLE', 1)[1].split('## BOW BATTLE', 1)[0]
    if re.findall(r'chr\.MOTION_COMBO_ATTACK_(\d+),\s*"combo_(\d+)\.msa"', section) != [(str(i), f'{i:02}') for i in range(1, 9)]:
        raise ValueError('PC Ninja dagger registration changed')
    if re.findall(r'COMBO_TYPE_1, COMBO_INDEX_(\d+), chr\.MOTION_COMBO_ATTACK_(\d+)', section) != [(str(i), str(i)) for i in range(1, 5)]:
        raise ValueError('PC Ninja base combo changed')
    sources = {registration, sample}
    timings = {}
    clip_durations = {}
    for race in RACE_IDS:
        script, pack, job = RACES[race]
        base = f'ymir work/{pack}/{job}'
        msm = GAME / 'client/assets/root/msm' / (script + '.msm')
        text = msm.read_text(encoding='utf-8-sig')
        # MSM groups use the weapon exporter parser (separate from MSA scalar groups).
        from weapon_assets import block as msm_block
        body = disk_path(canonical(prop(msm_block(text, 'ShapeData00'), 'Model', prop(text, 'BaseModelFileName')), base))
        hair = disk_path(canonical(prop(msm_block(text, 'HairData00'), 'Model'), base))
        sources.update((msm, body, hair))
        race_timings = timings.setdefault(str(race), {})
        out = ROOT / f'race{race}'
        out.mkdir(parents=True, exist_ok=True)
        for step, clip in enumerate(CLIPS, 1):
            msa = pc_asset(f'{base}/dualhand_sword/combo_{step:02}.msa')
            text = msa.read_text(encoding='utf-8-sig')
            motion = pc_asset(canonical(prop(text, 'MotionFileName'), base))
            sources.update((msa, motion))
            timing = motion_timing(text)
            race_timings[clip] = timing
            dest = work / f'race{race}-{clip}.m2model'
            attach = work / f'hand{race}-{clip}.m2model'
            subprocess.run([skin, dest, body, motion, hair], check=True, timeout=60)
            subprocess.run([weapon, attach, body, motion, '--attach', sample, 'equip_right', '--attach', sample, 'equip_left'], check=True, timeout=60)
            shutil.copyfile(dest.with_suffix('.m2bones'), out / f'{clip}.m2bones')
            shutil.copyfile(attach.with_suffix('.m2attach'), out / f'{clip}.m2attach')
            clip_durations[f'{race}/{clip}'] = struct.unpack_from('<f', dest.with_suffix('.m2bones').read_bytes(), 24)[0]
    data = dict(format='m2ninja-dagger-v1', timings=timings, clip_durations=clip_durations,
                sources={p.relative_to(GAME).as_posix(): sha(p) for p in sorted(sources)},
                files={n: sha(ROOT / n) for n in sorted(FILES)})
    (ROOT / 'manifest.json').write_text(json.dumps(data, indent=2) + '\n', encoding='utf-8')


if __name__ == '__main__':
    generate()
