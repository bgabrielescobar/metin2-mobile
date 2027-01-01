"""Two owned LAN sessions exercise group invitations, chat, disband and leave."""
import argparse
import queue
import subprocess
import sys
import threading
import time

import world_live_smoke as world

base_probe = world.run_probe
accounts = []
events = queue.Queue()
peer = None
seen = []


class PartyAccount(world.TemporaryWorldAccount):
    def create_character(self, *args):
        result = super().create_character(*args)
        accounts.append(self)
        return result


def read_events(proc):
    for line in proc.stdout:
        events.put(line.strip())
    events.put('END')


def expect(message, timeout=14):
    try:
        event = events.get(timeout=timeout)
    except queue.Empty:
        raise world.SmokeError('PARTY_TIMEOUT_' + message)
    if event != message:
        raise world.SmokeError('PARTY_PEER_FAILED_' + message)
    seen.append(event)


def probe(executable, mode, host, auth_port, game_port, account, timeout, *, whisper=False, friend=False, commerce=False, market=False, mounted=False, duel=False):
    global peer
    if mode != '--world':
        return base_probe(executable, mode, host, auth_port, game_port, account, timeout)
    if len(accounts) != 2 or accounts[0] is not account or peer is not None:
        raise world.SmokeError('PARTY_FIXTURE_INVALID')
    for a in accounts:
        if not a.fresh_created_in_this_run or not a.discover_character():
            raise world.SmokeError('PARTY_ACCOUNT_MISSING')
    partial_trade = market in ("commit","drop","early","mobile")
    peer = subprocess.Popen([str(executable), '--partial-peer' if partial_trade else '--duel-return-peer' if duel=='rematch' else '--duel-peer' if duel else '--mounted-peer' if mounted else '--gear-peer' if market=='gear' else '--market-vendor' if market=='vendor' else '--market-peer' if market else '--guild-member-peer' if commerce=='leader' else '--commerce-peer' if commerce else '--friend-peer' if friend else '--whisper-peer' if whisper else '--party-peer', host, str(auth_port), str(game_port), '0'],
                            cwd=world.GAME, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                            text=True, stderr=subprocess.DEVNULL)
    threading.Thread(target=read_events, args=(peer,), daemon=True).start()
    peer.stdin.write(account.login+'\n'+account.password+'\n'+accounts[1].character_name+'\n')
    if partial_trade:
        peer.stdin.write(market+"\n")
    peer.stdin.close()
    expect('READY', 45)
    return dict(success=True, secure=True, auth_secure=True, world_entered=True,
                main_character_ready=True, points_ready=True)


class PartyPhone(world.PhoneWorld):
    def close(self):
        if peer is not None and peer.poll() is None:
            peer.terminate()
            peer.wait(timeout=10)
        return super().close()

    def wait_panel(self, **expected):
        deadline = time.monotonic()+12
        while time.monotonic() < deadline:
            state = self.state()
            self.failure_diagnostics = {k: v for k, v in state.items()
                                        if k.startswith(('party_', 'private_', 'ime_')) and type(v) in (bool, int)}
            self.failure_diagnostics['events'] = seen
            if all(state.get(k) == v for k, v in expected.items()):
                return state
            time.sleep(.15)
        raise world.SmokeError('PARTY_PANEL_' + next(iter(expected)).upper())

    def capture(self, label):
        self.require_visible()
        if self.state().get('page') != 4:
            raise world.SmokeError('PARTY_CAPTURE_SCREEN')
        result = subprocess.run([str(self.adb), '-s', self.serial, 'exec-out', 'screencap', '-p'],
                                capture_output=True, check=True, timeout=20)
        if not result.stdout.startswith(b'\x89PNG\r\n\x1a\n'):
            raise world.SmokeError('PARTY_CAPTURE_INVALID')
        output = getattr(self, 'capture_folder', world.PROJECT/'build/telefono')
        (output/('party-'+label+'.png')).write_bytes(result.stdout)

    def open_chat_panel(self):
        # A transient system bar can intercept the first touch at the top.
        for _ in range(3):
            panel=self.state()
            if panel.get('chat_open'):
                return
            if panel.get('page')!=4 or panel.get('party_open'):
                break
            self.tap('private_chat')
            time.sleep(.75)
        if not self.state().get('chat_open'):
            self.capture('chat-unavailable')
        self.wait_panel(chat_open=True)

    def join_owned_peer(self, account, timeout):
        roster = self.roster(account, timeout)
        if not roster['success'] or roster['occupied_slots'] != 1:
            raise world.SmokeError('PARTY_ROSTER_INVALID')
        self.tap('select_start')
        end = time.monotonic()+timeout
        while time.monotonic() < end:
            value = self.state('world-state.json')
            if value.get('world_entered') and value.get('terrain_loaded') and value.get('character_draws',0)>10:
                break
            time.sleep(.2)
        else:
            raise world.SmokeError('PARTY_WORLD_TIMEOUT')
        result = world.safe_world_state(value)
        if not result['secure'] or result['map_name'] != 'metin2_map_a1':
            raise world.SmokeError('PARTY_MAP_INVALID')
        expect('NEARBY')
        return result

    def enter_world(self, account, timeout):
        result = self.join_owned_peer(account, timeout)
        self.tap('party_button')
        self.wait_panel(party_open=True, party_count=0, party_nearby=1, party_candidate=True)
        self.capture('nearby')
        self.tap('party_invite')
        expect('JOINED')
        self.wait_panel(party_count=2, party_leader=True)
        self.capture('leader')
        self.tap('party_chat')
        self.wait_panel(party_channel=True)
        self.tap('party_edit')
        self.wait_panel(ime_visible=True)
        self.command(['shell','input','text','GrupoMovil'])
        time.sleep(.5)
        self.command(['shell','input','keyevent','KEYCODE_BACK'])
        self.wait_panel(ime_visible=False, party_channel=True)
        time.sleep(.6)
        self.tap('party_send')
        expect('CHAT')
        self.capture('chat')
        self.tap('party_back')
        self.tap('party_button')
        self.wait_panel(party_open=True, party_count=2)
        self.tap('party_leave')
        self.wait_panel(party_confirm=True)
        self.tap('party_no')
        self.wait_panel(party_confirm=False, party_count=2)
        self.tap('party_leave')
        self.tap('party_yes')
        expect('DISBANDED')
        self.wait_panel(party_pending=True, party_count=0)
        self.capture('invite')
        self.tap('party_yes')
        expect('REJOINED')
        self.wait_panel(party_count=2, party_leader=False)
        self.capture('member')
        self.tap('party_leave')
        self.tap('party_yes')
        expect('LEFT')
        self.wait_panel(party_count=0, party_pending=False)
        if peer.wait(timeout=10):
            raise world.SmokeError('PARTY_PEER_EXIT')
        self.tap('party_close')
        self.leave_world()
        self.wait_game(lambda r:r.get('state')=='cancelled' and r.get('page')==2,'PARTY_EXIT_FAILED')
        self.failure_diagnostics = {}
        result['party_events'] = list(seen)
        return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serial',required=True)
    args = parser.parse_args()
    world.PhoneWorld = PartyPhone
    world.TemporaryWorldAccount = PartyAccount
    world.run_probe = probe
    sys.argv = [sys.argv[0], '--android', '--serial', args.serial, '--timeout', '60']
    raise SystemExit(world.main())
