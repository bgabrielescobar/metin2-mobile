"""Audit a 2280x1080 A1 run. Never join disjoint SurfaceFlinger sample windows."""
import argparse
import hashlib
import json
import math
from pathlib import Path
from statistics import median


def check(predicate, message):
    if not predicate:
        raise ValueError(message)


def audit(rows, report, digest, seconds, optimized):
    check(report['success'] and report['apk_sha256']==digest and report['cleanup_results']==[True]
          and report['android_qa_gate_removed'] and report['temporary_accounts_characters_indexes_removed'],
          'Incorrect APK, unsuccessful session or incomplete cleanup')
    check(len(rows)>=2 and rows[-1]==report['results']['android_world']['last_sample'], 'Missing samples')
    first,last=rows[0],rows[-1]
    check(first['seconds']<10 and last['seconds']>=seconds and last['menu_checks']>=seconds//300,
          'Incomplete time or menus')
    check(first['pid']>0, 'Missing process')
    rates=[]
    timestamps=set()
    windows=[]
    delays=[]
    for row in rows:
        check(row['pid']==first['pid'] and row['surface']==[2280,1080]
              and row['cells']==9 and row['map']=='metin2_map_a1'
              and row['collision_shapes']==first['collision_shapes']>0, 'Changed process, scene or surface')
        check(row['dynamic_shadow_errors']==0,'Shadow failure')
        if optimized:
            considered=row['scene_indices_considered']
            submitted=row['scene_indices_submitted']
            # The engine visits each of the nine cells once per terrain pass.
            # A visible cell always submits one or more whole 3072-index bands.
            check(considered==(row['scene_draws']+row['scene_cells_culled'])*98304
                  and considered%(9*98304)==0 and submitted%3072==0
                  and 0<row['scene_draws']*3072<=submitted<=row['scene_draws']*98304,
                  'Invalid terrain counters')
        stamps=row.get('present_ns',[])
        if len(stamps)>1:
            check(all(a<b for a,b in zip(stamps,stamps[1:])), 'Non-monotonic presentation times')
            if any(t in timestamps for t in stamps):
                continue
            timestamps.update(stamps)
            windows.append(1e9*(len(stamps)-1)/(stamps[-1]-stamps[0]))
            delays.extend((b-a)/1e6 for a,b in zip(stamps,stamps[1:]))
    counters=['draws','scene_draws','packets','render_intervals','render_over33','render_over50','render_over100']
    if optimized:
        counters+=['scene_indices_submitted','scene_indices_considered','scene_cells_culled','render_stalls']
    for a,b in zip(rows,rows[1:]):
        dt=b['seconds']-a['seconds']
        check(0<dt<=90 and b['draws']>a['draws'] and all(b[k]>=a[k] for k in counters),'Gap or reset')
        check(b['scene_draws']>a['scene_draws'] and
              0<=b['render_over100']-a['render_over100']<=b['render_over50']-a['render_over50']
              <=b['render_over33']-a['render_over33']<=b['render_intervals']-a['render_intervals'],
              'Invalid interval or scene delta')
        if dt>=20:
            rates.append((b['draws']-a['draws'])/dt)
    delta={k:last[k]-first[k] for k in counters}
    check(rates and delta['packets']>0 and 0<=delta['render_over100']<=delta['render_over50']
          <=delta['render_over33']<=delta['render_intervals'] and delta['render_intervals']>0,'Invalid interval counts')
    pss=[r['pss_kib']/1024 for r in rows[1:]]
    result=dict(duration_s=last['seconds'],samples=len(rows),surface=first['surface'],menu_checks=last['menu_checks'],
                retries=last['read_retries'],apk_sha256=digest,delta=delta,
                draws_per_s=round(delta['draws']/(last['seconds']-first['seconds']),2),
                worst_window_draws_per_s=round(min(rates),2),windows_below_50=sum(v<50 for v in rates),
                pss_median_mib=round(median(pss),2),pss_peak_mib=round(max(pss),2),
                pss_end_minus_second_mib=round(pss[-1]-pss[0],2),
                over50_per_1000=round(delta['render_over50']*1000/delta['render_intervals'],3),
                present_windows=len(windows))
    if windows:
        result.update(present_window_median_fps=round(median(windows),2),
                      present_samples=len(delays),present_p95_ms=round(sorted(delays)[math.ceil(.95*len(delays))-1],3))
    if optimized:
        check(0<delta['scene_indices_submitted']<=delta['scene_indices_considered'],'Missing terrain')
        passes=delta['scene_indices_considered']//(9*98304)
        result.update(terrain_passes=passes,
                      terrain_draws_per_pass=round(delta['scene_draws']/passes,3),
                      indices_per_pass=round(delta['scene_indices_submitted']/passes,1),
                      avoided_indices_pct=round(100*(1-delta['scene_indices_submitted']/delta['scene_indices_considered']),2),
                      stall_peak_us=last['render_stall_peak_us'])
    return result


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('apk',type=Path)
    parser.add_argument('folder',type=Path)
    parser.add_argument('--seconds',type=int,required=True)
    parser.add_argument('--optimized',action='store_true')
    opt=parser.parse_args()
    with opt.apk.open('rb') as f:
        h=hashlib.sha256()
        for block in iter(lambda:f.read(1024*1024),b''):
            h.update(block)
    check(h.hexdigest()==opt.apk.with_suffix('.apk.sha256').read_text().split()[0],'Invalid local digest')
    rows=[json.loads(line) for line in (opt.folder/'world.jsonl').read_bytes().splitlines()]
    report=json.loads((opt.folder/'result.json').read_bytes())
    result=audit(rows,report,h.hexdigest(),opt.seconds,opt.optimized)
    print(json.dumps(result,indent=2))
    (opt.folder/'summary.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf8')
