"""Compare complete A1 runs. Character draws are not display presentation timestamps."""
import json
import re
from pathlib import Path
from statistics import median

BUILD = Path(__file__).resolve().parents[1]/'build'


def verify(ok, message):
    if not ok:
        raise ValueError(message)


def analyze(folder, tag):
    path = BUILD/folder
    report = json.loads((path/(tag+'.json')).read_bytes())
    expected = json.loads((path/'resultado-android.json').read_bytes())['apk']['sha256']
    verify(report['success'] and report['apk_sha256']==expected and report['android_qa_gate_removed']
           and report['temporary_accounts_characters_indexes_removed'] and report['cleanup_results']==[True], tag)
    rows = list(map(json.loads,(path/(tag+'-world.jsonl')).read_bytes().splitlines()))
    first, last = rows[0], rows[-1]
    verify(last==report['results']['android_world']['last_sample'] and first['seconds']<5 and
           last['seconds']>=1800 and last['menu_checks']>=6, 'Incomplete session')
    rates = []
    for row in rows:
        verify(row['pid']==first['pid'] and row['map']=='metin2_map_a1' and row['cells']==9 and
               row['collision_shapes']==1334, 'World changed')
    for a,b in zip(rows,rows[1:]):
        seconds=b['seconds']-a['seconds']
        verify(0<seconds<=90 and b['draws']>a['draws'] and b['packets']>=a['packets'], 'Discontinuity')
        if seconds>=20:
            rates.append((a['seconds'],(b['draws']-a['draws'])/seconds))
    verify(len(rates)>=50, 'Not enough samples')
    result = dict(seconds=last['seconds'], menu_checks=last['menu_checks'], samples=len(rows),
                  draws_sec=(last['draws']-first['draws'])/(last['seconds']-first['seconds']),
                  worst=min(rates,key=lambda item:item[1]), below50=sum(r<50 for _,r in rates),
                  windows=len(rates), median_mib=median(r['pss_kib'] for r in rows[1:])/1024)
    if folder in ('qa309','qa310','qa311'):
        counters=('render_intervals','render_over33','render_over50','render_over100',
                  'shadow_reuses','shadow_pressure_frames')
        for a,b in zip(rows,rows[1:]):
            verify(all(b[k]>=a[k] for k in counters),'Counters reset')
        result.update({k:last[k]-first[k] for k in counters})
        verify(result['render_intervals']>0 and result['shadow_reuses']<=result['shadow_pressure_frames'],
               'Invalid shadow counters')
        result['startup_counters']={k:first[k] for k in counters}
        result['session_counters']={k:last[k] for k in counters}
        result['peak_interval_ms']=last['render_peak_us']/1000
    return result


def slow_frames(log):
    # Use non-overlapping top-level CPU stages. These exclude present and
    # any intervening scheduling delays, so residual time has no assigned cause.
    stages = ('update','prepare','setup','shadows','terrain','objects','trees','actors',
              'player','water','probes','ui')
    sums = {k:0 for k in ('frame',*stages)}
    count = total = 0
    with log.open(encoding="utf8") as lines:
        for line in lines:
            if "M2Frame" not in line:
                continue
            values = {k:int(v) for k,v in re.findall(r"(\w+)=(\d+)",line)}
            if not sums.keys()<=values.keys() or not 0<values['frame']<=1000000:
                continue
            total += 1
            if values['frame']<=50000:
                continue
            count += 1
            for k in sums:
                sums[k] += values[k]
    verify(total>0, "No frame records")
    return dict(records=total, over50=count, mean_ms={k:v/count/1000 for k,v in sums.items()} if count else {})


if __name__=='__main__':
    results={'266':analyze('qa308','emu266b'),'267':analyze('qa309','emu267')}
    for tag in ('balanced','balanced2','balanced3'):
        path=BUILD/'qa309'/(tag+'.json')
        if not path.exists():
            continue
        run=json.loads(path.read_bytes())
        if run['success']:
            results[tag]=analyze('qa309',tag)
        else:
            if tag=='balanced2':
                recovered=json.loads((BUILD/'qa309-recovery.json').read_bytes())
                verify(recovered['recovery_success'] and recovered['android_gate_nonce']==run['android_gate_nonce']
                       and recovered['android_qa_gate_removed'] and recovered['temporary_accounts_characters_indexes_removed'],
                       'Recovery unverified')
                results[tag]=dict(success=False,recovered=True,error=run['error_code'])
                continue
            verify(run['android_qa_gate_removed'] and run['cleanup_results']==[True]
                   and run['temporary_accounts_characters_indexes_removed'], 'Check failed-run cleanup')
            results[tag]=dict(success=False,error=run['error_code'],
                              elapsed=run.get('android_failure_diagnostics',{}).get('elapsed'))
    results['log_sample']=slow_frames(BUILD/'qa309/frame.log')
    (BUILD/'qa309/performance.json').write_text(json.dumps(results,indent=2)+'\n',encoding='utf8')
    print(results)
