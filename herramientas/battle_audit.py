"""Audit the isolated two-guild battle using captured data, without contacting a server.

The participant report proves what happened in the session. A score-based
win also needs the channel's own final score and winner from the same run.
A win in SQL alone can result from the other team disconnecting.
"""
import argparse
import json
from pathlib import Path
import re


class EvidenceError(ValueError):
    pass


def require(condition, reason):
    if not condition:
        raise EvidenceError(reason)


def number(value):
    return type(value) is int and value >= 0


def inspect_battle(report, goal=100):
    require(type(report) is dict and number(goal) and goal > 0, 'invalid input')
    full = 'results' in report
    if full:
        require(isinstance(report['results'], dict), 'missing results')
        game = report['results'].get('android_world')
    else:
        game = report
    require(isinstance(game, dict), 'missing Android report')
    arena = game.get('arena')
    require(isinstance(arena, dict) and arena.get('map_name') == 'metin2_map_t3',
            'not a battle on map 110')
    require(game.get('participants') == 2 and arena.get('world_entered') is True
            and arena.get('secure') is True and arena.get('terrain_loaded') is True,
            'missing participant or world evidence')
    events = game.get('events')
    rounds = game.get('rounds')
    require(isinstance(events, list) and all(type(e) is str for e in events)
            and isinstance(rounds, list), 'invalid event or round list')
    require(events.count('BASE') == 1, 'missing or duplicate contact at the base')
    count = attacks = hp_revivals = 0
    recovered = False
    contact = dead = waiting = left = False
    for event in events:
        if event == 'BASE':
            require(not left, 'contact after departure')
            contact = True
        elif event == 'LEAVE':
            require(not left, 'duplicate departure')
            left = True
        elif event == 'HP 0':
            require(contact and not left and not dead and not waiting and count < goal,
                    'death without an active round')
            dead = True
        elif event.startswith('SCORE '):
            require(dead and not left and event == f'SCORE {count+1}', 'score without a unique matching death')
            require(count < len(rounds), 'missing attack evidence')
            row = rounds[count]
            require(isinstance(row, dict) and number(row.get('score')) and row['score'] == count+1
                    and number(row.get('attacks')) and row['attacks'] > 0,
                    'invalid score or no Android attack')
            attacks += row['attacks']
            count += 1
            dead = False
            waiting = True
            recovered = False
        elif event.startswith('REVIVE '):
            require(waiting and not left and event == f'REVIVE {count}', 'revival outside its round')
            hp_revivals += int(recovered)
            waiting = False
        elif event.startswith('HP '):
            require(re.fullmatch(r'HP [1-9][0-9]*', event) and not dead and not left, 'invalid HP event')
            if waiting:
                recovered = True
        elif event.startswith(('SCORE', 'REVIVE', 'LEAVE')):
            raise EvidenceError('malformed event')
    require(not dead and len(rounds) == count, 'unmatched death or score')
    require(count > 0, 'no points observed')
    standings = game.get('standings')
    winner = standings == [['QaAmber', '1', '0', '0'], ['QaAzure', '0', '0', '1']]
    cleaned = full and all(report.get(k) is True for k in (
        'success', 'temporary_accounts_characters_indexes_removed', 'android_qa_gate_removed',
        'android_used')) and report.get('credentials_persisted') is False and report.get('cleanup_results') == [True, True]
    eligible = bool(winner and cleaned and game.get('returned') is True and count == goal
                    and not left and events[-1] == f'CLOSED {goal}'
                    and sum(e.startswith('CLOSED') for e in events) == 1 and waiting)
    return dict(points=count, goal=goal, remaining=goal-count, android_attacks=attacks,
                revivals_with_hp=hp_revivals,
                recorded_win=winner, returned=game.get('returned') is True, cleanup_verified=cleaned,
                explicit_departure=left, eligible_for_server_check=eligible)


def verify_finish(report, channel_log, guild_id):
    """Match a fresh per-session CheckScore line to the guild that won on Android."""
    summary = inspect_battle(report)
    require(summary['eligible_for_server_check'], 'not a completed 100-point Android run')
    game = report['results']['android_world']
    require(game.get('guild_id') == guild_id, 'wrong guild for Android report')
    theirs = check_channel(channel_log, guild_id)
    result = dict(summary, server_confirmed=True, opponent_points=theirs)
    # Score-based closure and the Android display after transfer are separate checks.
    if 'history' in game:
        h = game['history']
        result['history_matches'] = (isinstance(h, dict)
                                     and all(number(h.get(k)) for k in ('type','ours','theirs'))
                                     and (h['type'], h['ours'], h['theirs']) == (1, summary['points'], theirs))
    return result


def check_channel(channel_log, guild_id):
    require(number(guild_id) and guild_id > 0, 'invalid local guild')
    require('WarMap +o ' not in channel_log and channel_log.count('WarMap +m ') == 2
            and 'WarMap: Timeout' not in channel_log, 'observer, timeout or wrong player count')
    matches = re.findall(r'CreateMap id\((\d+) vs (\d+)\), type\(1\), map\(110\)', channel_log)
    require(len(matches) == 1, 'expected one battle instance')
    lines = [line for line in channel_log.splitlines() if 'WarMap::CheckScore end score' in line]
    require(len(lines) == 1, 'expected exactly one server finish in the isolated log slice')
    match = re.search(r'WarMap::CheckScore end score (\d+) guild1 (\d+) score guild2 (\d+) (\d+) '
                      r'score (\d+) winner (\d+) reward (\d+)\s*$', lines[0])
    require(match, 'unknown server summary')
    goal, first, a, second, b, winner, _ = map(int, match.groups())
    require({int(g) for g in matches[0]} == {first, second}, 'unrelated server finish')
    require(goal == 100 and first > 0 and second > 0 and first != second
            and winner == guild_id and winner in (first, second), 'wrong server winner or goal')
    ours, theirs = (a,b) if first == winner else (b,a)
    require(ours == goal and theirs < goal, 'server and Android scores disagree')
    return theirs


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('report', type=Path)
    ap.add_argument('--channel-log', type=Path, help='Only the lines captured during this isolated run')
    ap.add_argument('--guild-id', type=int, help='QaAmber id for this run')
    args = ap.parse_args()
    if (args.channel_log is None) != (args.guild_id is None):
        ap.error('provide both --channel-log and --guild-id')
    try:
        report = json.loads(args.report.read_text(encoding='utf-8-sig'))
        if args.channel_log:
            result = verify_finish(report, args.channel_log.read_text(encoding='utf8', errors='replace'),
                                   args.guild_id)
        else:
            result = dict(inspect_battle(report), server_confirmed=False)
        print(json.dumps(result, indent=2))
        return 0 if result['server_confirmed'] else 1
    except (OSError, ValueError) as exc:
        ap.error(str(exc))


if __name__ == '__main__':
    raise SystemExit(main())
