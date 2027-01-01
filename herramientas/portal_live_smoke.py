"""Verify the original city portals and cross-core selection with a disposable account."""
import argparse
import json
from typing import NamedTuple
import shutil
import subprocess
import sys
import time
import re

import world_live_smoke as world
from qa_read_retry import RetryReads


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
    'warp-10020': Portal((321700, 901500, 3), (135600, 4300), '--warp-10020', 'warp-10020.json', 11011, 11011),
    'warp-10019': Portal((135400, 3800, 4), (321100, 900900), '--warp-10019', 'warp-10019.json', 11011, 11011),
    'warp-10067': Portal((407400, 875700, 3), (775200, 447700), '--warp-10067', 'warp-10067.json', 11011, 11011),
    'warp-10068': Portal((775200, 447100, 5), (406200, 875600), '--warp-10068', 'warp-10068.json', 11011, 11011),
    'warp-10026': Portal((499700, 298900, 61), (288700, 5700), '--warp-10026', 'warp-10026.json', 11012, 11011),
    'warp-10025': Portal((287500, 5700, 67), (499300, 298400), '--warp-10025', 'warp-10025.json', 11011, 11012),
    'warp-10013': Portal((332700, 744800, 64), (553600, 144100), '--warp-10013', 'warp-10013.json', 11013, 11013),
    'warp-10014': Portal((553700, 145500, 65), (332600, 746800), '--warp-10014', 'warp-10014.json', 11013, 11013),
    'warp-10016': Portal((347300, 634100, 63), (60000, 496000), '--warp-10016', 'warp-10016.json', 11012, 11013),
    'warp-10015': Portal((60000, 494600, 104), (346700, 632900), '--warp-10015', 'warp-10015.json', 11013, 11012),
    'warp-10028': Portal((286100, 44600, 67), (1119900, 70800), '--warp-10028', 'warp-10028.json', 11011, 11011),
    'warp-10027': Portal((1120300, 71000, 68), (286600, 43700), '--warp-10027', 'warp-10027.json', 11011, 11011),
    'shinsoo-return': RETURN, 'shinsoo-city2': CITY2,
    'chunjo-city2': CHUNJO_CITY2, 'chunjo-return': CHUNJO_RETURN,
    'jinno-city2': JINNO_CITY2, 'jinno-return': JINNO_RETURN,
}


def fixed_routes():
    table=world.PROJECT/'compartido/tests/RegionPortals.inc'
    for line in table.read_text().splitlines():
        if line.startswith('//'):continue
        match=re.fullmatch(r'REGION_PORTAL\((\d+(?:,\d+){7})\)',line)
        if not match:raise ValueError('Invalid portal fixture')
        origin,warp,x,y,u,v,port,dest=map(int,match[1].split(','))
        if port not in (11011,11012,11013) or dest not in (11011,11012,11013):
            raise ValueError('Invalid portal channel')
        key=f'route-{origin}-{warp}'
        yield key,Portal((x,y,origin),(u,v),'--'+key,key+'.json',port,dest)


PORTALS.update(fixed_routes())

def extra_routes():
    for line in (world.PROJECT/'compartido/tests/ExtraPortals.inc').read_text().splitlines():
        if line.startswith('//'):continue
        match=re.fullmatch(r'EXTRA_PORTAL\(([A-Za-z0-9]+),(\d+(?:,\d+){7})\)',line)
        if not match:raise ValueError('Invalid supplemental fixture')
        origin,warp,x,y,u,v,port,dest=map(int,match[2].split(','))
        if port not in (11011,11013) or dest!=port:raise ValueError('Invalid extra channel')
        key='extra-'+match[1]
        yield key,Portal((x,y,origin),(u,v),'--'+key,key+'.json',port,dest)


EXTRA_PORTALS=dict(extra_routes())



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


def arrival_height(value, destination):
    import math
    terrain=value.get('spawn_terrain_height')
    floor=value.get('local_height')
    if not all(type(n) in (int,float) and math.isfinite(n) for n in (terrain,floor)) or floor<terrain:
        raise world.SmokeError('PORTAL_INVALID_FLOOR')
    verification=world.PROJECT/'build/regions/verification.json'
    if verification.exists():
        report=json.loads(verification.read_bytes())
        routes=report['portals']+report.get('town_candidates',[])
        for p in routes:
            if tuple(p['goal'])==destination and 'destination_floor' in p:
                if abs(p['destination_floor']-floor)>.2 or abs(p['destination_terrain']-terrain)>.2:
                    raise world.SmokeError('PORTAL_FLOOR_MISMATCH')
    return dict(local_height=floor,spawn_terrain_height=terrain)


class PortalPhone(RetryReads, world.PhoneWorld):
    def open_world_menu(self):
        # A stale HUD snapshot after camera input is not proof of an open menu.
        # Never repeat a touch or fall through to a different screen.
        initial = self.state()
        pid = initial.get('process_id')
        if not pid or initial.get('page') != 4:
            raise world.SmokeError('PORTAL_EXIT_NOT_IN_WORLD')

        def wait_for(predicate, error):
            deadline = time.monotonic() + 8
            while True:
                ui = self.state()
                if ui.get('process_id') != pid or ui.get('page') != 4:
                    raise world.SmokeError('PORTAL_EXIT_SCREEN_CHANGED')
                if predicate(ui):
                    return ui
                if time.monotonic() >= deadline:
                    raise world.SmokeError(error)
                time.sleep(.15)

        def ready(ui, key):
            box = ui.get(key)
            return (isinstance(box, list) and len(box) == 4 and
                    all(type(n) in (int, float) and n > 0 for n in box[2:]))

        ui = wait_for(lambda s: s.get('world_menu_open') or s.get('settings_open')
                      or ready(s, 'world_settings'), 'PORTAL_HUD_NOT_READY')
        if not ui.get('world_menu_open'):
            if not ui.get('settings_open'):
                count = ui.get('taps')
                self.tap('world_settings')
                ui = wait_for(lambda s: s.get('settings_open') or s.get('world_menu_open')
                              or (count is not None and s.get('taps') != count),
                              'PORTAL_SETTINGS_TOUCH_NOT_SEEN')
            # A tap counter records ACTION_DOWN, not the resulting screen.
            # A late menu transition may supersede the settings snapshot.
            if not ui.get('world_menu_open'):
                ui = wait_for(lambda s: s.get('world_menu_open') or
                              (s.get('settings_open') and ready(s, 'world_back')),
                              'PORTAL_SETTINGS_NOT_OPEN')
                if not ui.get('world_menu_open'):
                    self.tap('world_back')
        wait_for(lambda s: s.get('world_menu_open') and ready(s, 'world_menu_exit'),
                 'PORTAL_EXIT_MENU_NOT_OPEN')

    def tap(self, control):
        # During a map change the HUD can lag behind the first terrain frames.
        # Only poll layout data. The parent validates the bounds and sends one tap.
        if control in ('world_settings', 'world_back', 'world_menu_exit', 'revive_exit'):
            deadline = time.monotonic() + 4
            while True:
                box = self.state().get(control)
                if (isinstance(box, list) and len(box) == 4 and
                        all(isinstance(n, (int, float)) and n > 0 for n in box[2:])):
                    break
                if time.monotonic() >= deadline:
                    raise world.SmokeError('PORTAL_CONTROL_NOT_READY_' + control.upper())
                time.sleep(.15)
        return super().tap(control)

    def enter_world(self,account,timeout):
        from region_assets import client_index,CELL
        route=account.portal
        x,y=route.destination
        destinations=[r['name'] for r in client_index() if r['x']<=x<r['x']+CELL*r['w'] and r['y']<=y<r['y']+CELL*r['h']]
        if len(destinations)!=1:raise world.SmokeError('PORTAL_AMBIGUOUS_DESTINATION')
        if not self.roster(account,timeout)['success']:raise world.SmokeError('PORTAL_ROSTER_FAILED')
        account.selection_attempted=True
        account.checkpoint()
        self.tap('select_start')
        deadline=time.monotonic()+timeout
        while time.monotonic()<deadline:
            value=self.state('world-state.json')
            self.failure_diagnostics=world.loading_diagnostics(value)
            if value.get('state') in ('failed','rejected'):
                raise world.SmokeError('PORTAL_CONNECTION_FAILED')
            if (value.get('world_entered') and value.get('map_name')==destinations[0]
                    and value.get('character_draws',0)>10 and value.get('terrain_loaded')):
                result=world.safe_world_state(value)
                if not all(result.get(k) for k in ('secure','main_character_ready','points_ready','character_loaded')):
                    raise world.SmokeError('PORTAL_WORLD_NOT_READY')
                if (value.get('local_x'),value.get('local_y'))!=(x,y):
                    raise world.SmokeError('PORTAL_ARRIVAL_MISMATCH')
                result.update(arrival_height(value,route.destination))
                self.require_visible()
                capture=subprocess.run([str(self.adb),'-s',self.serial,'exec-out','screencap','-p'],
                                       capture_output=True,check=True,timeout=20)
                if not capture.stdout.startswith(b'\x89PNG\r\n\x1a\n'):raise world.SmokeError('PORTAL_IMAGE_FAILED')
                (world.PROJECT/'build'/('android-'+route.report.replace('.json','.png'))).write_bytes(capture.stdout)
                result.update(arrival=[x,y],scene_cells=value.get('scene_cells'),objects_ready=value.get('objects_ready'),
                              trees_ready=value.get('trees_ready'),start_map=route.start[2])
                self.leave_world()
                self.wait_game(lambda r:r.get('state')=='cancelled' and r.get('page')==2,'PORTAL_EXIT_FAILED')
                self.failure_diagnostics={}
                return result
            time.sleep(.2)
        raise world.SmokeError('PORTAL_ARRIVAL_TIMEOUT')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(add_help=False)
    parser.add_argument('--phone',action='store_true')
    route = parser.add_mutually_exclusive_group()
    route.add_argument('--to-city2', action='store_true')
    route.add_argument('--portal', choices=PORTALS|EXTRA_PORTALS, default='shinsoo-return')
    args, rest = parser.parse_known_args()
    sys.argv = [sys.argv[0], *rest]
    if args.portal in EXTRA_PORTALS:
        import os
        if os.getenv('COMPOSE_PROJECT_NAME')!='m2qa269' or os.getenv('COMPOSE_FILE')!='compose.qa269.yaml':
            parser.error('Supplemental fixtures require the isolated QA profile.')
    PortalAccount.portal = CITY2 if args.to_city2 else (PORTALS|EXTRA_PORTALS)[args.portal]
    world.TemporaryWorldAccount = PortalAccount
    if args.phone:
        if args.portal in EXTRA_PORTALS:
            PortalPhone.qa_apk=world.PROJECT/'build/qa305/Metin2-Base-Android.apk'
            PortalPhone.startup_timeout=70
        world.PhoneWorld=PortalPhone
        sys.argv.insert(1,'--android-only')
        raise SystemExit(world.main())
    world.run_probe = run_probe
    result = world.main()
    if not any(arg=='--recover' or arg.startswith('--recover=') for arg in sys.argv):
        shutil.copyfile(world.PROJECT/'build/resultado-world-live.json',world.PROJECT/'build'/PortalAccount.portal.report)
    raise SystemExit(result)
