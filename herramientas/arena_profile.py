"""Read-only Android arena samples. Never inject touches or change the package."""
import argparse
from datetime import datetime, timezone
import json
from pathlib import Path
import re
import subprocess
from types import SimpleNamespace

from android_presentation import measure

PACKAGE='dev.metin2local.portable'


def snapshot(phone):
    def read(*args):
        return subprocess.check_output([str(phone.adb),'-s',phone.serial,'shell',*args],
                                       text=True,timeout=10,encoding='utf8').strip()
    pid=int(read('pidof',PACKAGE))
    def state(name):
        return json.loads(read('run-as',PACKAGE,'cat','files/'+name+'.json'))
    panel=state('original-resources')
    w=state('world-state')
    if (panel.get('process_id')!=pid or panel.get('page')!=4 or not w.get('secure') or
            not w.get('terrain_loaded') or not w.get('world_entered') or
            w.get('map_name') not in ('metin2_map_t3','metin2_map_t4') or 'war_board' not in panel):
        raise ValueError('outside the arena or scoreboard hidden')
    pss=re.search(r'TOTAL PSS:\s*(\d+)',read('dumpsys','meminfo',str(pid)))
    if not pss:
        raise ValueError('no total PSS')
    return dict(utc=datetime.now(timezone.utc).isoformat(),pid=pid,surface=panel['surface'],
                map=w['map_name'],points=[panel['war_ours'],panel['war_theirs']],
                carrying=panel['war_carrier'],pss_kib=int(pss[1]),
                draws=w.get('character_draws'),water_frames=w.get('water_frames'),
                scene_texture_bytes=w.get('scene_texture_bytes'),scene_geometry_bytes=w.get('scene_geometry_bytes'))


def sample(phone):
    start=snapshot(phone)
    frames=measure(phone)
    end=snapshot(phone)
    if any(start[k]!=end[k] for k in ('pid','surface','map')):
        raise ValueError('process, surface or arena changed')
    return dict(start=start,end=end,frames=frames)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--adb',required=True,type=Path)
    parser.add_argument('--serial',required=True)
    parser.add_argument('--output',required=True,type=Path)
    parser.add_argument('--minutes',type=int,choices=range(1,61),default=1)
    args=parser.parse_args()
    phone=SimpleNamespace(adb=args.adb,serial=args.serial)
    with args.output.open('x',encoding='utf8') as stream:
        for _ in range(args.minutes):
            row=sample(phone)
            print(json.dumps(row),file=stream,flush=True)
            print(row['frames'],flush=True)
