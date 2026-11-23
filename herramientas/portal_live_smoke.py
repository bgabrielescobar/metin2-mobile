"""Verify the original city portals and cross-core selection with a disposable account."""
import argparse
import json
from typing import NamedTuple
import shutil
import subprocess
import sys

import world_live_smoke as world


class Portal(NamedTuple):
    start: tuple[int, int, int]
    destination: tuple[int, int]
    probe: str
    report: str
    origin_port: int | None = None
    destination_port: int | None = None


RETURN = Portal((401900, 899500, 3), (450300, 905000), '--transfer-test', 'hito47-portal-live.json')
CITY2 = Portal((450200, 903400, 1), (400200, 899500), '--transfer-city2-test', 'hito48-portal-live.json')
CHUNJO_CITY2 = Portal((87550, 215050, 21), (111800, 216100), '--transfer-b3-test', 'hito56-chunjo-city2.json', 11012, 11011)
CHUNJO_RETURN = Portal((113050, 213650, 23), (87600, 213100), '--transfer-b1-test', 'hito56-chunjo-return.json', 11011, 11012)
JINNO_CITY2 = Portal((935350, 217450, 41), (906400, 221400), '--transfer-c3-test', 'hito56-jinno-city2.json', 11013, 11011)
JINNO_RETURN = Portal((909250, 219950, 43), (937200, 218800), '--transfer-c1-test', 'hito56-jinno-return.json', 11011, 11013)
PORTALS = {
    'shinsoo-return': RETURN, 'shinsoo-city2': CITY2,
    'chunjo-city2': CHUNJO_CITY2, 'chunjo-return': CHUNJO_RETURN,
    'jinno-city2': JINNO_CITY2, 'jinno-return': JINNO_RETURN,
}


def place_fresh_character(account, position):
    if not account.fresh_created_in_this_run or account.selection_attempted:
        raise world.SmokeError('QA_CHARACTER_NOT_COLD')
    _, login, stored, social, marker = account.owned_record()
    player_id, account_id = world.temporary_id(account.player_id), world.temporary_id(account.account_id)
    changed = world.auth.rows(
        "UPDATE player.player p JOIN account.account a ON a.id=p.account_id "
        "JOIN player.player_index pi ON pi.id=a.id SET p.x=%d,p.y=%d,p.map_index=%d "
        "WHERE p.id=%d AND a.id=%d AND p.name='%s' AND p.level=1 AND p.job=0 AND p.playtime=0 "
        "AND a.login='%s' AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
        "AND pi.pid1=p.id AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1; SELECT ROW_COUNT();"
        % (*position, player_id, account_id, account.character_name, login, stored, social, marker)
    )
    if changed != [['1']]:
        raise world.SmokeError('QA_POSITION_NOT_SEEDED')


def place_verified_character(account, probe, position, map_name, timeout):
    terrain = probe.with_name('m2_terrain_qa_probe.exe')
    response = subprocess.run([str(terrain), str(world.GAME/'client/pack'), *map(str, position[:2])],
                              capture_output=True, text=True, timeout=timeout)
    info = json.loads(response.stdout) if response.returncode == 0 else {}
    if info.get('map_name') != map_name or info.get('walkable') is not True:
        raise world.SmokeError('CITY2_QA_TERRAIN_INVALID')
    place_fresh_character(account, position)


class PortalAccount(world.TemporaryWorldAccount):
    portal = RETURN

    def create_character(self, probe, host, auth_port, game_port, timeout):
        result = super().create_character(probe, host, auth_port, game_port, timeout)
        place_fresh_character(self, self.portal.start)
        return result


base_probe = world.run_probe


def run_probe(probe, mode, host, auth_port, game_port, account, timeout):
    portal = account.portal
    position_read = mode == '--position-read' and portal.destination_port is not None
    if mode != '--world' and not position_read:
        return base_probe(probe, mode, host, auth_port, game_port, account, timeout)
    account.owned_record()
    account.selection_attempted = True
    account.checkpoint()
    request = '--portal-position-read' if position_read else portal.probe
    response = subprocess.run([str(probe), request, host, str(auth_port), str(game_port), '0'],
                              input=account.login+'\n'+account.password+'\n', text=True, capture_output=True,
                              timeout=timeout,cwd=world.GAME)
    data = json.loads(response.stdout)
    result = world.safe_probe(data, mode)
    if position_read:
        return result
    for key in ('transfer_count','transfer_announced','start_x','start_y','dest_x','dest_y','observed_x','observed_y',
                'destination_port','selected_on_another_core'):
        result[key] = data.get(key)
    result['success'] &= (response.returncode == 0 and result['transfer_count'] == result['transfer_announced'] == 1 and
                          (result['start_x'], result['start_y']) == portal.start[:2] and
                          (result['dest_x'], result['dest_y']) == portal.destination and
                          (result['observed_x'], result['observed_y']) == portal.destination and
                          result['destination_port'] == (portal.destination_port or game_port) and
                          result['selected_on_another_core'] is (portal.origin_port not in (None, game_port)))
    if result['success'] and portal.destination_port is not None:
        result['position'] = world.confirm_movement_position(probe, host, auth_port, game_port, account, timeout,
                                                             portal.start[:2], portal.destination)
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(add_help=False)
    route = parser.add_mutually_exclusive_group()
    route.add_argument('--to-city2', action='store_true')
    route.add_argument('--portal', choices=PORTALS, default='shinsoo-return')
    args, rest = parser.parse_known_args()
    sys.argv = [sys.argv[0], *rest]
    PortalAccount.portal = CITY2 if args.to_city2 else PORTALS[args.portal]
    world.TemporaryWorldAccount = PortalAccount
    world.run_probe = run_probe
    result = world.main()
    if not any(arg=='--recover' or arg.startswith('--recover=') for arg in sys.argv):
        shutil.copyfile(world.PROJECT/'build/resultado-world-live.json',world.PROJECT/'build'/PortalAccount.portal.report)
    raise SystemExit(result)
