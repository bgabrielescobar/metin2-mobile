"""Two disposable QA characters in A3 and A1 test chat scope and private alerts."""
import os
import sys
import time

import party_live_smoke as pair
import quest_journal_live_smoke as quest
import quest_reply_live_smoke as arena
import whisper_live_smoke as whisper
import world_live_smoke as world


class ChatAccount(arena.ArenaAccount):
    def create_character(self, *args):
        if len(pair.accounts) >= 2:
            raise world.SmokeError('CHAT_ACCOUNT_COUNT')
        if pair.accounts:
            result = quest.QuestAccount.create_character(self, *args)
        else:
            result = super().create_character(*args)
        pair.accounts.append(self)
        return result


def probe(exe, mode, *args):
    if mode == '--world':
        return pair.probe(exe, mode, *args, whisper=True)
    return quest.run_probe(exe, mode, *args)


class ChatPhone(whisper.WhisperPhone):
    def draft(self, text):
        self.tap('private_map_input')
        self.wait_panel(ime_visible=True)
        self.require_visible()
        self.command(['shell', 'input', 'text', text])
        time.sleep(.5)
        self.require_visible()
        self.command(['shell', 'input', 'keyevent', 'KEYCODE_BACK'])
        self.wait_panel(ime_visible=False, chat_draft_bytes=len(text))
        time.sleep(.45)

    def set_chime(self, value):
        if self.state()['private_chime'] != value:
            self.tap('private_chime_button')
            self.wait_panel(private_chime=value)

    def enter_world(self, account, timeout):
        pair.expect('A3')
        if not self.roster(account, timeout)['success']:
            raise world.SmokeError('CHAT_ROSTER')
        account.selection_attempted = True
        account.checkpoint()
        self.tap('select_start')
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            s = self.state('world-state.json')
            if s.get('world_entered') and s.get('terrain_loaded') and s.get('character_draws', 0) > 10:
                break
            time.sleep(.2)
        else:
            raise world.SmokeError('CHAT_WORLD_TIMEOUT')
        result = world.safe_world_state(s)
        if not result['secure'] or result['map_name'] != 'metin2_map_a1':
            raise world.SmokeError('CHAT_MAP')
        self.open_chat_panel()
        first = self.wait_panel(chat_open=True, chat_shout_mode=False, private_messages=0)
        local = first['chat_map_lines'] + 1
        shouts = first['chat_shout_lines'] + 2
        self.draft('SoloMapaMovil')
        self.tap('private_channel')
        self.wait_panel(chat_shout_mode=True, chat_draft_bytes=0)
        self.draft('GritoMovil')
        self.tap('private_channel')
        self.wait_panel(chat_shout_mode=False, chat_draft_bytes=len('SoloMapaMovil'))
        self.tap('private_map_send')
        self.wait_panel(chat_map_lines=local, chat_draft_bytes=0)
        self.tap('private_channel')
        self.wait_panel(chat_shout_mode=True, chat_draft_bytes=len('GritoMovil'))
        time.sleep(1.4)
        self.tap('private_map_send')
        pair.expect('CROSS_SHOUT', 23)
        sent = self.wait_panel(chat_shout_lines=shouts, chat_map_lines=local, chat_draft_bytes=0)
        if not 0 < sent['chat_shout_wait'] <= 15:
            raise world.SmokeError('CHAT_COOLDOWN')
        self.capture('shouts')
        self.draft('Duplicado')
        self.tap('private_map_send')
        self.wait_panel(chat_shout_lines=shouts, chat_draft_bytes=len('Duplicado'))
        self.tap('private_channel')
        self.wait_panel(chat_shout_mode=False, chat_draft_bytes=0)
        self.tap('private_tab')
        panel = self.wait_panel(private_open=True)
        initial = panel['private_chime']
        count = panel['private_chimes']
        try:
            self.type_field('peer', pair.accounts[0].character_name)
            self.type_field('body', 'MensajeMovil')
            self.tap('private_send')
            pair.expect('PRIVATE')
            count += int(initial)
            self.wait_panel(private_messages=2, private_chimes=count, private_body_bytes=0)
            self.capture('private-first')
            self.set_chime(not initial)
            self.type_field('body', 'SegundoMensaje')
            self.tap('private_send')
            count += int(not initial)
            self.wait_panel(private_messages=4, private_chimes=count, private_body_bytes=0)
            self.capture('private-second')
        finally:
            self.set_chime(initial)
        self.type_field('body', 'FinPrivado')
        self.tap('private_send')
        pair.expect('ISOLATED')
        if pair.peer.wait(timeout=10):
            raise world.SmokeError('CHAT_PEER_EXIT')
        self.wait_panel(private_messages=5, private_chime=initial, private_chimes=count,
                        chat_map_lines=local, chat_shout_lines=shouts)
        self.tap('private_map')
        self.wait_panel(private_open=False, chat_open=True)
        self.tap('private_channel')
        self.wait_panel(chat_shout_mode=True, chat_draft_bytes=len('Duplicado'), chat_shout_wait=0)
        self.capture('cooldown-done')
        self.tap('private_close')
        self.wait_panel(chat_open=False, chat_shout_mode=False)
        self.leave_world()
        self.wait_game(lambda r: r.get('state') == 'cancelled' and r.get('page') == 2, 'CHAT_EXIT')
        self.wait_panel(private_messages=0, private_body_bytes=0, chat_draft_bytes=0)
        self.failure_diagnostics = {}
        result.update(peer_map='metin2_map_a3', local_chat_isolated=True, shouts_both_ways=True,
                      shout_wait_observed=sent['chat_shout_wait'], shout_retry_blocked=True,
                      separate_drafts=True, private_messages=5, private_chime_requests=1,
                      private_chime_restored=True, private_history_cleared=True, events=list(pair.seen))
        return result


if __name__ == '__main__':
    if (os.getenv('COMPOSE_PROJECT_NAME'), os.getenv('COMPOSE_FILE')) != ('m2qa269', 'compose.qa269.yaml'):
        raise SystemExit('Se requiere el entorno aislado.')
    os.environ['M2_QA_CROSS_CHAT'] = '1'
    world.PhoneWorld = ChatPhone
    world.TemporaryWorldAccount = ChatAccount
    world.run_probe = probe
    world.recover_account = quest.recover_account
    sys.argv.insert(1, '--android')
    raise SystemExit(world.main())
