"""Exercise Android's real creation UI with an owned disposable LAN account."""
import argparse
import os
import re
import shutil
import subprocess
import sys
import time

import world_live_smoke as world
from qa_read_retry import RetryReads


def class_controls(race):
    # The last preview in the initial cycle is the male warrior.
    if type(race) is not int or not 0 <= race < 8:
        raise world.SmokeError('CREATION_BAD_RACE')
    return ['create_next']*(race%4)+(['create_female'] if race in (1,3,4,6) else [])


class EmptyAccount(world.TemporaryWorldAccount):
    def create_character(self, probe, host, auth_port, game_port, timeout):
        # Defer the first character to the Android form. Never issue --qa-create.
        if self.discover_character():
            raise world.SmokeError('CREATION_ACCOUNT_NOT_EMPTY')


class CreationPhone(RetryReads,world.PhoneWorld):
    race=0
    startup_timeout=90
    output=world.PROJECT/'build/telefono'

    def wait_ui(self, code, **fields):
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline:
            state = self.state()
            if all(state.get(k) == v for k, v in fields.items()):
                return state
            time.sleep(.12)
        raise world.SmokeError(code)

    def key(self, key):
        self.require_visible()
        self.command(['shell', 'input', 'keyevent', key])

    def capture(self, label):
        self.require_visible()
        if self.state().get('page') != 3:
            raise world.SmokeError('CREATION_CAPTURE_PAGE')
        result = subprocess.run([str(self.adb), '-s', self.serial, 'exec-out', 'screencap', '-p'],
                                check=True, capture_output=True, timeout=20)
        if not result.stdout.startswith(b'\x89PNG\r\n\x1a\n'):
            raise world.SmokeError('CREATION_CAPTURE_INVALID')
        (self.output / (label + '.png')).write_bytes(result.stdout)

    def roster(self, account, timeout):
        initial = super().roster(account, timeout)
        if not initial['success'] or initial['occupied_slots'] or not initial['secure']:
            raise world.SmokeError('CREATION_EXPECT_EMPTY')
        self.creation = dict(suggested_empire=initial['empire'])
        self.failure_diagnostics = self.creation
        self.key('KEYCODE_ENTER')
        self.wait_ui('CREATION_ENTER_FAILED', creation_open=True, creation_focus=2)
        # Navigate both ways and exercise controls formerly absent from the focus cycle.
        for direction, expected in [('LEFT', 11), ('RIGHT', 2), ('RIGHT', 7), ('RIGHT', 12)]:
            self.key('KEYCODE_DPAD_' + direction)
            self.wait_ui('CREATION_FOCUS_FAILED', creation_focus=expected)
        self.key('KEYCODE_DPAD_CENTER')
        self.wait_ui('CREATION_GENDER_FAILED', creation_race=1)
        self.tap('create_cancel')
        self.wait_ui('CREATION_CANCEL_FAILED', creation_open=False)
        self.creation['cancel_verified'] = True
        self.tap('select_start')
        self.wait_ui('CREATION_TOUCH_FAILED', creation_open=True, creation_race=5)
        seen = []
        for male, female in [(5, 1), (2, 6), (7, 3), (0, 4)]:
            if seen:
                self.tap('create_next')
            self.wait_ui('CREATION_CLASS_FAILED', creation_race=male)
            self.tap('create_female')
            self.wait_ui('CREATION_FEMALE_FAILED', creation_race=female)
            self.tap('create_male')
            self.wait_ui('CREATION_MALE_FAILED', creation_race=male)
            seen.extend([male, female])
        self.creation['selected_variants'] = seen
        for control in class_controls(self.race):
            self.tap(control)
        self.wait_ui('CREATION_CHOSEN_RACE',creation_race=self.race)
        self.creation['chosen_race']=self.race
        for empire in empire_sequence(initial['empire']):
            self.tap('create_empire')
            self.wait_ui('CREATION_EMPIRE_FAILED', creation_empire=empire)
        self.tap('create_submit')
        self.wait_ui('CREATION_INVALID_ACCEPTED', creation_open=True, creation_length=0)
        if self.state('game-state.json').get('occupied_slots') != 0:
            raise world.SmokeError('CREATION_INVALID_ROSTER')
        self.capture('creation-empty')
        if not re.fullmatch(r'Qw[0-9a-f]{10}', account.character_name):
            raise world.SmokeError('CREATION_QA_NAME_INVALID')
        self.tap('create_name')
        self.wait_ui('CREATION_IME_FAILED', ime_visible=True)
        self.command(['shell', 'input', 'text', account.character_name])
        self.wait_ui('CREATION_INPUT_FAILED', creation_length=len(account.character_name))
        self.key('KEYCODE_BACK')
        self.wait_ui('CREATION_FORM_NOT_READY', ime_visible=False, creation_open=True, creation_empire=1,
                     creation_race=self.race, creation_length=len(account.character_name))
        if account.discover_character():
            raise world.SmokeError('CREATION_NOT_EMPTY')
        self.capture('creation-ready')
        account.create_attempted = True
        account.checkpoint()
        self.tap('create_submit')
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            row = self.state('game-state.json')
            if row.get('state') in ('failed', 'rejected', 'cancelled'):
                raise world.SmokeError('CREATION_SESSION_LOST')
            if row.get('code') == 'CHARACTER_CREATED' and row.get('occupied_slots') == 1:
                break
            time.sleep(.2)
        else:
            raise world.SmokeError('CREATION_NOT_CONFIRMED')
        self.wait_ui('CREATION_NOT_CLOSED', creation_open=False)
        result = world.game.safe_roster(row)
        if result['empire'] != 1 or row.get('selected_slot') != 0 or not account.discover_character():
            raise world.SmokeError('CREATION_NOT_PERSISTED')
        self.creation['server_confirmed'] = True
        account.fresh_created_in_this_run = True
        account.selection_attempted = True
        account.checkpoint()
        return result

    def enter_world(self, account, timeout):
        result = super().enter_world(account, timeout)
        if result.get('model_race') != self.race or result.get('map_name') != 'metin2_map_a1':
            raise world.SmokeError('CREATION_WORLD_MISMATCH')
        if self.output!=world.PROJECT/'build/telefono':
            shutil.copyfile(world.PROJECT/'build/telefono/entrada-mundo.png',self.output/'world.png')
        time.sleep(2)
        roster = super().roster(account, timeout)
        if not (roster['secure'] and roster['success'] and roster['occupied_slots'] == 1
                and roster['empire'] == 1 and account.discover_character()):
            raise world.SmokeError('CREATION_RELOGIN_FAILED')
        self.creation['relogin_verified'] = True
        self.capture('creation-relogin')
        # Only the first slot belongs to this fresh account. Open the next
        # slot, try the empire selector, then cancel without sending a name.
        self.tap('select_next')
        self.wait_game(lambda r:r.get('selected_slot')==1 and r.get('occupied_slots')==1,
                       'CREATION_SECOND_SLOT')
        self.tap('select_start')
        self.wait_ui('CREATION_SECOND_FORM',creation_open=True,creation_empire=1)
        self.tap('create_empire')
        time.sleep(.35)
        self.wait_ui('CREATION_REALM_CHANGED',creation_open=True,creation_empire=1,creation_length=0)
        self.capture('creation-locked')
        self.tap('create_cancel')
        self.wait_ui('CREATION_SECOND_CANCEL',creation_open=False)
        row=self.state('game-state.json')
        if row.get('occupied_slots')!=1 or row.get('empire')!=1 or not account.discover_character():
            raise world.SmokeError('CREATION_ROSTER_CHANGED')
        self.creation['occupied_empire_locked']=True
        result['creation'] = self.creation
        self.tap('select_back')
        self.wait_game(lambda r: r.get('state') == 'cancelled' and r.get('page') == 2,
                       'CREATION_LOGOUT_FAILED')
        self.failure_diagnostics = {}
        return result


def empire_sequence(initial):
    if initial not in (1, 2, 3):
        raise world.SmokeError('CREATION_BAD_EMPIRE')
    # Visit every empire then return to the first, as required by the owned QA fixture.
    return [(initial + i) % 3 + 1 for i in range(3 + (1 - initial) % 3)]


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serial', required=True)
    parser.add_argument('--race',type=int,choices=range(8),default=0)
    parser.add_argument('--host')
    parser.add_argument('--qa-folder')
    parser.add_argument('--report-folder')
    args = parser.parse_args()
    if args.race or args.qa_folder or args.report_folder or args.host:
        from guild_war_live_smoke import guard
        guard()
        for folder in (args.qa_folder,args.report_folder):
            if folder and not re.fullmatch('qa[0-9]+[a-z]?',folder):
                parser.error('Invalid QA folder')
        if args.qa_folder:
            CreationPhone.qa_apk=world.PROJECT/'build'/args.qa_folder/'Metin2-Base-Android.apk'
        if args.report_folder:
            directory=args.report_folder+'/creation-'+str(args.race)
            CreationPhone.report_name=directory+'/result.json'
            CreationPhone.output=world.PROJECT/'build'/directory
            CreationPhone.output.mkdir(parents=True,exist_ok=False)
    CreationPhone.race=EmptyAccount.fixture_job=args.race
    os.environ['M2_QA_RIDER_JOB']=str(args.race)
    sys.argv = [sys.argv[0], '--serial', args.serial, '--timeout', '60', '--android-only', '--verify-character']
    if args.host:
        sys.argv+=['--host',args.host]
    if args.race:
        sys.argv+=['--probe',str(world.PROJECT/'build/windows269/compartido/Release/m2_game_probe.exe')]
    world.TemporaryWorldAccount = EmptyAccount
    world.PhoneWorld = CreationPhone
    raise SystemExit(world.main())
