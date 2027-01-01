"""Observe natural monster movement and damage with a stationary QA character."""
import argparse
import json
import shutil
import subprocess
import sys

from portal_live_smoke import place_verified_character
import world_live_smoke as world

SITES = {
    'north': (478400, 904000, 1),
    'east': (483200, 906200, 1),
    'south': (425800, 977500, 1),
    'southeast': (504000, 996000, 1),
}
BASE_PROBE = world.run_probe


class ChaseAccount(world.TemporaryWorldAccount):
    site = 'north'

    def create_character(self, probe, host, auth_port, game_port, timeout):
        created = super().create_character(probe, host, auth_port, game_port, timeout)
        place_verified_character(self, probe, SITES[self.site], 'metin2_map_a1', timeout)
        return created


def run_probe(probe, mode, host, auth_port, game_port, account, timeout):
    if mode != '--world':
        return BASE_PROBE(probe, mode, host, auth_port, game_port, account, timeout)
    account.owned_record()
    account.selection_attempted = True
    account.checkpoint()
    response = subprocess.run([str(probe), '--mob-chase-test', host, str(auth_port), str(game_port), '0'],
                              input=account.login+'\n'+account.password+'\n', text=True,
                              capture_output=True, timeout=timeout, cwd=world.GAME)
    data = json.loads(response.stdout)
    result = world.safe_probe(data, mode)
    for name in ('race', 'duration_ms', 'intermediate', 'attack', 'damage_packets', 'hp_before', 'hp_after'):
        key = 'chase_'+name
        result[key] = data[key]
    result['success'] &= (response.returncode == 0 and result['chase_race'] == 115 and
                          0 < result['chase_duration_ms'] <= 60000 and result['chase_intermediate'] is True and
                          result['chase_attack'] is True and result['chase_damage_packets'] > 0 and
                          0 <= result['chase_hp_after'] < result['chase_hp_before'])
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(add_help=False)
    parser.add_argument('--site', choices=SITES, default=ChaseAccount.site)
    args, rest = parser.parse_known_args()
    sys.argv = [sys.argv[0], *rest]
    ChaseAccount.site = args.site
    world.TemporaryWorldAccount = ChaseAccount
    world.run_probe = run_probe
    result = world.main()
    if not any(arg == '--recover' or arg.startswith('--recover=') for arg in rest):
        shutil.copyfile(world.PROJECT/'build/resultado-world-live.json',
                        world.PROJECT/'build'/f'hito59-mob-chase-{args.site}.json')
    raise SystemExit(result)
