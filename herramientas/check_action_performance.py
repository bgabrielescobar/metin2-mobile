"""Associate each start-to-start interval with the preceding render work."""
import json
import re
import sys
from pathlib import Path
from statistics import median
from collections import Counter

ROOT=Path(__file__).resolve().parents[1]/'build/qa311'
STAGES='update prepare setup shadows terrain objects trees actors player water probes ui'.split()


def intervals(lines):
    previous=None
    for line in lines:
        if 'M2Frame' not in line:
            continue
        values={k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',line)}
        if not all(k in values for k in ['frame']+STAGES):
            previous=None
            continue
        duration=values['frame']
        if previous is not None and duration>0:
            # Do not blame a stage when samples are missing or from another scene.
            stages={k:previous[k] for k in STAGES}
            gap=duration-sum(stages.values())
            if gap>=-100 and duration<=1000000:
                stages['unattributed']=max(0,gap)
                yield duration,stages
        previous=values


def analyze(tag):
    report=json.loads((ROOT/(tag+'.json')).read_bytes())
    if not (report.get('android_qa_gate_removed') and report.get('temporary_accounts_characters_indexes_removed')):
        raise ValueError('Incomplete cleanup '+tag)
    with (ROOT/(tag+'.frames')).open(encoding='utf8') as f:
        pairs=list(intervals(f))
    if not pairs:
        raise ValueError('No frame records '+tag)
    times=sorted(d for d,_ in pairs)
    return dict(success=report['success'],error=report.get('error_code'),sha256=report['apk_sha256'],
        records=len(times),median_ms=median(times)/1000,p95_ms=times[(95*len(times)-1)//100]/1000,
        peak_ms=times[-1]/1000,over50=sum(t>50000 for t in times),over100=sum(t>100000 for t in times),
        median_objects_ms=median(row['objects'] for _,row in pairs)/1000,
        largest_stage_over50=dict(Counter(max(row,key=row.get) for d,row in pairs if d>50000)))


if __name__=='__main__':
    print(json.dumps({tag:analyze(tag) for tag in sys.argv[1:]},indent=2))
