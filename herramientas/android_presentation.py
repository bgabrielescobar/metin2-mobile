"""Measure the game's displayed frames after the LAN movement test."""
import math
import re
import statistics
import subprocess
import time


def presented_times(output):
    # SurfaceFlinger --latency prints the refresh period then desired,
    # actual and ready timestamps. Zero and INT64_MAX are not presentations.
    times = []
    for line in output.splitlines():
        parts = line.split()
        if len(parts) == 3 and all(x.isdecimal() for x in parts):
            stamp = int(parts[1])
            if 0 < stamp < 2**63 - 1:
                times.append(stamp)
    return times


def summary(times):
    ordered = sorted(set(times))
    if len(ordered) < 2:
        raise ValueError('Insufficient presentation data')
    intervals = sorted(b-a for a,b in zip(ordered, ordered[1:]))
    seconds = (ordered[-1]-ordered[0])/1e9
    return dict(count=len(intervals), seconds=round(seconds,3),
                mean_fps=round(len(intervals)/seconds,2),
                median_ms=round(statistics.median(intervals)/1e6,3),
                p95_ms=round(intervals[math.ceil(.95*len(intervals))-1]/1e6,3),
                worst_ms=round(intervals[-1]/1e6,3),
                over_100ms=sum(dt>100_000_000 for dt in intervals))


def measure(phone):
    def read(*args):
        return subprocess.run([str(phone.adb), '-s', phone.serial, 'shell',
                               'dumpsys', 'SurfaceFlinger', *args],
                              capture_output=True, text=True, check=True, timeout=8).stdout

    layers = [s for s in read('--list').splitlines() if re.fullmatch(
        r'dev\.metin2local\.portable/dev\.metin2local\.portable\.GameActivity#\d+', s)]
    if len(layers) != 1:
        raise ValueError('Expected one game layer')
    def sample():
        return set(presented_times(read('--latency', layers[0])))
    previous = sample()
    if not previous:
        raise ValueError('Missing presentation history')
    start = max(previous)
    frames = {start}
    deadline = time.monotonic()+60
    while time.monotonic() < deadline:
        time.sleep(.65)
        current = sample()
        if not previous.intersection(current):
            raise ValueError('Presentation history gap')
        frames.update(t for t in current if t > start)
        previous = current
    if max(frames)-start < 59_000_000_000:
        raise ValueError('Presentation stopped')
    return summary(frames)
