"""Summarize M2Frame logcat captures in ms. Use one uninterrupted world visit."""
import argparse
import json
import re
import statistics
from pathlib import Path

STAGES = ('update', 'prepare', 'shadows', 'terrain', 'objects', 'trees',
          'actors', 'player', 'water', 'probes', 'ui')


def summarize(lines, warmup=4):
    frames = []
    for line in lines:
        if 'M2Frame' not in line or 'frame=' not in line:
            continue
        row = {key: int(value) for key, value in re.findall(r'(\w+)=(\d+)', line)}
        if not all(key in row for key in ('frame', *STAGES)):
            raise ValueError('Incomplete frame record')
        frames.append(row)
    if warmup < 0 or len(frames) < warmup + 2:
        raise ValueError('Not enough consecutive frames')
    # The interval logged on the next draw covers this draw and presentation.
    # Up to 1.0.207 the world GL setup was part of the shadows timer.
    separate = 'setup' in frames[0]
    if any(('setup' in row) != separate for row in frames):
        raise ValueError('Mixed world setup timers')
    details = []
    for total, parts in [('ui', ('effects', 'indicators', 'controls')),
                         ('prepare', ('camera', 'collect', 'stream', 'pose')),
                         ('actors', ('sky', 'ground_items', 'characters')),
                         ('probes', ('after_scene', 'markers', 'routes', 'target_test')),
                         ('effects', ('skills', 'experience', 'before_hud'))]:
        enabled = any(key in frames[0] for key in parts)
        for row in frames:
            if any((key in row) != enabled for key in parts):
                raise ValueError(f'Incomplete {total} timers')
            if enabled and sum(row[key] for key in parts) != row.get(total):
                raise ValueError(f'Inconsistent {total} timers')
        if enabled:
            details.extend(parts)
    samples = []
    for i in range(warmup, len(frames) - 1):
        sample = {key: frames[i][key] for key in STAGES}
        if separate:
            sample['setup'] = frames[i]['setup']
        duration = frames[i+1]['frame']
        outside = duration - sum(sample.values())
        if duration <= 0 or outside < 0:
            raise ValueError('Inconsistent time interval')
        if separate:
            sample['setup_and_shadows'] = sample['setup'] + sample['shadows']
        sample.update((key, frames[i][key]) for key in details)
        samples.append(dict(frame=duration, **sample, outside=outside))
    # Nearest rank keeps the tail tied to an observed frame, even on short runs.
    durations = sorted(row['frame'] for row in samples)
    rank = (95 * len(samples) + 99) // 100
    return dict(count=len(samples), warmup=warmup,
                mean_fps=round(1_000_000 * len(samples) / sum(durations), 2),
                p95_frame_ms=durations[rank - 1] / 1000,
                worst_frame_ms=durations[-1] / 1000,
                worst_breakdown_ms={key: value/1000 for key,value in
                                    max(samples,key=lambda row:row['frame']).items()},
                peak_ms={key:max(row[key] for row in samples)/1000 for key in samples[0]},
                over_100ms=sum(value > 100_000 for value in durations),
                median_ms={key: round(statistics.median(row[key] for row in samples)/1000, 3)
                           for key in samples[0]})


def summarize_combo(frames, strikes):
    """Measure only frames logged during a single attack sequence (logcat threadtime)."""
    events = [line for line in strikes if 'M2Strike:' in line]
    if not events:
        raise ValueError('Missing strike records')
    # Both tags are written by the rendering thread. Match date, time, PID and TID
    # so that unrelated visits and background tasks never enter the sample.
    def stamp(line):
        date, time, pid, tid = line.split()[:4]
        return (date, time), (pid, tid)

    start, thread = stamp(events[0])
    end, _ = stamp(events[-1])
    if start >= end or any(stamp(line)[1] != thread for line in events):
        raise ValueError('Ambiguous strike interval')
    selected = []
    for line in frames:
        if 'M2Frame' not in line or 'frame=' not in line:
            continue
        when, source = stamp(line)
        if source == thread and start <= when <= end:
            selected.append(line)
    result = summarize(selected, warmup=0)
    result['impacts'] = [int(step) for line in events if 'result=impact' in line
                         for step in re.findall(r'\bstep=(\d+)', line)]
    result['late'] = sum('result=late' in line for line in events)
    result['rejections'] = sum('motion_rejected' in line for line in events)
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    options = parser.add_mutually_exclusive_group()
    options.add_argument('--warmup', type=int, default=4)
    options.add_argument('--strikes', type=Path, help='M2Strike log for one combo in the same capture')
    args = parser.parse_args()
    lines = args.log.read_text(encoding='utf-8-sig').splitlines()
    if args.strikes:
        result = summarize_combo(lines, args.strikes.read_text(encoding='utf-8-sig').splitlines())
    else:
        result = summarize(lines, args.warmup)
    print(json.dumps(result, indent=2))
