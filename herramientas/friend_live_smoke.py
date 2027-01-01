"""Exercise Android friendship changes between two temporary local players."""
import argparse
from functools import partial
import re
import sys
import time

import party_live_smoke as pair
import whisper_live_smoke as whisper
import world_live_smoke as world


def pair_filter():
    if len(pair.accounts) != 2:
        raise world.SmokeError('FRIEND_PAIR_SIZE')
    for account in pair.accounts:
        if not account.fresh_created_in_this_run or not account.discover_character():
            raise world.SmokeError('FRIEND_PAIR_INVALID')
        account.owned_record()
        if not re.fullmatch('[a-zA-Z0-9]{12}', account.character_name):
            raise world.SmokeError('FRIEND_NAME_INVALID')
    a, b = (account.character_name for account in pair.accounts)
    return f"((account='{a}' AND companion='{b}') OR (account='{b}' AND companion='{a}'))"


class FriendPhone(whisper.WhisperPhone):
    def enter_world(self, account, timeout):
        result = self.join_owned_peer(account, timeout)
        where = pair_filter()
        query = 'SELECT COUNT(*) FROM player.messenger_list WHERE ' + where
        if world.auth.rows(query + ';') != [['0']]:
            raise world.SmokeError('FRIEND_PAIR_COLLISION')
        try:
            self.open_chat_panel()
            self.wait_panel(chat_open=True)
            self.tap('private_tab')
            self.wait_panel(private_open=True)
            self.type_field('peer', pair.accounts[0].character_name)
            self.tap('private_social')
            self.wait_panel(private_social_open=True, private_friends=0)
            self.tap('private_add')
            pair.expect('FRIENDS', 25)
            self.wait_panel(private_friends=1)
            self.capture('friends-online')
            self.tap('private_remove')
            self.wait_panel(private_friends=1)
            self.tap('private_remove')
            pair.expect('REMOVED')
            self.wait_panel(private_requests=1, private_friends=0)
            self.capture('friends-request')
            self.tap('private_accept')
            pair.expect('ACCEPTED')
            pair.expect('CLEAN')
            self.wait_panel(private_requests=0, private_friends=0)
            self.tap('private_guild')
            time.sleep(.6)
            self.capture('friends-guild')
            self.tap('private_close')
            self.wait_panel(private_open=False, chat_open=False)
            self.leave_world()
            self.wait_game(lambda r:r.get('state')=='cancelled' and r.get('page')==2,'FRIEND_EXIT_FAILED')
            if world.auth.rows(query + ';') != [['0']]:
                raise world.SmokeError('FRIEND_REMOVAL_FAILED')
            result['friend_events'] = list(pair.seen)
            self.failure_diagnostics = {}
            return result
        finally:
            if world.auth.rows(query + ';') != [['0']] and pair_filter() == where:
                world.auth.rows('DELETE FROM player.messenger_list WHERE ' + where + ';')
                if world.auth.rows(query + ';') != [['0']]:
                    raise world.SmokeError('FRIEND_CLEANUP_FAILED')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serial', required=True)
    args = parser.parse_args()
    world.PhoneWorld = FriendPhone
    world.TemporaryWorldAccount = pair.PartyAccount
    world.run_probe = partial(pair.probe, friend=True)
    sys.argv = [sys.argv[0], '--android', '--serial', args.serial, '--timeout', '60']
    raise SystemExit(world.main())
