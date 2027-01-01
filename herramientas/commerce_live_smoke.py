"""Trade three potions, found a test guild at the guardian, invite, grade and disband."""
import argparse
import json
import subprocess
from pathlib import Path
import sys
import time

import party_live_smoke as pair
import party_pair_smoke
import quest_journal_live_smoke as quest
import world_live_smoke as world
from portal_live_smoke import place_fresh_character

BaseAccount = world.TemporaryWorldAccount


class CommerceAccount(quest.QuestAccount):
    def create_character(self, *args):
        leader = not pair.accounts
        result = super().create_character(*args) if leader else BaseAccount.create_character(self, *args)
        if not self.fresh_created_in_this_run or self.selection_attempted:
            raise world.SmokeError('COMMERCE_NOT_COLD')
        if leader:
            _, login, stored, social, marker = self.owned_record()
            pid, aid = world.temporary_id(self.player_id), world.temporary_id(self.account_id)
            joins = ('player.player p JOIN account.account a ON a.id=p.account_id '
                     'JOIN player.player_index pi ON pi.pid1=p.id AND pi.id=a.id')
            guard = ("p.id=%d AND p.name='%s' AND p.level=40 AND p.playtime=0 AND p.job=0 "
                     "AND a.id=%d AND a.login='%s' AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
                     "AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1"
                     % (pid, self.character_name, aid, login, stored, social, marker))
            if world.auth.rows(f"UPDATE {joins} SET p.gold=200000,p.x=474450,p.y=954350,p.map_index=1 "
                               f"WHERE {guard}; SELECT ROW_COUNT();") != [['1']]:
                raise world.SmokeError('COMMERCE_POSITION')
            if world.auth.rows("INSERT INTO player.item (owner_id,window,pos,count,vnum) "
                               f"SELECT p.id,'INVENTORY',65,3,27001 FROM {joins} WHERE {guard} "
                               "AND NOT EXISTS (SELECT 1 FROM player.item i WHERE i.owner_id=p.id "
                               "AND i.window='INVENTORY' AND i.pos=65); SELECT ROW_COUNT();") != [['1']]:
                raise world.SmokeError('COMMERCE_STACK')
            if world.auth.rows("SELECT COUNT(*) FROM player.guild WHERE name='Qg%s';" % self.character_name[2:]) != [['0']]:
                raise world.SmokeError('COMMERCE_GUILD_COLLISION')
        else:
            place_fresh_character(self, (474550, 954350, 1))
        pair.accounts.append(self)
        return result

    def remove_after_disconnect(self, *args):
        if self.qa_quest_fixture and self.player_id:
            for _ in range(8):
                if world.auth.rows("SELECT COUNT(*) FROM player.guild WHERE master=%d;" % world.temporary_id(self.player_id)) == [['0']]:
                    break
                time.sleep(.5)
            else:
                raise world.SmokeError('COMMERCE_GUILD_NOT_DISBANDED')
        return super().remove_after_disconnect(*args)


def potion_count(account, timeout):
    account.owned_record()
    if not account.fresh_created_in_this_run or not account.discover_character():
        raise world.SmokeError('COMMERCE_RECIPIENT_INVALID')
    host = json.loads((world.GAME / 'network.json').read_bytes())['host']
    exe = world.PROJECT / 'build/windows/compartido/Release/m2_game_probe.exe'
    for attempt in range(4):
        proc = subprocess.run([str(exe), '--inventory-read', host, '11000', '11011', '0'],
                              input=account.login+'\n'+account.password+'\n', text=True,
                              capture_output=True, timeout=timeout, cwd=world.GAME)
        raw = json.loads(proc.stdout)
        if raw.get('code') != 'ALREADY':
            break
        time.sleep(2)
    if proc.returncode or not all(raw.get(k) is True for k in ('success','secure','auth_secure','inventory_ready')):
        raise world.SmokeError('COMMERCE_RELOGIN_FAILED')
    return sum(item['count'] for item in raw['inventory_items'] if item['window']==1 and item['cell']<270 and item['vnum']==27001)


def probe(executable, mode, *args):
    if mode == '--world':
        pair.accounts[1].before_trade = potion_count(pair.accounts[1], 60)
        return pair.probe(executable, mode, *args, commerce=True)
    return quest.run_probe(executable, mode, *args)


class CommercePhone(pair.PartyPhone):
    def close(self):
        # Allow the owner to finish the NPC disband even after a failed UI assertion.
        if pair.peer is not None and pair.peer.poll() is None and 'TRADED' in pair.seen:
            import subprocess
            try:
                pair.peer.wait(timeout=70)
            except subprocess.TimeoutExpired:
                pass
        return super().close()

    def enter_world(self, account, timeout):
        before = account.before_trade
        result = self.join_owned_peer(account, timeout)
        pair.expect('OFFER', 20)
        self.wait_panel(private_trade_open=True, private_trade_items=1, private_social_open=True)
        self.capture('commerce-offer')
        self.tap('private_trade_ok')
        time.sleep(.4)
        self.capture('commerce-confirm')
        self.tap('private_trade_ok')
        self.tap('private_close')
        pair.expect('TRADED')
        pair.expect('GUARDIAN', 22)
        pair.expect('FOUNDED')
        pair.expect('INVITED')
        self.wait_panel(private_social_open=True, private_trade_open=False)
        self.capture('commerce-invite')
        self.tap('private_accept')
        pair.expect('JOINED')
        pair.expect('GRADED')
        # Tab selection publishes an up-to-date diagnostic snapshot after network events.
        self.tap('private_guild')
        self.wait_panel(private_members=2)
        self.capture('commerce-members')
        self.tap('private_guild_next')
        time.sleep(.4)
        self.capture('commerce-grade')
        pair.expect('DISBANDED', 26)
        time.sleep(.5)
        self.tap('private_guild')
        self.wait_panel(private_members=0, private_guild_id=0)
        if pair.peer.wait(timeout=8):
            raise world.SmokeError('COMMERCE_PEER_FAILED')
        self.tap('private_close')
        self.leave_world()
        self.wait_game(lambda r:r.get('state')=='cancelled' and r.get('page')==2,'COMMERCE_EXIT')
        after = potion_count(account, timeout)
        if after != before + 3:
            raise world.SmokeError('COMMERCE_ITEMS_NOT_PERSISTED')
        result['recipient_potions'] = dict(before=before, after_relogin=after)
        result['potions_received'] = 3
        result['commerce_events'] = list(pair.seen)
        self.failure_diagnostics = {}
        return result


if __name__ == '__main__':
    opts = argparse.ArgumentParser(description=__doc__)
    opts.add_argument('--native-report', type=Path)
    opts.add_argument('--serial')
    opts.add_argument('--recover')
    args = opts.parse_args()
    world.TemporaryWorldAccount = CommerceAccount
    world.PhoneWorld = CommercePhone
    world.run_probe = probe
    world.recover_account = quest.recover_account
    if args.native_report:
        raise SystemExit(0 if party_pair_smoke.run(args.native_report, commerce=True) else 1)
    sys.argv = [sys.argv[0], '--timeout', '60']
    if args.recover:
        sys.argv.extend(['--recover', args.recover])
    else:
        sys.argv.append('--android')
    if args.serial:
        sys.argv.extend(['--serial', args.serial])
    raise SystemExit(world.main())
