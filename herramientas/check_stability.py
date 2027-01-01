"""Verify continuity independently of the long-running emulator controller."""
import json
from pathlib import Path
from statistics import mean


def verify(rows, required=7200):
    def check(ok, message):
        if not ok:
            raise ValueError(message)
    check(rows and 0 <= rows[0]['seconds'] <= 10, 'missing start')
    first, last = rows[0], rows[-1]
    check(last['seconds'] >= required, 'short run')
    check(first['pid'] > 0 and first['map'] == 'metin2_map_a1', 'start')
    network = first['seconds']
    gaps = []
    menus = 0
    for i, row in enumerate(rows):
        check(row['pid'] == first['pid'] and row['map'] == first['map'], 'session changed')
        check(row['pss_kib'] > 0, 'memory')
        if i:
            prev = rows[i-1]
            gap = row['seconds'] - prev['seconds']
            check(0 < gap <= 90, 'sampling gap')
            gaps.append(gap)
            check(row['draws'] > prev['draws'], 'renderer stalled')
            check(row['packets'] >= prev['packets'], 'network reset')
            if row['packets'] > prev['packets']:
                network = row['seconds']
            check(row['seconds']-network <= 120, 'network stalled')
        if row['seconds'] >= 300*(menus+1):
            menus += 1
        check(row['menu_checks'] == menus, 'menu')
    check(menus >= required//300, 'menu coverage')
    mem = [r['pss_kib'] for r in rows]
    return dict(samples=len(rows), duration=last['seconds'], max_gap=max(gaps), menus=menus,
                pid=first['pid'], map=first['map'], draws=last['draws']-first['draws'],
                packets=last['packets']-first['packets'],
                pss_kib=dict(first=mem[0], minimum=min(mem), maximum=max(mem),
                             mean=round(mean(mem),1), last=mem[-1]))


if __name__ == '__main__':
    folder = Path(__file__).resolve().parents[1]/'build/qa303'
    rows = [json.loads(line) for line in (folder/'stability-samples.jsonl').read_text().splitlines()]
    report = json.loads((folder/'resultado-stability-live.json').read_text('utf8'))
    if not all(report.get(k) is True for k in ('success','android_qa_gate_removed',
                                              'temporary_accounts_characters_indexes_removed')):
        raise SystemExit('Live checks or cleanup failed')
    if not any(item.get('last_sample') == rows[-1] for item in report['results'].values()):
        raise SystemExit('Report does not match samples')
    output = json.dumps(verify(rows), indent=2)
    (folder/'continuity.json').write_text(output+'\n', encoding='utf8')
    print(output)
