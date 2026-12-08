"""Export original warrior offensive skill body and weapon tracks."""
import json
import re
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

from weapon_assets import PROJECT, GAME, RACES, block, prop, canonical, disk_path, sha

ROOT = PROJECT/'dependencias/pulso-espiritual'
CLIP = 'gigongcham'
EVENT = {'impact': .973236, 'window': .2, 'radius': 150., 'center': [0., -250., 50.]}


def package_offensive_motion(archive, root, clip, format_name, event_key, event_value, manifest_name):
    paths = set(motion_paths(clip))
    manifest = root/'manifest.json'
    data = json.loads(manifest.read_bytes())
    if data['format'] != format_name or data[event_key] != event_value or set(data['files']) != paths:
        raise ValueError(f'Catálogo de {clip} incompatible')
    for name, expected in data['files'].items():
        path = root/name
        if path.is_symlink() or not path.resolve().is_relative_to(root.resolve()) or sha(path) != expected:
            raise ValueError(f'Animación de {clip} alterada')
        archive.write(path, 'assets/offensive/'+name)
    archive.write(manifest, 'assets/offensive/'+manifest_name)
    return dict(files=len(paths), manifest_sha256=sha(manifest))


def package_pulse(archive):
    return package_offensive_motion(archive, ROOT, CLIP, 'm2pulse-v1', 'event', EVENT, 'pulse-manifest.json')


def motion_paths(clip):
    return sorted(f'race{race}/{clip}.{ext}' for race in (0, 4) for ext in ('m2bones', 'm2attach'))


def validate_hit(text, event_number, expected):
    hit = block(text, f'Event{event_number:02}')
    fields = {key: re.search(r'\b'+key+r'\s+([^\r\n]+)', hit).group(1).strip()
              for key in ('MotionEventType', 'EnableHitProcess', 'StartingTime', 'DuringTime', 'Radius', 'Position')}
    assert fields['MotionEventType'] == '4' and float(fields['EnableHitProcess']) == int(expected.get('hit_processing', True))
    assert [float(fields[k]) for k in ('StartingTime', 'DuringTime', 'Radius')] == [
        expected[k] for k in ('impact', 'window', 'radius')]
    assert list(map(float, fields['Position'].split())) == expected['center']


def generate_motion(root, work, clip, duration, events):
    root.mkdir(exist_ok=True)
    work.mkdir(exist_ok=True)
    skin = PROJECT/'build/skin-export17/Release/m2_skin_export.exe'
    weapon = PROJECT/'build/weapon-export15/Release/m2_weapon_export.exe'
    sample = GAME/'client/assets/item/ymir work/item/weapon/00010.gr2'
    source = {}
    for race in (0, 4):
        script, pack, job = RACES[race]
        base = f'ymir work/{pack}/{job}'
        msm = GAME/'client/assets/root/msm'/(script+'.msm')
        text = msm.read_text(encoding='utf-8-sig')
        body = disk_path(canonical(prop(block(text,'ShapeData00'),'Model',prop(text,'BaseModelFileName')),base))
        hair = disk_path(canonical(prop(block(text,'HairData00'),'Model'),base))
        msa = disk_path(f'{base}/skill/{clip}.msa')
        data = msa.read_text(encoding='utf-8-sig')
        for number, expected in events.items():
            validate_hit(data, number, expected)
        motion = disk_path(canonical(prop(data,'MotionFileName'),base))
        for path in (msa,motion,msm,body,hair):
            source[path.relative_to(GAME).as_posix()]=sha(path)
        dest = work/f'race{race}.m2model'
        arm = work/f'hand{race}.m2model'
        subprocess.run([skin,dest,body,motion,hair],check=True,capture_output=True,timeout=60)
        subprocess.run([weapon,arm,body,motion,'--attach',sample,'equip_right_hand'],check=True,capture_output=True,timeout=60)
        assert abs(struct.unpack_from('<f',dest.with_suffix('.m2bones').read_bytes(),24)[0]-duration)<.00001
        out = root/f'race{race}'
        out.mkdir(exist_ok=True)
        for converted in (dest.with_suffix('.m2bones'),arm.with_suffix('.m2attach')):
            shutil.copyfile(converted, out/(clip+converted.suffix))
    paths = motion_paths(clip)
    print(f'Exported {len(paths)} original pose and hand files for {clip}')
    return dict(sources=source, files={name: sha(root/name) for name in paths})


def package_body_warrior_motions(archive):
    """Convert the installed PC tracks and stream them into the Android archive."""
    records = {}
    with tempfile.TemporaryDirectory(dir=PROJECT/'build') as scratch:
        for clip, duration in (('samyeon', 1.333333), ('tanhwan', .8)):
            base = Path(scratch)/clip
            work = Path(scratch)/(clip+'-work')
            motion = generate_motion(base, work, clip, duration, {})
            for name in motion['files']:
                archive.write(base/name, 'assets/offensive/'+name)
            records[clip] = motion
    return records


def generate():
    motion = generate_motion(ROOT, PROJECT/'build/pulse-conversion62', CLIP, 1.666667, {2: EVENT})
    manifest = dict(format='m2pulse-v1', event=EVENT, **motion)
    (ROOT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')


if __name__=='__main__':
    generate()
