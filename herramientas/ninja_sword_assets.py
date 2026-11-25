"""Export the PC Assassin onehand sword motions for both Ninja models."""
import json
import re
import shutil
import struct
import subprocess

from class_skill_assets import pc_asset
from flat_effect_assets import block, scalar
from weapon_assets import PROJECT, GAME, RACES, canonical, disk_path, prop, sha

ROOT = PROJECT / 'dependencias/combos-espada-ninja'
RACE_IDS = (1, 5)
CLIPS = ('attack', *(f'attack{i}' for i in range(2, 8)))
FILES = {f'race{race}/{clip}.{ext}' for race in RACE_IDS for clip in CLIPS
         for ext in ('m2bones', 'm2attach')}


def motion_timing(text):
    # The final attack has no weapon HitData; it uses an attacking sphere event.
    impact = float(scalar(block(text, 'AttackingData'), 'AttackingStartTime'))
    if not impact:
        event = block(block(text, 'MotionEventData'), 'Event00')
        if int(scalar(event, 'MotionEventType')) != 4:
            raise ValueError('Unknown Ninja final attack event')
        impact = float(scalar(event, 'StartingTime'))
    return dict(duration=float(scalar(text, 'MotionDuration')), impact=impact,
                pre=float(scalar(block(text, 'ComboInputData'), 'PreInputTime')),
                direct=float(scalar(block(text, 'ComboInputData'), 'DirectInputTime')),
                limit=float(scalar(block(text, 'ComboInputData'), 'InputLimitTime')),
                accumulation=[float(v) for v in next(iter(re.findall(r'(?m)^Accumulation[ \t]+([^\r\n]+)', text)), '0 0 0').split()])


def package_ninja_sword(archive):
    manifest = ROOT / 'manifest.json'
    data = json.loads(manifest.read_bytes())
    if data['format'] != 'm2ninja-sword-v1' or set(data['files']) != FILES:
        raise ValueError('Incomplete Ninja sword catalog')
    for name, digest in data['files'].items():
        source = ROOT / name
        if source.is_symlink() or not source.resolve().is_relative_to(ROOT.resolve()) or sha(source) != digest:
            raise ValueError(f'Modified Ninja sword motion: {name}')
        archive.write(source, 'assets/ninja-sword-battle/' + name)
    archive.write(manifest, 'assets/ninja-sword-battle/manifest.json')
    return dict(files=len(FILES), manifest_sha256=sha(manifest))


def generate():
    work = PROJECT / 'build/ninja-sword-conversion'
    work.mkdir(parents=True, exist_ok=True)
    skin = PROJECT / 'build/skin-export17/Release/m2_skin_export.exe'
    weapon = PROJECT / 'build/weapon-export15/Release/m2_weapon_export.exe'
    sample = GAME / 'client/assets/item/ymir work/item/weapon/00010.gr2'
    registration = GAME / 'client/assets/root/playersettingmodule.py'
    section = registration.read_text(encoding='utf-8-sig').split('def __LoadGameAssassinEx(', 1)[1]
    section = section.split('## ONEHAND_SWORD BATTLE', 1)[1].split('## DUALHAND_SWORD BATTLE', 1)[0]
    if re.findall(r'chr\.MOTION_COMBO_ATTACK_(\d+),\s*"combo_(\d+)\.msa"', section) != [(str(i), f'{i:02}') for i in range(1, 8)]:
        raise ValueError('PC Ninja sword registration changed')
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
        out = ROOT / f'race{race}'
        out.mkdir(parents=True, exist_ok=True)
        for step, clip in enumerate(CLIPS, 1):
            msa = pc_asset(f'{base}/onehand_sword/combo_{step:02}.msa')
            text = msa.read_text(encoding='utf-8-sig')
            motion = pc_asset(canonical(prop(text, 'MotionFileName'), base))
            sources.update((msa, motion))
            timing = motion_timing(text)
            if timings.setdefault(clip, timing) != timing:
                raise ValueError(f'Ninja model timings differ: {clip}')
            dest = work / f'race{race}-{clip}.m2model'
            attach = work / f'hand{race}-{clip}.m2model'
            subprocess.run([skin, dest, body, motion, hair], check=True, timeout=60)
            subprocess.run([weapon, attach, body, motion, '--attach', sample, 'equip_right'], check=True, timeout=60)
            shutil.copyfile(dest.with_suffix('.m2bones'), out / f'{clip}.m2bones')
            shutil.copyfile(attach.with_suffix('.m2attach'), out / f'{clip}.m2attach')
            clip_durations[f'{race}/{clip}'] = struct.unpack_from('<f', dest.with_suffix('.m2bones').read_bytes(), 24)[0]
    data = dict(format='m2ninja-sword-v1', timings=timings, clip_durations=clip_durations,
                sources={p.relative_to(GAME).as_posix(): sha(p) for p in sorted(sources)},
                files={n: sha(ROOT / n) for n in sorted(FILES)})
    (ROOT / 'manifest.json').write_text(json.dumps(data, indent=2) + '\n', encoding='utf-8')


if __name__ == '__main__':
    generate()
