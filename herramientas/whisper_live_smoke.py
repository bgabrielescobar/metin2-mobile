"""Exchange private messages with the second owned test character on the local channel."""
import argparse
import os
from functools import partial
import sys
import time

import party_live_smoke as pair
import world_live_smoke as world


class WhisperPhone(pair.PartyPhone):
    def type_field(self, field, text):
        self.tap('private_' + field)
        self.wait_panel(ime_visible=True)
        self.command(['shell', 'input', 'text', text])
        self.wait_panel(**{'private_' + field + '_bytes': len(text)})
        self.command(['shell', 'input', 'keyevent', 'KEYCODE_BACK'])
        self.wait_panel(ime_visible=False, private_open=True)
        time.sleep(.6)

    def enter_world(self, account, timeout):
        result = self.join_owned_peer(account, timeout)
        self.open_chat_panel()
        self.wait_panel(chat_open=True, private_messages=0)
        if os.environ.get('M2_QA_MAP_CHAT')=='1':
            panel=self.state()
            count=panel['chat_map_lines']
            for key,flag in [('private_time','chat_show_time'),('private_size','chat_expanded')]:
                original=panel[flag]
                self.tap(key)
                self.wait_panel(**{flag:not original})
                self.tap(key)
                self.wait_panel(**{flag:original})
            self.tap('private_map_input')
            self.wait_panel(ime_visible=True)
            self.command(['shell','input','text','HolaMapaMovil'])
            # Map drafts are published only on commit or focus change.
            time.sleep(.35)
            self.command(['shell','input','keyevent','KEYCODE_ENTER'])
            pair.expect('MAP')
            self.wait_panel(chat_map_lines=count+2,chat_draft_bytes=0,private_messages=0)
            self.capture('map-exchange')
            result['map_exchange']=True
        self.tap('private_tab')
        self.wait_panel(private_open=True)
        self.type_field('peer', pair.accounts[0].character_name)
        self.type_field('body', 'MensajeMovil')
        self.tap('private_new')
        self.wait_panel(private_peer_bytes=12, private_body_bytes=12)
        self.tap('private_send')
        pair.expect('PRIVATE')
        self.wait_panel(private_messages=2, private_body_bytes=0)
        self.capture('private-dialog')
        self.tap('private_map')
        self.wait_panel(private_open=False, chat_open=True)
        self.capture('private-map')
        self.tap('private_tab')
        self.tap('private_new')
        self.wait_panel(private_peer_bytes=0)
        self.tap('private_next')
        self.wait_panel(private_peer_bytes=12)
        self.type_field('body', 'SegundoMensaje')
        self.tap('private_send')
        pair.expect('ISOLATED')
        if pair.peer.wait(timeout=10):
            raise world.SmokeError('WHISPER_PEER_EXIT')
        self.wait_panel(private_messages=3, private_body_bytes=0)
        time.sleep(3)
        self.type_field('body', 'PruebaOffline')
        self.tap('private_send')
        self.wait_panel(private_messages=5, private_body_bytes=0)
        self.capture('private-offline')
        self.tap('private_close')
        self.wait_panel(private_open=False, chat_open=False)
        self.leave_world()
        self.wait_game(lambda r:r.get('state')=='cancelled' and r.get('page')==2,'WHISPER_EXIT_FAILED')
        self.wait_panel(private_messages=0, private_peer_bytes=0, private_body_bytes=0)
        self.failure_diagnostics = {}
        result['whisper_events'] = list(pair.seen)
        result['private_history_cleared'] = True
        return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serial', required=True)
    parser.add_argument('--probe',required=False)
    parser.add_argument('--map-chat',action='store_true')
    args = parser.parse_args()
    if args.map_chat:os.environ['M2_QA_MAP_CHAT']='1'
    world.PhoneWorld = WhisperPhone
    world.TemporaryWorldAccount = pair.PartyAccount
    world.run_probe = partial(pair.probe, whisper=True)
    sys.argv = [sys.argv[0], '--android', '--serial', args.serial, '--timeout', '60']
    if args.probe:sys.argv.extend(['--probe',args.probe])
    raise SystemExit(world.main())
