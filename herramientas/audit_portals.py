"""Reconcile offline destinations, LAN transfers and Android evidence for one APK."""
import argparse
import json
from pathlib import Path
from portal_live_smoke import PORTALS, world


def audit(folder):
    build = world.PROJECT / 'build'
    def read(path):
        return json.loads(path.read_bytes())

    routes = read(build / 'regions/verification.json')['portals']
    apk = read(build / 'resultado-android.json')['apk']['sha256']
    seen = set()
    for key, fixture in PORTALS.items():
        matches = [p for p in routes if p['origin'] == fixture.start[2]
                   and tuple(p['goal']) == fixture.destination]
        if len(matches) != 1 or 'key' in matches[0]:
            raise ValueError('Duplicate or unknown warp: ' + key)
        route = matches[0]
        route['key'] = key
        for device in ('host', 'android'):
            path = folder / ('phone' if device == 'android' else '') / (key + '.json')
            if device == 'host' and not path.exists():
                path = folder / 'extra' / path.name
            if not path.exists():
                continue
            data = read(path)
            state = data['results'].get(device + '_world', {})
            if (not data.get('temporary_accounts_characters_indexes_removed')
                    or data.get('cleanup_results') != [True]
                    or (device == 'android' and not data.get('android_qa_gate_removed'))):
                raise ValueError('Incomplete cleanup: ' + str(path))
            ok = data['success'] and state.get('secure') and state.get('world_entered')
            if device == 'host':
                ok = (ok and state.get('transfer_count') == state.get('transfer_announced') == 1
                      and [state.get('observed_x'), state.get('observed_y')] == route['goal']
                      and state.get('destination_port') == (fixture.destination_port or data['game_port']))
                if fixture.destination_port is not None:
                    ok = ok and state.get('position', {}).get('server_position_verified')
            else:
                ok = (ok and data.get('apk_sha256') == apk and state.get('terrain_loaded')
                      and state.get('arrival') == route['goal'] and state.get('character_draws', 0) >= 10
                      and path.with_suffix('.png').exists())
            route[device] = bool(ok)
            if not ok:
                route[device + '_error'] = data.get('error_code') or 'Evidence mismatch'
            seen.add((key, device))
    missing = [p['warp'] for p in routes if p.get('registered',p['destination'] is not None) and 'key' not in p]
    if missing:
        raise ValueError('Uncovered destinations: ' + str(missing))
    result = {'apk_sha256': apk, 'routes': routes}
    for device in ('host', 'android'):
        result[device] = dict(tested=sum(d == device for _, d in seen),
                              passed=sum(p.get(device, False) for p in routes),
                              failed=[p['key'] for p in routes if p.get(device) is False])
        print(device, result[device])
    (folder / 'portals.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
    return (result['host']['passed'] == len(PORTALS) and result['android']['passed'] > 0
            and not result['android']['failed'])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    raise SystemExit(0 if audit(parser.parse_args().folder) else 1)
