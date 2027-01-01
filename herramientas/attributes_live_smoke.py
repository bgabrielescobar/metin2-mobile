"""Exercise the four upgrades, base cap and reentry on an owned QA character."""
import argparse
import json
import subprocess
import sys
import time
from pathlib import Path

import world_live_smoke as world


class AttributeAccount(world.TemporaryWorldAccount):
    def create_character(self, probe, host, auth_port, game_port, timeout):
        result = super().create_character(probe, host, auth_port, game_port, timeout)
        if not self.fresh_created_in_this_run or self.selection_attempted:
            raise world.SmokeError('ATTRIBUTES_QA_NOT_COLD')
        _, login, stored, social, marker = self.owned_record()
        pid, aid = world.temporary_id(self.player_id), world.temporary_id(self.account_id)
        changed = world.auth.rows(
            "UPDATE player.player p JOIN account.account a ON a.id=p.account_id "
            "JOIN player.player_index pi ON pi.id=a.id SET p.ht=249,p.stat_point=5 "
            "WHERE p.id=%d AND p.account_id=%d AND p.name='%s' AND p.level=1 AND p.job=0 "
            "AND p.playtime=0 AND p.stat_point=0 AND p.ht<10 "
            "AND a.login='%s' AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
            "AND pi.pid1=p.id AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1; SELECT ROW_COUNT();"
            % (pid, aid, self.character_name, login, stored, social, marker)
        )
        if changed != [['1']]:
            raise world.SmokeError('ATTRIBUTES_QA_SEED_FAILED')
        return result


def probe_attributes(probe, mode, host, auth_port, game_port, account, timeout):
    account.owned_record()
    response = subprocess.run(
        [str(probe), mode, host, str(auth_port), str(game_port), '0'],
        input=account.login+'\n'+account.password+'\n', text=True, capture_output=True,
        timeout=timeout, cwd=world.GAME,
    )
    value = json.loads(response.stdout)
    safe = world.safe_probe(value, '--world')
    safe.update({key: value[key] for key in ('attribute_upgrades', 'attribute_cap_verified', 'attribute_points', 'attributes') if key in value})
    return safe


def verify_reentry(endpoint, account, expected):
    for _ in range(3):
        observed = probe_attributes(endpoint[0], '--attributes-read', *endpoint[1:], account, 25)
        if (observed['success'] and observed['secure'] and observed['auth_secure'] and observed['world_entered']
                and observed.get('attribute_points') == 1 and observed.get('attributes') == expected):
            return True
        time.sleep(1)
    raise world.SmokeError('ATTRIBUTES_REENTRY_NOT_PERSISTED')


base_probe = world.run_probe


def exercise_host(probe, mode, host, auth_port, game_port, account, timeout):
    if mode != '--world':
        return base_probe(probe, mode, host, auth_port, game_port, account, timeout)
    account.selection_attempted = True
    account.checkpoint()
    result = probe_attributes(probe, '--attributes-test', host, auth_port, game_port, account, timeout)
    if result.get('attribute_upgrades') != 4 or result.get('attribute_cap_verified') is not True:
        return result
    endpoint = (probe, host, auth_port, game_port)
    result['attribute_persistence_verified'] = verify_reentry(endpoint, account, result['attributes'])
    return result


class CharacterPhone(world.PhoneWorld):
    def observe(self, predicate, code, timeout=10):
        end = time.monotonic()+timeout
        while time.monotonic()<end:
            current = self.state('world-state.json')
            if predicate(current):
                return current
            time.sleep(.15)
        raise world.SmokeError(code)

    def enter_world(self, account, timeout):
        if not self.roster(account, timeout)['success']:
            raise world.SmokeError('ATTRIBUTES_ROSTER_NOT_READY')
        account.selection_attempted = True
        account.checkpoint()
        self.tap('select_start')
        initial = self.observe(lambda r: r.get('world_entered') and r.get('character_draws',0)>10,
                               'ATTRIBUTES_WORLD_NOT_READY', timeout)
        result = world.safe_world_state(initial)
        self.tap('character_button')
        current = self.observe(lambda r: r['character_open'], 'ATTRIBUTES_PANEL_NOT_OPEN')
        if current['character_stat_points'] != 5 or current['character_attributes'][0] != 249:
            raise world.SmokeError('ATTRIBUTES_ANDROID_SEED_INVALID')
        expected = current['character_attributes'].copy()
        screenshot = getattr(self,'capture_folder',world.PROJECT/'build/telefono')
        screenshot.mkdir(parents=True, exist_ok=True)
        for index in range(4):
            self.tap('character_plus_'+str(index))
            expected[index] += 1
            self.observe(lambda r: r['character_upgrade']==2 and r['character_stat_points']==4-index and r['character_attributes']==expected,
                         'ATTRIBUTES_ANDROID_DEBIT_NOT_CONFIRMED')
        self.tap('character_plus_0')
        self.observe(lambda r: r['character_upgrade']==3 and r['character_stat_points']==1 and r['character_attributes']==expected,
                     'ATTRIBUTES_ANDROID_CAP_NOT_CONFIRMED')
        frame = subprocess.run([str(self.adb),'-s',self.serial,'exec-out','screencap','-p'],capture_output=True,timeout=20,check=True)
        if not frame.stdout.startswith(b'\x89PNG\r\n\x1a\n'):
            raise world.SmokeError('ATTRIBUTES_ANDROID_CAPTURE_INVALID')
        (screenshot/'personaje-0.44.0.png').write_bytes(frame.stdout)
        self.command(['shell','input','keyevent','4'])
        self.observe(lambda r: r.get('world_entered') and not r['character_open'], 'ATTRIBUTES_ANDROID_BACK_NOT_CLOSED')
        self.leave_world()
        self.wait_game(lambda r: r.get('state')=='cancelled' and r.get('page')==2, 'ATTRIBUTES_ANDROID_WORLD_NOT_CLOSED')
        result.update(attribute_upgrades=4, attribute_cap_verified=True, attributes=expected,
                      attribute_persistence_verified=verify_reentry(self.endpoint, account, expected))
        return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--phone', action='store_true')
    options, rest = parser.parse_known_args()
    world.TemporaryWorldAccount = AttributeAccount
    world.run_probe = exercise_host
    if options.phone:
        endpoint_parser = argparse.ArgumentParser(add_help=False)
        endpoint_parser.add_argument('--probe', type=Path, default=world.PROJECT/'build/windows/compartido/Release/m2_game_probe.exe')
        endpoint_parser.add_argument('--host', default=json.loads((world.GAME/'network.json').read_text(encoding='utf-8'))['host'])
        endpoint_parser.add_argument('--auth-port', type=int, default=11000)
        endpoint_parser.add_argument('--game-port', type=int, default=11011)
        endpoint, _ = endpoint_parser.parse_known_args(rest)
        CharacterPhone.endpoint = (endpoint.probe, endpoint.host, endpoint.auth_port, endpoint.game_port)
        world.PhoneWorld = CharacterPhone
    sys.argv = [sys.argv[0], *(['--android-only'] if options.phone else []), *rest]
    return world.main()


if __name__ == '__main__':
    raise SystemExit(main())
