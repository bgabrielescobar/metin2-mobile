"""Compare identical elapsed windows on the Android render thread, excluding startup and menu."""
import json
import math
from pathlib import Path
import re
from statistics import median
import sys


def stats(values):
    values=sorted(values)
    return dict(p50=median(values),p95=values[math.ceil(len(values)*.95)-1],
                p99=values[math.ceil(len(values)*.99)-1],mean=round(sum(values)/len(values),2))


def hud_counts(rows):
    if not any('hud_calls' in r or 'hud_batches' in r for r in rows):
        return None
    if not all(0 < r.get('hud_batches',0) <= r.get('hud_calls',0) for r in rows):
        raise ValueError('Missing or inconsistent HUD counters')
    calls = sum(r['hud_calls'] for r in rows)
    batches = sum(r['hud_batches'] for r in rows)
    return dict(submissions=calls, draws=batches, saved_pct=round(100*(calls-batches)/calls,2),
                calls_per_frame=stats([r['hud_calls'] for r in rows]),
                draws_per_frame=stats([r['hud_batches'] for r in rows]))


def window(folder):
    pid=json.loads((folder/'world.jsonl').read_bytes().splitlines()[0])['pid']
    rows=[]
    start=last=None
    pattern=re.compile(r'^\d+-\d+\s+(\d+):(\d+):(\d+\.\d+)\s+(\d+)\s+\d+\s+I\s+M2Frame\s*:')
    for line in (folder/'frames.log').read_text(encoding='utf8').splitlines():
        m=pattern.match(line)
        if not m or int(m[4])!=pid:
            continue
        clock=int(m[1])*3600+int(m[2])*60+float(m[3])
        if start is None:
            start=clock
        dt=(clock-start)%86400
        if last is not None and not 0<=dt-last<=2:
            raise ValueError(f'Log gap of {dt-last:.2f} seconds')
        if dt>=300:
            break
        last=dt
        if dt>=10:
            rows.append({k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',line)})
    if not rows or last<299:
        raise ValueError('Incomplete profile')
    return dict(frames=len(rows),hud=hud_counts(rows),intervals_per_second=round(len(rows)/290,2),
                render_thread_us={key:stats([r[key] for r in rows])
                for key in ('terrain','frame','shadows','actors','objects','trees','player','ui','update','prepare')},
                over50=sum(r['frame']>50000 for r in rows),over100=sum(r['frame']>100000 for r in rows))


if __name__=='__main__':
    print(json.dumps({p.name:window(p) for p in map(Path,sys.argv[1:])},indent=2))
