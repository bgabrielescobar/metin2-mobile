"""Convert Ninja, Sura and Shaman cast poses from the local PC client."""
import json
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

from weapon_assets import PROJECT, GAME, RACES, attachment_bones, block, prop, canonical, disk_path, sha
from export_models import motion_properties

MASTER_SUFFIXES = ('_2', '_3', '_4')
SURA = {
    'swaeryeong': ('swaeryeong', ''),
    'yonggwon': ('yonggwon', ''),
    'gongpo': ('gongpo', ''),
    'gwigeom': ('gwigeom', ''),
    'jumagap': ('jumagap', ''),
    'pabeop': ('pabeop', ''),
    'maryeong': ('maryeong', ''),
    'hwayeom': ('hwayeom', ''),
    'muyeong': ('muyeong', ''),
    'heuksin': ('jumagap', ''),
    'tusok': ('maryeong', ''),
    'mahwan': ('geomhwan', ''),
    'dark_summon': ('dark_summon', ''),
    'dark_aura': ('dark_aura', ''),
}
NINJA = {clip: (clip, '') for clip in ('amseup', 'hwajo', 'eunhyeong', 'gyeonggong')}
SHAMAN = {
    'bipabu': ('shoot', ''),
    'noejeon': ('shoot', ''),
    'hosin': ('target', '_target'),
    'kwaesok': ('target', '_target'),
    'boho': ('me', '_target'),
    'gicheon': ('target', '_target'),
    'jeungryeok': ('me', '_target'),
    'jeongeop': ('target', '_target'),
}
SURA_CATALOG = {2: SURA, 6: SURA}
OTHER_CATALOG = {1: NINJA, 3: SHAMAN, 5: NINJA, 7: SHAMAN}
SURA_EXTRA_ICONS = ('invocar_01.tga','aura_01.tga')
DISPEL_BONES = {'charge': 'Bip01 L Finger1Nub', 'launch': 'Bip01 L Hand'}


def paths(catalog):
    files=[f'race{race}/{clip}.{ext}' for race, skills in catalog.items()
           for clip in {name for name, _ in skills.values()} for ext in ('m2bones', 'm2attach')]
    if catalog==SURA_CATALOG:
        files.extend(SURA_EXTRA_ICONS)
        files.extend(f'race{race}/pabeop-{phase}.m2attach'
                     for race in catalog for phase in DISPEL_BONES)
    return sorted(files)


def package_catalog(archive, folder, catalog):
    root = PROJECT / 'dependencias' / folder
    manifest = root / 'manifest.json'
    data = json.loads(manifest.read_bytes())
    if data['format'] != f'm2{folder}-v1' or set(data['files']) != set(paths(catalog)):
        raise ValueError(f'Invalid animation catalog: {folder}')
    for name, expected in data['files'].items():
        asset = root / name
        if asset.is_symlink() or not asset.resolve().is_relative_to(root.resolve()) or sha(asset) != expected:
            raise ValueError(f'Changed animation asset: {name}')
        archive.write(asset, f'assets/{folder}/{name}')
    archive.write(manifest, f'assets/{folder}/manifest.json')
    return dict(files=len(data['files']), manifest_sha256=sha(manifest))


def package_sura_skills(archive):
    return package_catalog(archive, 'sura-skills', SURA_CATALOG)


def package_ninja_shaman_skills(archive):
    folder = 'ninja-shaman-skills'
    report = package_catalog(archive, folder, OTHER_CATALOG)
    skills = {name: (name, '') for name in ('gungsin', 'charyun', 'sangong', 'gwangyeok', 'dokgigung')}
    skills['yeonsa'] = ('gwangyeok', '')
    shaman = {name: ('byeorak', '') for name in ('paeryong', 'byeorak')}
    catalog = {1: skills, 5: skills, 3: shaman, 7: shaman}
    with tempfile.TemporaryDirectory(dir=PROJECT / 'build') as scratch:
        root = Path(scratch) / 'tracks'
        generate(folder, catalog, root=root, work=Path(scratch) / 'conversion')
        for name in paths(catalog):
            archive.write(root / name, f'assets/{folder}/{name}')
        archive.write(root / 'manifest.json', f'assets/{folder}/ninja-offensive-manifest.json')
        report['ninja_offensive_tracks'] = len(paths(catalog))
    return report


def pc_asset(virtual_path):
    patch = GAME / 'client/assets/metin2_patch_etc' / virtual_path
    return patch if patch.is_file() else disk_path(virtual_path)


def dispel_grade_sources(msa, suffix):
    from game_audio_assets import sound_cues, soundpool_sample
    from pulse_effect_assets import expect, vector

    motion_script = msa.read_text(encoding='utf-8-sig')
    expect(motion_script, dict(MotionDuration=2., MotionEventDataCount=2))
    charge = block(motion_script, 'Event00')
    launch = block(motion_script, 'Event01')
    expect(charge, dict(MotionEventType=1, StartingTime=.292308, IndependentFlag=0,
                        AttachingEnable=1, FollowingEnable=1))
    expect(launch, dict(MotionEventType=6, StartingTime=1.189744, AttachingEnable=1))
    if (prop(charge, 'AttachingBoneName') != DISPEL_BONES['charge']
            or prop(launch, 'AttachingBoneName') != DISPEL_BONES['launch']
            or any(vector(charge, 'EffectPosition')) or any(vector(launch, 'FlyPosition'))):
        raise ValueError(f'Changed original Dispel attachments: {msa}')

    effect_root = 'ymir work/pc/sura/effect/'
    making = canonical(prop(charge, 'EffectFileName'))
    projectile = canonical(prop(launch, 'FlyFileName', prop(launch, 'flyfilename', '')))
    if (making != effect_root + f'pabeopsul{suffix}_making.mse'
            or projectile != effect_root + f'pabeop{suffix}_throw.msf'):
        raise ValueError(f'Changed original Dispel effect registration: {msa}')
    flight = disk_path(projectile)
    data = flight.read_text(encoding='utf-8-sig')
    expect(data, dict(SpreadingFlag=0, InitialVelocity=1500 if suffix == '_4' else 1000,
                      HomingFlag=1, HomingStartTime=0, HomingMaxAngle=180, Gravity=0,
                      BombRange=10, Range=10000, HitOnBackground=0, HitOnAnotherMonster=0,
                      PierceCount=0))
    attach = block(data, 'AttachData')
    expect(attach, dict(Type=1, FlyType=1, TailFlag=0))
    trail = prop(attach, 'AttachFile')
    impact = prop(data, 'BombEffect')
    if (vector(data, 'Acceleration') != (0., -100., 0.)
            or trail != f'pabeopsul{suffix}_throw.mse' or impact != f'pabeopsul{suffix}_blow.mse'):
        raise ValueError(f'Changed original Dispel projectile: {flight}')

    pack = canonical(prop(motion_script, 'MotionFileName')).split('/')[1]
    sound_pack = 'sound_m' if pack == 'pc' else 'sound2'
    assets = GAME / 'client/assets'
    cast_audio = assets / sound_pack / 'sound' / pack / 'sura/skill' / msa.with_suffix('.mss').name
    impact_audio = assets / 'sound_m/sound/pc/sura/effect' / f'{impact[:-4]}.mss'
    # PC ships an impact sound script only for the normal-grade MSE.
    scripts = (cast_audio, impact_audio) if impact_audio.is_file() else (cast_audio,)
    return {
        flight, disk_path(making), disk_path(effect_root + trail),
        disk_path(effect_root + impact), *scripts,
        *(soundpool_sample(name) for script in scripts for _, name in sound_cues(script)),
    }


def write_track(source, target, duration, allow_short_source=False):
    data = bytearray(source.read_bytes())
    frames, transforms, _, sampled_duration = struct.unpack_from('<IIff', data, 12)
    short_source = allow_short_source and 0 < duration - sampled_duration < 1 / 30
    if not short_source and abs(sampled_duration - duration) > .00001:
        # The PC motion script can end before the GR2. Keep the registered
        # segment only when its end is already a sampled frame.
        end_frame = round(duration * (frames - 1) / sampled_duration)
        end_time = end_frame * sampled_duration / (frames - 1)
        if not 1 <= end_frame < frames - 1 or abs(end_time - duration) > .00001:
            raise ValueError(f'Motion script clock disagrees with exported frames: {source.name}')
        struct.pack_into('<I', data, 12, end_frame + 1)
        struct.pack_into('<f', data, 24, duration)
        del data[32 + (end_frame + 1) * transforms * 64:]
    target.write_bytes(data)


def generate(folder, catalog, *, root=None, work=None):
    root = root or PROJECT / 'dependencias' / folder
    work = work or PROJECT / 'build' / (folder + '-conversion')
    work.mkdir(parents=True, exist_ok=True)
    skin = PROJECT / 'build/skin-export17/Release/m2_skin_export.exe'
    weapon = PROJECT / 'build/weapon-export15/Release/m2_weapon_export.exe'
    sample = GAME / 'client/assets/item/ymir work/item/weapon/00010.gr2'
    registration = GAME / 'client/assets/root/playersettingmodule.py'
    hands = attachment_bones(registration.read_text(encoding='utf-8-sig'))
    sources = {sample, registration}
    if catalog == SURA_CATALOG:
        settings = registration.read_text(encoding='utf-8-sig')
        if ('+6, "pabeop" + END_STRING + ".msa")' not in settings
                or 'EFFECT_AFFECT+32, "Bip01 Head", "d:/ymir work/pc/sura/effect/pabeop_loop.mse"' not in settings):
            raise ValueError('Changed original Dispel motion or affect registration')
        sources.add(pc_asset('ymir work/pc/sura/effect/pabeop_loop.mse'))
    for race, skills in catalog.items():
        script, pack, job = RACES[race]
        base = f'ymir work/{pack}/{job}'
        msm = GAME / 'client/assets/root/msm' / (script + '.msm')
        text = msm.read_text(encoding='utf-8-sig')
        body = disk_path(canonical(prop(block(text, 'ShapeData00'), 'Model', prop(text, 'BaseModelFileName')), base))
        hair = disk_path(canonical(prop(block(text, 'HairData00'), 'Model'), base))
        sources.update((msm, body, hair))
        tracks = {}
        for skill, (clip, base_suffix) in skills.items():
            variants = set()
            shared = skill in ('dark_summon', 'dark_aura')
            for suffix in (('',) if shared else (base_suffix, *MASTER_SUFFIXES)):
                location=f'{base}/skill/{skill}{suffix}.msa'
                msa=GAME/'client/assets/root'/location if shared else pc_asset(location)
                if skill == 'pabeop':
                    # The PC loader registers pc/pc2 after the patch packs and
                    # replaces duplicate entries with the last registration.
                    msa = disk_path(location)
                    sources.update(dispel_grade_sources(msa, suffix))
                motion_script = msa.read_text(encoding='utf-8-sig')
                location=canonical(prop(motion_script, 'MotionFileName'), base)
                motion=GAME/'client/assets/root'/location if shared else pc_asset(location)
                if skill=='dark_aura' and '+23, "dark_aura.msa")' not in registration.read_text(encoding='utf-8-sig'):
                    raise ValueError('Dark Aura motion registration changed')
                if skill=='dark_summon':
                    from pulse_effect_assets import expect, vector
                    if '+22, "dark_summon.msa")' not in registration.read_text(encoding='utf-8-sig'):
                        raise ValueError('Dark Summon motion registration changed')
                    expect(motion_script,dict(MotionDuration=2.2,MotionEventDataCount=2))
                    for i,event_time in enumerate((.7,1.45)):
                        event=block(motion_script,f'Event0{i}')
                        expect(event,dict(MotionEventType=1,StartingTime=event_time,IndependentFlag=0,
                                          AttachingEnable=0,FollowingEnable=0))
                        if canonical(prop(event,'EffectFileName'))!='ymir work/pc/sura/effect/jumagap.mse' or any(vector(event,'EffectPosition')):
                            raise ValueError('Dark Summon original cast effect changed')
                duration = motion_properties(motion_script)['msa_duration']
                variants.add((motion, duration))
                sources.update((msa, motion))
            if len(variants) != 1:
                raise ValueError(f'Skill has distinct grade motions: {race}/{skill}')
            track, = variants
            if tracks.setdefault(clip, track) != track:
                raise ValueError(f'Skills disagree on shared motion: {race}/{skill}')
        out = root / f'race{race}'
        out.mkdir(parents=True, exist_ok=True)
        attachments = [token for bone in hands[job] for token in ('--attach', sample, bone)]
        for clip, (motion, duration) in tracks.items():
            body_out = work / f'race{race}_{clip}.m2model'
            hand_out = work / f'hand{race}_{clip}.m2model'
            subprocess.run([skin, body_out, body, motion, hair], check=True, timeout=60)
            subprocess.run([weapon, hand_out, body, motion, *attachments],
                           check=True, timeout=60)
            # Dark Aura's MSA holds the cast state for 1.35 s; the GR2 poses end at 4/3 s.
            write_track(body_out.with_suffix('.m2bones'), out / f'{clip}.m2bones', duration, clip == 'dark_aura')
            write_track(hand_out.with_suffix('.m2attach'), out / f'{clip}.m2attach', duration, clip == 'dark_aura')
            if clip == 'pabeop':
                for phase, bone in DISPEL_BONES.items():
                    effect_out = work / f'race{race}_{clip}-{phase}.m2model'
                    subprocess.run([weapon, effect_out, body, motion, '--attach', sample, bone],
                                   check=True, timeout=60)
                    write_track(effect_out.with_suffix('.m2attach'),
                                out / f'{clip}-{phase}.m2attach', duration)
    if catalog==SURA_CATALOG:
        for name in SURA_EXTRA_ICONS:
            image=GAME/'client/assets/root/ymir work/ui/skill/sura'/name
            sources.update((image,image.with_suffix('.sub')))
            shutil.copyfile(image,root/name)
    data = dict(format=f'm2{folder}-v1', sources={p.relative_to(GAME).as_posix(): sha(p) for p in sorted(sources)},
                files={name: sha(root / name) for name in paths(catalog)})
    (root / 'manifest.json').write_text(json.dumps(data, indent=2) + '\n', encoding='utf-8')


if __name__ == '__main__':
    generate('sura-skills', SURA_CATALOG)
    generate('ninja-shaman-skills', OTHER_CATALOG)
