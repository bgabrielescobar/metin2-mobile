"""Cross-check the isolated two-guild guarded flag run against channel 99."""
import argparse
import csv
import json
from pathlib import Path
import re


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def check_match(report, channel):
    require(report['success'] and report['android_qa_gate_removed']
            and report['cleanup_results'] == [True, True], 'incomplete QA session')
    w = report['results']['android_world']
    require(w['returned'] and w['arena']['map_name'] == 'metin2_map_t4'
            and w['participants'] == 2, 'wrong arena or no return')
    if 'boards' in w:
        require(report.get('android_used') is True and report.get('credentials_persisted') is False and
                report.get('temporary_accounts_characters_indexes_removed') is True,
                'unconfirmed Android cleanup')
        require(w['arena'].get('secure') is True and w['arena'].get('terrain_loaded') is True,
                'unconfirmed arena')
        for name,points,flag in [('opening',0,False),('carrier',0,True),('point-1',1,False),('point-9',9,False)]:
            sample=w['boards'].get(name,{})
            require(sample.get('goal')==10 and sample.get('ours')==points and
                    sample.get('theirs')==0 and sample.get('carrier') is flag, 'invalid board '+name)
    return check_points(w['standings'], w['events'], w['carrier_hits'], channel)


def check_points(standings, events, hits, channel):
    require(standings == [['QaAmber', '1', '0', '0'], ['QaAzure', '0', '0', '1']],
            'unexpected standings')
    require(channel.count('WarMap +m ') == 2 and 'WarMap +o ' not in channel
            and 'Timeout' not in channel, 'observer or timeout')
    # Fixture creates Azure first, Amber second. Reject unrelated matches.
    match = re.findall(r'CreateMap id\((\d+) vs (\d+)\), type\(2\), map\(111\)', channel)
    require(len(match) == 1, 'expected one flag instance')
    defender, carrier = sorted(match[0], key=int)
    require(defender != carrier, 'duplicate guild')
    winner = re.findall(r'WarMap::CheckScore end score 10 .*?winner (\d+)\b', channel)
    require(winner == [carrier], 'no points victory')
    filtered = [e for e in events if e.startswith(('SCORE ', 'STRIKE '))]
    require(filtered == [f'{e} {n}' for n in range(1, 11) for e in ('STRIKE', 'SCORE')],
            'unexpected peer sequence')
    require(len(hits) == 10, 'expected ten hits')
    milestones = [s for s in channel.splitlines() if any(k in s for k in
                  ('type 222 apply 0 ', 'CalcMeleeDamage RESULT', 'GuildWarScore Set ', 'WarMap::CheckScore'))]
    require(len(milestones) == 31 and 'WarMap::CheckScore' in milestones[-1], 'extra or missing events')
    rows = []
    previous = None
    for n, hit in enumerate(hits, 1):
        pickup, strike, point = milestones[3*n-3:3*n]
        require(f'type 222 apply 0 {defender} flag ' in pickup and
                'CalcMeleeDamage RESULT' in strike and
                point.endswith(f'GuildWarScore Set {carrier} from {defender} {n}'),
                f'unexpected channel sequence at {n}')
        require(hit['point'] == n and hit['damage'] > 0 and 0 < hit['hp'] < hit['before'],
                f'invalid damage at {n}')
        # Android may regenerate HP before the next sample. Compare the packet, not the HP delta.
        amount = re.search(r'\bdam=(\d+)\b',strike)
        if amount:
            require(int(amount[1]) == hit['damage'], f'channel damage mismatch at {n}')
        require(hit['packets'] > 0 and (previous is None or hit['packets'] == previous+1),
                f'duplicate or missing packet at {n}')
        previous = hit['packets']
        rows.append(dict(punto=n, recogida=pickup[1:24], golpe=strike[1:24], entrega=point[1:24],
                         vida_antes=hit['before'], dano=hit['damage'], vida_observada=hit['hp']))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    folder = parser.parse_args().folder
    current=(folder/'result.json').is_file()
    report_name,log_name=('result.json','channel99.log') if current else ('guarded.json','channel.log')
    report=json.loads((folder/report_name).read_text(encoding='utf-8'))
    if current:
        require('boards' in report['results']['android_world'], 'missing in-game scoreboard evidence')
    rows = check_match(report,(folder/log_name).read_text(encoding='utf-8'))
    with (folder/'captures.csv').open('w', newline='', encoding='utf-8-sig') as out:
        writer = csv.DictWriter(out, fieldnames=rows[0].keys())
        writer.writeheader()
        writer.writerows(rows)
    print('PASS 10 guarded captures, points win, return and cleanup')


if __name__ == '__main__':
    main()

