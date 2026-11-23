"""Check city resident models and premium shop replies using disposable accounts."""
import argparse
import json
import shutil
import subprocess
import sys
from typing import NamedTuple

from actor_models import actor_roster, actor_root
from portal_live_smoke import place_verified_character
import world_live_smoke as world


class ResidentFixture(NamedTuple):
    position: tuple[int, int, int]
    map_name: str
    probe: str
    report: str
    expected_races: frozenset[int]
    shop: bool = False
    target: bool = False


SERVICES = frozenset({36050, 36051, 36052, 36053})
FIXTURES = {
    'jayang': ResidentFixture((352500, 884100, 3), 'metin2_map_a3', '--city2-npc-test',
                              'hito49-jayang-npc-live.json', SERVICES, shop=True),
    'bokjung': ResidentFixture((142500, 242400, 23), 'metin2_map_b3', '--bokjung-npc-test',
                               'hito57-bokjung-npc-live.json', SERVICES | {11003}, shop=True, target=True),
    'bakra': ResidentFixture((867400, 245000, 43), 'metin2_map_c3', '--bakra-npc-test',
                             'hito57-bakra-npc-live.json', SERVICES | {11004}, shop=True, target=True),
    'bakra-watch': ResidentFixture((862200, 246200, 43), 'metin2_map_c3', '--bakra-watch-test',
                                   'hito57-bakra-watch-live.json', frozenset({11004, 11005}), target=True),
    'shinsoo-fishing': ResidentFixture((445050, 928450, 1), 'metin2_map_a1', '--fisher-npc-test',
                                       'hito57-shinsoo-fishing-live.json', frozenset({9009}), target=True),
}
BASE_PROBE = world.run_probe


class ResidentAccount(world.TemporaryWorldAccount):
    fixture = FIXTURES['jayang']

    def create_character(self, probe, host, auth_port, game_port, timeout):
        created = super().create_character(probe, host, auth_port, game_port, timeout)
        place_verified_character(self, probe, self.fixture.position, self.fixture.map_name, timeout)
        return created


def run_probe(probe, mode, host, auth_port, game_port, account, timeout):
    if mode != '--world':
        return BASE_PROBE(probe, mode, host, auth_port, game_port, account, timeout)
    account.owned_record()
    account.selection_attempted = True
    account.checkpoint()
    fixture = account.fixture
    response = subprocess.run([str(probe), fixture.probe, host, str(auth_port), str(game_port), '0'],
                              input=account.login+'\n'+account.password+'\n', text=True, capture_output=True,
                              timeout=timeout, cwd=world.GAME)
    data = json.loads(response.stdout)
    result = world.safe_probe(data, mode)
    races = data.get('npc_races', [])
    if not isinstance(races, list) or any(type(race) is not int or not 1 <= race <= 65535 for race in races):
        raise world.SmokeError('CITY2_QA_NPC_RACES_INVALID')
    models = json.loads((actor_root(world.PROJECT)/'manifest.json').read_bytes())
    active = actor_roster(models, fixture.map_name)
    aliases = {race: row['key'] for row in models['models'] if row['key'] in active for race in row['races']}
    supported = {race: aliases[race] for race in races if race in aliases}
    tabs = data.get('shop_tabs')
    closed = data.get('shop_closed') is True
    target_confirmed = data.get('npc_target_confirmed') is True
    result.update(map_name=fixture.map_name, announced_npc_races=races, model_keys=supported,
                  shop_tabs=tabs, shop_closed=closed, npc_target_confirmed=target_confirmed)
    result['success'] &= (response.returncode == 0 and fixture.expected_races <= supported.keys()
                          and (not fixture.shop or (type(tabs) is int and tabs == 3 and closed))
                          and (not fixture.target or target_confirmed))
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(add_help=False)
    parser.add_argument('--fixture', choices=FIXTURES, default='jayang')
    args, rest = parser.parse_known_args()
    sys.argv = [sys.argv[0], *rest]
    ResidentAccount.fixture = FIXTURES[args.fixture]
    world.TemporaryWorldAccount = ResidentAccount
    world.run_probe = run_probe
    result = world.main()
    if not any(arg == '--recover' or arg.startswith('--recover=') for arg in sys.argv):
        shutil.copyfile(world.PROJECT/'build/resultado-world-live.json', world.PROJECT/'build'/ResidentAccount.fixture.report)
    raise SystemExit(result)
