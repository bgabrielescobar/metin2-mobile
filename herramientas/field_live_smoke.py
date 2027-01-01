"""Exercise the Adventure panel on a disposable level-40 local fixture."""
import sys
import time

import party_live_smoke as party
import quest_journal_live_smoke as quest
import world_live_smoke as world


class FieldAccount(quest.QuestAccount):
    def create_character(self, *args):
        result = super().create_character(*args)
        if not self.fresh_created_in_this_run or self.selection_attempted or not self.discover_character():
            raise world.SmokeError('FIELD_FIXTURE_INVALID')
        _, login, stored, social, marker = self.owned_record()
        pid, aid = world.temporary_id(self.player_id), world.temporary_id(self.account_id)
        joins = ('player.player p JOIN account.account a ON a.id=p.account_id '
                 'JOIN player.player_index pi ON pi.pid1=p.id AND pi.id=a.id')
        guard = ("p.id=%d AND p.name='%s' AND p.level=40 AND p.playtime=0 AND p.job=0 "
                 "AND a.id=%d AND a.login='%s' AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
                 "AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1"
                 % (pid, self.character_name, aid, login, stored, social, marker))
        for operation in (
            # Walkable Shinsoo river bank from water_assets.bank_fixture().
            f"UPDATE {joins} SET p.x=489100,p.y=926100,p.map_index=1,p.horse_level=1,p.horse_hp=3,p.horse_stamina=4,"
            f"p.horse_hp_droptime=UNIX_TIMESTAMP()+86400,p.horse_riding=1 WHERE {guard}",
            "INSERT INTO player.item (owner_id,window,pos,count,vnum,socket2) "
            f"SELECT p.id,'EQUIPMENT',4,1,27400,3 FROM {joins} WHERE {guard} "
            "AND NOT EXISTS (SELECT 1 FROM player.item i WHERE i.owner_id=p.id AND i.window='EQUIPMENT' AND i.pos=4)",
            "INSERT INTO player.quest (dwPID,szName,szState,lValue) "
            f"SELECT p.id,'combat_pets','unlocked',1 FROM {joins} WHERE {guard}",
        ):
            if world.auth.rows(operation+'; SELECT ROW_COUNT();') != [['1']]:
                raise world.SmokeError('FIELD_SEED_FAILED')
        return result


class FieldPhone(party.PartyPhone):
    def press(self, number):
        self.tap('field_'+str(number))
        time.sleep(.5)

    def observe(self, key, values, seconds=12):
        deadline = time.monotonic()+seconds
        while time.monotonic()<deadline:
            panel = self.state()
            self.failure_diagnostics = {k:v for k,v in panel.items()
                                        if k.startswith('field_') and type(v) in (bool,int)}
            if panel.get('field_'+key) in values:
                return panel['field_'+key]
            time.sleep(.15)
        raise world.SmokeError('FIELD_'+key.upper())

    def join(self, account, timeout):
        roster = self.roster(account, timeout)
        if not roster['success'] or roster['occupied_slots'] != 1:
            raise world.SmokeError('FIELD_ROSTER')
        account.selection_attempted = True
        account.checkpoint()
        self.tap('select_start')
        deadline = time.monotonic()+timeout
        while time.monotonic()<deadline:
            state = self.state('world-state.json')
            if state.get('world_entered') and state.get('terrain_loaded') and state.get('character_draws',0)>10:
                result = world.safe_world_state(state)
                if not result['secure']:
                    raise world.SmokeError('FIELD_SESSION')
                self.press(80)
                self.observe('open',[True])
                return result
            time.sleep(.25)
        raise world.SmokeError('FIELD_WORLD')

    def enter_world(self, account, timeout):
        result = self.join(account, timeout)
        self.capture('field-horse')
        mount = self.observe('mount',range(20101,20110))
        self.press(84)
        self.press(81)  # Refresh the input report after the asynchronous actor update.
        self.observe('mount',[0])
        self.capture('field-foot')
        self.press(84)
        self.press(84)
        self.press(81)
        self.capture('field-remount')
        self.observe('mount',[mount])
        self.press(84)
        self.press(81)
        self.observe('mount',[0])
        self.press(82)
        self.observe('synced',[True])
        self.capture('field-collection')
        self.press(91)
        self.observe('pet',[0])
        self.capture('field-active')
        self.press(91)
        self.observe('pet',[-1])
        self.press(83)
        self.press(98)
        self.observe('fishing',[1])
        self.capture('field-fishing')
        bite = self.observe('fishing',[2,4],48)
        if bite==2:
            self.press(98)
        outcome = self.observe('fishing',[0,3,4])
        self.capture('field-result')
        self.press(1)
        self.leave_world()
        self.wait_game(lambda r:r.get('state')=='cancelled' and r.get('page')==2,'FIELD_EXIT')
        time.sleep(4)
        self.join(account,timeout)
        self.observe('mount',[0])
        self.press(82)
        self.observe('synced',[True])
        self.observe('pet',[-1])
        self.capture('field-relogin')
        self.press(1)
        result.update(horse=mount,remounted=True,summoned=0,hidden=True,
                      fishing_bite=bite==2,fishing_result=outcome,reconnected=True)
        self.failure_diagnostics = {}
        return result


if __name__ == '__main__':
    world.TemporaryWorldAccount = FieldAccount
    world.recover_account = quest.recover_account
    world.run_probe = quest.run_probe
    world.PhoneWorld = FieldPhone
    sys.argv.insert(1,'--android-only')
    raise SystemExit(world.main())
