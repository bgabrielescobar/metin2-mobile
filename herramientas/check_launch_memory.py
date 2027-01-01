"""Verify archived memory, wall and endurance results for the Android emulator."""
import hashlib
import json
from pathlib import Path
from statistics import median

BUILD = Path(__file__).resolve().parents[1]/'build'
QA = BUILD/'qa308'


def require(value, label):
    if not value:
        raise ValueError(label)


def read(filename):
    return json.loads(filename.read_bytes())


def report(tag, version):
    folder = BUILD/('qa307' if version==265 else 'qa308')
    digest = read(folder/'resultado-android.json')['apk']['sha256']
    data = read(QA/(tag+'.json'))
    require(data['apk_sha256']==digest and data['success'] and data['android_qa_gate_removed']
            and data['cleanup_results']==[True] and data['temporary_accounts_characters_indexes_removed'],tag)
    return data['results']['android_world']


def series(tag, phase):
    path = QA/(tag+'-'+phase+'.jsonl')
    rows = [json.loads(line) for line in path.read_bytes().splitlines()]
    require(rows and all(r['pss_kib']>0 for r in rows), path)
    return rows


def check(tag, version, duration):
    run = report(tag,version)
    launch = series(tag,'launch')
    world = series(tag,'world')
    first, last = world[0], world[-1]
    require(first['seconds']<5 and last['seconds']>=duration and last==run['last_sample'],tag)
    require(len(launch)>=10 and launch[0]['seconds']<5 and
            all(0 < b['seconds']-a['seconds']<5 for a,b in zip(launch,launch[1:])),tag)
    for r in world:
        require(r['pid']==first['pid'] and r['cells']==9 and r['collision_shapes']==1334
                and r['map']=='metin2_map_a1',tag)
    for a,b in zip(world,world[1:]):
        require(0<b['seconds']-a['seconds']<90 and b['draws']>a['draws']
                and b['packets']>=a['packets'],tag)
    require(last['menu_checks']>=duration//300,tag)
    return dict(launch_samples=len(launch), max_sample_mib=max(r['pss_kib'] for r in launch+[first])/1024,
                first_world_mib=first['pss_kib']/1024, duration=last['seconds'], samples=len(world),
                median_after_10s_mib=median(r['pss_kib']/1024 for r in world if r['seconds']>=10),
                final_mib=last['pss_kib']/1024, menu_checks=last['menu_checks'],
                draws_per_second=(last['draws']-first['draws'])/(last['seconds']-first['seconds']))


def main():
    for folder in (BUILD/'qa307',QA):
        h=hashlib.sha256()
        with (folder/'Metin2-Base-Android.apk').open('rb') as f:
            for chunk in iter(lambda:f.read(1024*1024),b''):
                h.update(chunk)
        require(h.hexdigest()==read(folder/'resultado-android.json')['apk']['sha256'],folder)
    runs={tag:check(tag,v,d) for tag,v,d in [('emu265',265,90),('emu265b',265,90),
                                              ('emu266',266,90),('emu266b',266,1800)]}
    wall=report('wall',266)
    points=wall['points']
    contact,slide,escape=(points[k] for k in ('contact','slide','escape'))
    require(contact['stick_wall_property']==slide['stick_wall_property']==3995624896 and
            slide['stick_wall_contacts']>contact['stick_wall_contacts']>0 and contact['stick_blocks']>0 and
            all(39<=wall['face']-r['local_x']<=65 for r in (contact,slide)) and
            slide['local_y']>contact['local_y']+15 and escape['local_x']<slide['local_x']-35 and
            all(not p['stick_held'] and not p['stick_driving'] for p in points.values()),'wall')
    results=dict(device='Android 34 x86_64 emulator',runs=runs,wall=wall)
    (QA/'summary.json').write_text(json.dumps(results,indent=2)+'\n',encoding='utf8')
    print(json.dumps(runs,indent=2))


if __name__=='__main__':
    main()
