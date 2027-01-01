"""Verify quest dialogue, portal reentry and route movement on a temporary character."""
import argparse
import json
import shutil
import subprocess
import sys
import time

import world_live_smoke as world
from portal_live_smoke import place_fresh_character


class QuestAccount(world.TemporaryWorldAccount):
    qa_quest_fixture = False

    def metadata(self):
        result = super().metadata()
        result['qa_quest_fixture'] = self.qa_quest_fixture
        return result

    def allowed_character_levels(self):
        return ('1','40') if self.qa_quest_fixture else super().allowed_character_levels()

    def create_character(self, probe, host, auth_port, game_port, timeout):
        result = super().create_character(probe, host, auth_port, game_port, timeout)
        if not self.fresh_created_in_this_run or self.selection_attempted:
            raise world.SmokeError('QUEST_QA_CHARACTER_NOT_COLD')
        if portal_route_test:
            place_fresh_character(self, (401550, 899550, 3))
        _, login, stored, social, marker = self.owned_record()
        player_id, account_id = world.temporary_id(self.player_id), world.temporary_id(self.account_id)
        self.qa_quest_fixture = True
        self.checkpoint()
        changed = world.auth.rows(
            "UPDATE player.player p JOIN account.account a ON a.id=p.account_id "
            "JOIN player.player_index pi ON pi.id=a.id SET p.level=40 "
            "WHERE p.id=%d AND a.id=%d AND p.name='%s' AND p.level=1 AND p.job=0 AND p.playtime=0 "
            "AND a.login='%s' AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
            "AND pi.pid1=p.id AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1; SELECT ROW_COUNT();"
            % (player_id, account_id, self.character_name, login, stored, social, marker)
        )
        if changed != [['1']]:
            raise world.SmokeError('QUEST_QA_LEVEL_NOT_SEEDED')
        if fishing_portal_test:
            # The compiled buy_fishrod state play_event. Only the fresh
            # fixture owner receives this already existing mission stage.
            seeded=world.auth.rows(
                "INSERT INTO player.quest (dwPID,szName,szState,lValue) "
                "SELECT p.id,'buy_fishrod','__status',-898503397 FROM player.player p "
                "JOIN account.account a ON a.id=p.account_id JOIN player.player_index pi ON pi.id=a.id "
                "WHERE p.id=%d AND a.id=%d AND p.name='%s' AND p.level=40 AND p.job=0 AND p.playtime=0 "
                "AND p.map_index=3 AND p.x=401550 AND p.y=899550 "
                "AND a.login='%s' AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
                "AND pi.pid1=p.id AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1; SELECT ROW_COUNT();"
                % (player_id, account_id, self.character_name, login, stored, social, marker))
            if seeded != [['1']]:raise world.SmokeError('QUEST_QA_FISHING_STATE_NOT_SEEDED')
        return result


base_probe = world.run_probe
base_recover = world.recover_account
route_test = False
portal_route_test = False
fishing_portal_test = False
fishing_arrival_test = False


def recover_account(record, checkpoint):
    account = base_recover(record, checkpoint)
    account.qa_quest_fixture = record.get('qa_quest_fixture') is True
    return account


def run_probe(probe, mode, host, auth_port, game_port, account, timeout):
    if mode not in ('--world', '--qa-delete', '--position-read') or not account.qa_quest_fixture:
        return base_probe(probe, mode, host, auth_port, game_port, account, timeout)

    account.owned_record()
    payload = account.login+'\n'+account.password+'\n'
    if mode == '--world':
        wire_mode = ('--quest-fishing-arrival-test' if fishing_arrival_test else
                     '--quest-fishing-portal-test' if fishing_portal_test else
                     '--quest-portal-route-test' if portal_route_test else '--quest-route-test' if route_test else '--quest-test')
        account.selection_attempted = True
        account.checkpoint()
    elif mode == '--position-read':
        wire_mode = '--position-read-quest'
    else:
        stored_level = world.auth.rows("SELECT level FROM player.player WHERE id=%d AND account_id=%d AND name='%s';"
                                      % (world.temporary_id(account.player_id), world.temporary_id(account.account_id), account.character_name))
        if stored_level == [['1']]:
            return base_probe(probe, mode, host, auth_port, game_port, account, timeout)
        if stored_level == [['75']] and getattr(account,'qa_tower75',False) is True:
            wire_mode = '--qa-delete-tower75'
        elif stored_level != [['40']]:
            raise world.SmokeError('QUEST_QA_DELETE_LEVEL_INVALID')
        else:
            wire_mode = '--qa-delete-quest'
        payload += account.social+'\n'+account.character_name+'\n'

    cmd = [str(probe), wire_mode, host, str(auth_port), str(game_port)]
    if mode in ('--world', '--position-read'):
        cmd.append('0')
    long_walk = fishing_arrival_test and mode == '--world'
    response = subprocess.run(cmd, input=payload, text=True, stdout=subprocess.PIPE,
                              stderr=None if long_walk else subprocess.PIPE,
                              timeout=timeout + 320 if long_walk else timeout, cwd=world.GAME)
    raw = json.loads(response.stdout)
    result = world.safe_probe(raw, mode, qa_level=75 if wire_mode=='--qa-delete-tower75' else 40)
    if mode == '--world' and portal_route_test:
        for key in ('route_choices', 'route_points', 'portal_moves', 'resumed_route_points', 'transfer_count',
                    'start_x', 'start_y', 'arrived_x', 'arrived_y'):
            value = raw.get(key)
            if type(value) is not int or value < 0:
                raise world.SmokeError('QUEST_PORTAL_PROBE_INVALID')
            result[key] = value
        stages = ('origin', 'walking', 'portal', 'loading', 'resume', 'ready',
                  'destination_check', 'destination_walk', 'destination_target', 'destination_arrived')
        expected_stage = 'destination_arrived' if fishing_arrival_test else 'ready'
        if raw.get('portal_stage') not in stages:
            raise world.SmokeError('QUEST_PORTAL_STAGE_INVALID')
        status = raw.get('route_status_hex', '')
        if isinstance(status, str) and len(status) <= 768:
            result['route_status'] = bytes.fromhex(status).decode('utf-8', errors='replace')
        result['quest_portal_phase'] = raw.get('quest_portal_phase')
        result['quest_in_journal'] = raw.get('quest_in_journal')
        result['portal_stage'] = raw['portal_stage']
        result['success'] &= (response.returncode == 0 and result['portal_stage'] == expected_stage and
                              (result['start_x'], result['start_y']) == (401550, 899550) and
                              (result['arrived_x'], result['arrived_y']) == (450300, 905000) and
                              result['transfer_count'] == 1 and result['route_choices'] > 0 and
                              result['route_points'] > 0 and result['portal_moves'] > 0 and result['resumed_route_points'] > 0)
        if fishing_arrival_test:
            for key in ('visited_waypoints', 'destination_moves', 'destination_stops', 'finish_x', 'finish_y', 'npc_distance_units'):
                value = raw.get(key)
                if type(value) is not int or value < 0:
                    raise world.SmokeError('QUEST_DESTINATION_PROBE_INVALID')
                result[key] = value
            result['npc_target_confirmed'] = raw.get('npc_target_confirmed') is True
            result['success'] &= (result['npc_target_confirmed'] and result['visited_waypoints'] == result['resumed_route_points'] and
                                  result['destination_moves'] > 0 and result['destination_stops'] == 1 and result['npc_distance_units'] <= 400)
            if result['success']:
                start = (result['arrived_x'], result['arrived_y'])
                finish = (result['finish_x'], result['finish_y'])
                result['position'] = world.confirm_movement_position(probe, host, auth_port, game_port, account, timeout, start, finish)
    elif mode == '--world' and route_test:
        for key in ('route_choices', 'route_points', 'start_x', 'start_y', 'requested_x', 'requested_y', 'route_move_sent', 'route_stop_sent'):
            value = raw.get(key)
            if type(value) is not int or value < 0:
                raise world.SmokeError('QUEST_ROUTE_PROBE_INVALID')
            result[key] = value
        if result['success']:
            if not all(result[k]>0 for k in ('route_choices','route_points','route_move_sent','route_stop_sent')):
                raise world.SmokeError('QUEST_ROUTE_NOT_TRAVELLED')
            start = (result['start_x'], result['start_y'])
            destination = (result['requested_x'], result['requested_y'])
            result['position'] = world.confirm_movement_position(probe, host, auth_port, game_port, account, timeout, start, destination)
    elif mode == '--world':
        for key in ('guardian_listed', 'guardian_read', 'guardian_closed'):
            result[key] = raw.get(key) is True
        result['quest_count'] = raw.get('quest_count', 0)
        result['success'] &= all(result[key] for key in ('guardian_listed', 'guardian_read', 'guardian_closed'))
    return result


class JournalPhone(world.PhoneWorld):
    def observe_journal(self, predicate, error, timeout=12):
        deadline = time.monotonic()+timeout
        while time.monotonic()<deadline:
            row = self.state('world-state.json')
            if row.get('world_entered') and row.get('secure') and predicate(row):
                return row
            time.sleep(.15)
        raise world.SmokeError(error)

    def enter_world(self, account, timeout):
        if not self.roster(account, timeout)['success']:
            raise world.SmokeError('JOURNAL_ROSTER_FAILED')
        account.selection_attempted = True
        account.checkpoint()
        self.tap('select_start')
        initial = self.observe_journal(lambda r: r.get('character_draws',0)>10 and r.get('quest_active_count',0)>0,
                                       'JOURNAL_NO_ACTIVE_QUEST', timeout)
        result = world.safe_world_state(initial)
        self.tap('character_button')
        self.observe_journal(lambda r: r.get('character_open'), 'JOURNAL_CHARACTER_FAILED')
        self.tap('character_quests')
        self.observe_journal(lambda r: r.get('journal_open'), 'JOURNAL_OPEN_FAILED')
        for index in (2,0,1):
            self.tap('journal_filter_'+str(index))
            self.observe_journal(lambda r: r.get('journal_open') and r.get('journal_filter')==index,
                                 'JOURNAL_FILTER_FAILED')
        self.tap('journal_pin_0')
        pinned = self.observe_journal(lambda r: r.get('pinned_quest_id',0)>0, 'JOURNAL_PIN_FAILED')
        self.command(['shell','input','keyevent','4'])
        closed = self.observe_journal(lambda r: r.get('journal_open') is False, 'JOURNAL_BACK_FAILED')
        if closed.get('character_open'):
            self.command(['shell','input','keyevent','4'])
            self.observe_journal(lambda r: r.get('character_open') is False, 'JOURNAL_CHARACTER_STUCK')
        quest = pinned['pinned_quest_id']
        self.observe_journal(lambda r: r.get('quest_tracker_visible') and r.get('pinned_quest_id')==quest,
                             'JOURNAL_TRACKER_MISSING')
        self.tap('quest_tracker_hud')
        self.observe_journal(lambda r: r.get('journal_open') and r.get('journal_from_tracker')
                             and r.get('journal_objectives') and r.get('journal_objective_quest_id')==quest,
                             'JOURNAL_WRONG_OBJECTIVE')
        self.tap('journal_back')
        self.observe_journal(lambda r: r.get('journal_open') is False and r.get('journal_objectives') is False
                             and r.get('quest_tracker_visible') and r.get('pinned_quest_id')==quest,
                             'JOURNAL_OBJECTIVES_STUCK')
        self.leave_world()
        self.wait_game(lambda r: r.get('state')=='cancelled' and r.get('page')==2,'JOURNAL_LOGOUT_FAILED')
        result.update(journal_filters_verified=3, active_quests=initial['quest_active_count'],
                      tracker_verified=True, objective_verified=True)
        return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(add_help=False)
    routes=parser.add_mutually_exclusive_group()
    routes.add_argument('--phone', action='store_true')
    routes.add_argument('--route', action='store_true')
    routes.add_argument('--portal-route', action='store_true')
    routes.add_argument('--fishing-portal', action='store_true')
    routes.add_argument('--fishing-arrival', action='store_true')
    options, rest = parser.parse_known_args()
    route_test = options.route
    fishing_arrival_test = options.fishing_arrival
    fishing_portal_test = options.fishing_portal or fishing_arrival_test
    portal_route_test = options.portal_route or fishing_portal_test
    sys.argv = [sys.argv[0], *rest]
    world.TemporaryWorldAccount = QuestAccount
    world.recover_account = recover_account
    world.run_probe = run_probe
    if options.phone:
        sys.argv.insert(1,'--android-only')
        world.PhoneWorld = JournalPhone
        raise SystemExit(world.main())
    result = world.main()
    if not any(arg=='--recover' or arg.startswith('--recover=') for arg in sys.argv):
        destination = ('build/hito55-fishing-arrival-live.json' if fishing_arrival_test else
                       'build/hito55-fishing-portal-live.json' if fishing_portal_test else
                       'build/hito55-portal-route-live.json' if portal_route_test else
                       'build/hito46-route-live.json' if route_test else 'build/hito45-quest-live.json')
        shutil.copyfile(world.PROJECT/'build/resultado-world-live.json', world.PROJECT/destination)
    raise SystemExit(result)
