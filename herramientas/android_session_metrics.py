"""Audit Android world continuity and memory at a fixed resolution."""
from statistics import median
from android_presentation import summary


def memory_windows(rows, key, window=60):
    started, ended = rows[0]['seconds'], rows[-1]['seconds']
    all_values = [r[key] for r in rows]
    # Use equal time windows instead of comparing two single dumpsys snapshots.
    first = median(r[key] for r in rows if r['seconds'] < started + window)
    last = median(r[key] for r in rows if r['seconds'] > ended - window)
    return dict(first=all_values[0], last=all_values[-1], minimum=min(all_values),
                peak=max(all_values), first_minute=first, last_minute=last,
                delta_mib=round((last-first)/1024, 2))


def audit(rows, timestamps, report, duration=900):
    def check(condition, message):
        if not condition:
            raise ValueError(message)
    check(rows and 0 <= rows[0]['seconds'] <= 10, 'Missing initial sample')
    first, last = rows[0], rows[-1]
    check(last['seconds'] >= duration and len(rows) == report['records'], 'Short session')
    check(first['pid'] > 0 and first['map'] == report['map'], 'Initial session')
    network = first['seconds']
    for i, row in enumerate(rows):
        check(row['pid'] == first['pid'] and row['map'] == first['map'], 'Session changed')
        check(row['pss'] > 0 and row['native'] > 0, 'Invalid memory sample')
        if i:
            prev = rows[i-1]
            check(0 < row['seconds'] - prev['seconds'] <= 30, 'Sample gap')
            if 'scene_draws' in row:
                reset = row['terrain_generation'] != prev['terrain_generation']
                check(row['reloaded'] == reset, 'Unverified reload')
                if reset:
                    check(row['scene_draws'] > 0 and
                          (row['x'], row['y']) != (prev['x'], prev['y']), 'Invalid relocation')
                expected = prev['draws'] + row['scene_draws'] - (0 if reset else prev['scene_draws'])
                check(row['draws'] == expected, 'Draw accounting')
                reset_packets = reset and row['scene_packets'] < prev['scene_packets']
                received = row['scene_packets'] - (0 if reset_packets else prev['scene_packets'])
                check(row['packets'] == prev['packets'] + received, 'Packet accounting')
            check(row['draws'] > prev['draws'], 'Draws stalled')
            check(row['packets'] >= prev['packets'], 'Packets reset')
            if row['packets'] > prev['packets']:
                network = row['seconds']
            check(row['seconds'] - network <= 120, 'Network stalled')
            check(row['pressure'] >= prev['pressure'], 'Pressure counter reset')
    check(last['turns'] >= duration//6 and
          max(r['yaw'] for r in rows)-min(r['yaw'] for r in rows) > 10, 'Camera stalled')
    warnings = report['warnings']
    check([w['level'] for w in warnings] == ['RUNNING_LOW', 'RUNNING_CRITICAL']
          and all(w['accepted'] for w in warnings),
          'Missing trim warning')
    check(report['trim_events'] >= len(warnings), 'Trim callback missing')
    check(len(timestamps) >= 2 and timestamps == sorted(set(timestamps)), 'Invalid timestamps')
    check((timestamps[-1] - timestamps[0])/1e9 >= duration-2, 'Incomplete trace')
    result = dict(samples=len(rows), seconds=last['seconds'], draws=last['draws']-first['draws'],
                  packets=last['packets']-first['packets'], turns=last['turns'],
                  trim_events=report['trim_events'], idle_evictions=last['idle_evictions']-first['idle_evictions'],
                  pss_kib=memory_windows(rows, 'pss'), native_kib=memory_windows(rows, 'native'),
                  reloads=sum(bool(r.get('reloaded')) for r in rows),
                  death_samples=sum(bool(r.get('death_modal')) for r in rows),
                  trace_gaps=report['gaps'])
    # Never interpret a missing SurfaceFlinger segment as a very long frame.
    if not report['gaps']:
        result['presentation'] = summary(timestamps)
        result['over25'] = sum(b-a > 25_000_000 for a,b in zip(timestamps, timestamps[1:]))
    return result
