"""Audit live two-emulator stability. Both clients must share one host clock."""
import argparse
import hashlib
import json
from pathlib import Path

from check_full_resolution import audit, check
from check_stability import verify


def overlap(first, second, required):
    for rows in (first, second):
        start = rows[0]['host_time'] - rows[0]['seconds']
        for row in rows:
            check(abs(row['host_time'] - row['seconds'] - start) < .011, 'Clock jump')
            check(type(row['peers']) is int and 0 <= row['peers'] <= 1, 'Unexpected player count')
        check(any(row['peers'] for row in rows), 'No other player rendered')
    left = max(first[0]['host_time'], second[0]['host_time'])
    right = min(first[-1]['host_time'], second[-1]['host_time'])
    check(right - left >= required, 'Insufficient simultaneous coverage')
    for rows in (first, second):
        check(any(r['peers'] and left <= r['host_time'] <= right for r in rows),
              'Only rendered peer outside overlap')
    return round(right - left, 3)


def paired(apk, folders, required):
    with apk.open('rb') as stream:
        h = hashlib.sha256()
        for block in iter(lambda: stream.read(1048576), b''):
            h.update(block)
    digest = h.hexdigest()
    check(digest == apk.with_suffix('.apk.sha256').read_text().split()[0], 'Build mismatch')
    samples, identities, serials = [], [], []
    result = {}
    for folder, peer in (folders, folders[::-1]):
        rows = [json.loads(line) for line in (folder/'world.jsonl').read_bytes().splitlines()]
        report = json.loads((folder/'result.json').read_bytes())
        ready, done = [json.loads((folder/(p+'.json')).read_bytes()) for p in ('ready','finished')]
        check(ready['peer'] == done['peer'] == peer.name and ready['serial'] == done['serial']
              and ready['phase'] == 'ready' and done['phase'] == 'finished'
              and ready['at'] <= rows[0]['host_time'] < rows[-1]['host_time'] <= done['at'],
              'Pair identity or timing')
        serials.append(ready['serial'])
        identities.append(report['qa_accounts'][0]['qa_player_id'])
        continuity = verify(rows, required)
        summary = audit(rows, report, digest, required, True)
        summary.update(visible_samples=sum(r['peers'] == 1 for r in rows),
                       serial=ready['serial'], continuity=continuity)
        samples.append(rows)
        result[folder.name] = summary
    check(len(set(identities)) == len(set(serials)) == 2, 'Reused avatar or emulator')
    result['simultaneous_seconds'] = overlap(*samples, required)
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('apk', type=Path)
    parser.add_argument('folders', type=Path, nargs=2)
    parser.add_argument('--seconds', type=int, default=7200)
    args = parser.parse_args()
    result = paired(args.apk, args.folders, args.seconds)
    print(json.dumps(result, indent=2))
